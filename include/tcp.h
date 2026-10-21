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
const char SERVER_IP[] = "192.168.88.128";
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

#endif
