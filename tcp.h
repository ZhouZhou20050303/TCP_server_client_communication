// 这两行和最后的 #endif 避免同一个头文件被重复包含。
#ifndef TCP_H
#define TCP_H

// winsock2.h 提供 SOCKET 类型及网络函数，必须在 windows.h 之前包含。
#include <winsock2.h>
#include <ws2tcpip.h>
#include <string>

// 两端共用的设置放在这里，修改时只需要改一处。
// 127.0.0.1 是本机回环地址，9000 是服务器监听的端口。
const char SERVER_IP[] = "127.0.0.1";
const int SERVER_PORT = 9000;
const int MAX_MESSAGE_BYTES = 1000;

// 头文件写“声明”：告诉编译器函数叫什么、参数是什么、返回什么。
// 函数的具体实现写在 CPP 文件中；不要直接 #include 某个 CPP 文件。

// 启动服务器：等待一个客户端连接，接收文字并回复。
// 返回 0 表示正常结束，返回 1 表示启动失败。
int runServer();

// 启动客户端：连接服务器，让用户输入文字并显示回复。
int runClient();

// 发送一行文字，成功返回 true，失败返回 false。
// const string& 表示只读取传入的字符串，避免复制一份。
bool sendLine(SOCKET connection, const std::string& text);

// 接收一行文字，并通过引用参数 text 把内容交给调用者。
// 收到完整一行返回 true，断线或接收失败返回 false。
bool receiveLine(SOCKET connection, std::string& text);

#endif
