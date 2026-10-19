/*
    C++ TCP 通信入门（Windows）

    文件分工：
    main.cpp   ：程序入口，选择角色，初始化和清理网络库。
    tcp.h      ：函数声明和公共常量。
    tcp.cpp    ：发送、接收一行文字的公共函数。
    server.cpp ：服务器的连接和回复逻辑。
    client.cpp ：客户端的连接和输入逻辑。
*/

#include "tcp.h"
#include <windows.h>
#include <iostream>

using namespace std;

// MSVC 编译器通过这一行链接网络库；g++ 使用上面的 -lws2_32。
#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

// 程序从这里开始执行，整个项目只有一个 main()。
int main()
{
    // 控制台使用 UTF-8，方便显示和输入中文。
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    cout << "===== C++ TCP 通信入门 =====" << endl;
    cout << "输入 1：作为服务器" << endl;
    cout << "输入 2：作为客户端" << endl;
    cout << "请选择：" << endl;

    string mode;
    getline(cin, mode);
    if (mode != "1" && mode != "2")
    {
        cout << "请选择 1 或 2。" << endl;
        return 1;
    }

    // 使用 Windows socket 前，先初始化 Winsock 2.2 网络库。
    WSADATA networkData;
    int startupResult = WSAStartup(MAKEWORD(2, 2), &networkData);
    if (startupResult != 0)
    {
        cout << "网络库初始化失败，错误码：" << startupResult << endl;
        return 1;
    }

    // 调用其他 CPP 文件中的函数，不需要在这里写具体的收发过程。
    int result;
    if (mode == "1")
    {
        result = runServer(); // 实现在 server.cpp 中。
    }
    else
    {
        result = runClient(); // 实现在 client.cpp 中。
    }

    // 上面的函数返回后，释放网络库资源，结束程序。
    WSACleanup();
    cout << "程序结束。" << endl;
    return result;
}
