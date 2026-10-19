// 这两行和最后的 #endif 避免同一个头文件被重复包含。
#ifndef TCP_H
#define TCP_H

// 使用独立版 Asio，不需要另外安装 Boost。
// Asio 的头文件放在 third_party/asio/include，VS Code 已配置好查找路径。
#define ASIO_STANDALONE
#include <asio.hpp>
#include <string>

// 两端共用的设置放在这里，修改时只需要改一处。
// 127.0.0.1 是本机回环地址，9000 是服务器监听的端口。
const char SERVER_IP[] = "127.0.0.1";
const int SERVER_PORT = 9000;
const int MAX_MESSAGE_BYTES = 1000;

// 启动服务器：等待一个客户端连接，接收文字并回复。
// 返回 0 表示正常结束，返回 1 表示启动失败。
int runServer();

// 启动客户端：连接服务器，让用户输入文字并显示回复。
int runClient(); 

// 发送一行文字，成功返回 true，失败返回 false。
// asio::ip::tcp::socket 是 Asio 提供的 TCP 套接字类，负责管理实际连接。
// connection 用引用传递：两个函数操作的是同一个连接，不复制 socket。
// const string& 表示只读取传入的字符串，避免复制一份。
bool sendLine(asio::ip::tcp::socket& connection, const std::string& text);

// 接收一行文字，并通过引用参数 text 把内容交给调用者。
// 收到完整一行返回 true，断线或接收失败返回 false。
bool receiveLine(asio::ip::tcp::socket& connection, std::string& text);

#endif
