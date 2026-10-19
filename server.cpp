#include "tcp.h"
#include <iostream>

using namespace std;

// 由 main() 调用；本函数负责一次完整的服务器通信过程。
int runServer()
{
    // 1. 创建监听 socket。
    // AF_INET 表示 IPv4，SOCK_STREAM 表示字节流，IPPROTO_TCP 指定 TCP。
    SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSocket == INVALID_SOCKET)
    {
        cout << "创建 socket 失败。" << endl;
        return 1;
    }

    // 2. 填写地址，并将监听 socket 绑定到这个地址和端口。
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(SERVER_PORT); // 把端口转换成网络字节序。
    inet_pton(AF_INET, SERVER_IP, &address.sin_addr); // 把 IP 文字转换成地址。

    // bind() 接收 sockaddr 指针，所以这里需要转换地址结构的指针类型。
    if (bind(listenSocket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR)
    {
        cout << "绑定端口失败，错误码：" << WSAGetLastError() << endl;
        cout << "请检查是否已经运行了另一份服务器。" << endl;
        closesocket(listenSocket);
        return 1;
    }

    // 3. 开始监听。参数 1 是等待连接队列长度的提示值。
    if (listen(listenSocket, 1) == SOCKET_ERROR)
    {
        cout << "监听失败。" << endl;
        closesocket(listenSocket);
        return 1;
    }

    cout << "服务器已启动：" << SERVER_IP << ":" << SERVER_PORT << endl;
    cout << "正在等待客户端连接……" << endl;

    // 4. accept() 会等待客户端连接，成功后返回一个新的通信 socket。
    // listenSocket 负责接待连接；connection 负责和已连接的客户端收发。
    SOCKET connection = accept(listenSocket, nullptr, nullptr);
    if (connection == INVALID_SOCKET)
    {
        cout << "接受客户端连接失败。" << endl;
        closesocket(listenSocket);
        return 1;
    }

    // 入门版只接待一个客户端，建立连接后不再监听新的连接。
    closesocket(listenSocket);
    cout << "客户端已连接！" << endl;

    // 5. 先接收一条消息，再回复一条；重复这个过程。
    while (true)
    {
        string message;
        if (!receiveLine(connection, message))
        {
            cout << "客户端连接已结束。" << endl;
            break;
        }

        cout << "客户端说：" << message << endl;
        if (message == "quit")
        {
            sendLine(connection, "再见！");
            break;
        }

        string reply;
        if (message.size() > MAX_MESSAGE_BYTES)
        {
            reply = "消息太长，请缩短后再发送。";
        }
        else
        {
            reply = "收到：" + message;
        }

        if (!sendLine(connection, reply))
        {
            break;
        }
    }

    // 6. 关闭通信 socket，返回 main()，由 main() 清理网络库。
    closesocket(connection);
    return 0;
}
