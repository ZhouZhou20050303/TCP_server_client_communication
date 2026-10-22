#ifndef TCP_H
#define TCP_H

#define ASIO_STANDALONE
#include <asio.hpp>
#include <functional>
#include <string>

// 服务器监听本机所有 IPv4 网卡；0.0.0.0 不能作为客户端的目标地址。
const char LISTEN_IP[] = "0.0.0.0";
// mySever 是本程序内的服务器名称，输入它时使用下面的 CentOS 地址。
// 这是程序内的名称映射，没有修改系统 DNS 或 hosts 文件。
const char SERVER_NAME[] = "mySever";
const char SERVER_NAME2[] = "win_test";
const char SERVER_IP[] = "192.168.88.128";
// 当前 Windows 与 CentOS 虚拟机实验中，要查询的本机网卡名称。
// 这里只选择网卡；getLocalIP() 每次都会向系统读取实际 IP。
#ifdef _WIN32
const char LOCAL_INTERFACE[] = "VMware Network Adapter VMnet8";
#else
const char LOCAL_INTERFACE[] = "ens33";
#endif
const int SERVER_PORT = 9000;
const int CONNECT_TIMEOUT_SECONDS = 5;
const int MAX_MESSAGE_BYTES = 1000;
const int MAX_RECEIVE_BYTES = 4096;
const int MAX_PENDING_MESSAGES = 64;

// 正常运行时在各自控制台输入 /quit 退出。客户端退出不会结束服务器。
int runServer();
int runClient();

// 异步操作启动后立即返回，完成时 Asio 才调用下面这种“回调函数”。
// 因此等待连接、发送或接收时，控制台仍然可以读取用户输入。
using SendHandler = std::function<void(asio::error_code)>;
using ReceiveHandler = std::function<void(asio::error_code, std::string)>;

// 同一个连接同一时刻只启动一次发送、一次接收；两者可以同时进行。
void sendLine(asio::ip::tcp::socket& connection, const std::string& text,
              SendHandler onSent);
// 接收缓冲区属于对应的连接，保存一次读取后多出来的、不属于本行的数据。
void receiveLine(asio::ip::tcp::socket& connection, asio::streambuf& receiveBuffer,
                 ReceiveHandler onReceived);

// 主线程和网络线程都可能输出，用这个函数避免两条日志交错在一起。
void printLine(const std::string& text);

// 先通知系统停止收发，再释放 socket；已断开或尚未连接时也可以调用。
void closeConnection(asio::ip::tcp::socket& connection);

// 获取指定网卡的一个实际 IPv4 地址，无须 socket 或 TCP 连接。
// 成功返回 true，并将 IP 保存到 localIP；失败返回 false，并清空 localIP。
// 省略第二个参数时使用 LOCAL_INTERFACE，也可以传入其他网卡名称（UTF-8）。
// 同一网卡有多个 IPv4 地址时，返回系统列出的第一个有效地址。
// 这只查询所选网卡，不会改变服务器的监听地址或客户端的路由选择。
// 暂未在客户端和服务器流程中调用。
bool getLocalIP(std::string& localIP, const std::string& interfaceName = LOCAL_INTERFACE);

#endif
