#include "tcp.h"
#include <memory>

#ifdef _WIN32
#include <iphlpapi.h>
#include <vector>
#ifdef _MSC_VER
#pragma comment(lib, "iphlpapi.lib")
#endif
// Windows 使用 MinGW/g++ 编译时，需要在链接参数中添加 -liphlpapi。
#else
#include <ifaddrs.h>
#include <net/if.h>
#endif

using namespace std;

// 直接向操作系统查询指定网卡，不依赖 socket，也不需要建立 TCP 连接。
// 在哪台电脑运行，就读取哪台电脑的地址；IP 本身没有写死。
bool getLocalIP(string& localIP, const string& interfaceName)
{
    // 失败时清空旧结果，避免把上一次查到的 IP 当成当前结果。
    localIP.clear();
    if (interfaceName.empty())
        return false;

    // 把系统保存的 IPv4 地址转换成字符串，并保存到调用者的变量中。
    auto saveIP = [&localIP](const sockaddr* address)
    {
        if (address == nullptr || address->sa_family != AF_INET)
            return false;

        const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(address);
        asio::ip::address_v4 ip(ntohl(ipv4->sin_addr.s_addr));
        if (ip.is_unspecified())
            return false;

        localIP = ip.to_string();
        return true;
    };

#ifdef _WIN32
    // Windows 的网卡显示名称是宽字符串；将传入的 UTF-8 名称转换后比较。
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        interfaceName.c_str(), -1, nullptr, 0);
    if (length == 0)
        return false;
    wstring name(length, L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        interfaceName.c_str(), -1, &name[0], length) == 0)
        return false;
    name.resize(length - 1); // 去掉字符串末尾的结束符。

    // 这是 Windows 系统接口提供的信息缓冲区；只从中选择指定的网卡。
    ULONG size = 15000;
    ULONG result = ERROR_BUFFER_OVERFLOW;
    vector<unsigned char> buffer;
    for (int attempt = 0; attempt < 3 && result == ERROR_BUFFER_OVERFLOW; ++attempt)
    {
        buffer.resize(size);
        auto* adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        result = GetAdaptersAddresses(AF_INET, 0, nullptr, adapters, &size);
    }
    if (result != NO_ERROR)
        return false;

    auto* adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
    for (auto* adapter = adapters; adapter != nullptr; adapter = adapter->Next)
    {
        if (adapter->FriendlyName == nullptr || name != adapter->FriendlyName
            || adapter->OperStatus != IfOperStatusUp)
            continue;

        for (auto* item = adapter->FirstUnicastAddress; item != nullptr; item = item->Next)
        {
            if (saveIP(item->Address.lpSockaddr))
                return true;
        }
    }
#else
    // Linux 的网卡名称例如 ens33；读取该网卡已配置的 IPv4 地址。
    ifaddrs* interfaces = nullptr;
    if (getifaddrs(&interfaces) != 0)
        return false;

    // 提前 return 或函数结束时，都自动释放系统返回的链表。
    unique_ptr<ifaddrs, decltype(&freeifaddrs)> guard(interfaces, freeifaddrs);
    for (auto* item = interfaces; item != nullptr; item = item->ifa_next)
    {
        if (item->ifa_name == nullptr || interfaceName != item->ifa_name
            || !(item->ifa_flags & IFF_UP))
            continue;

        if (saveIP(item->ifa_addr))
            return true;
    }
#endif

    // 找不到指定网卡、网卡未启用，或没有 IPv4 地址时返回失败。
    return false;
}
