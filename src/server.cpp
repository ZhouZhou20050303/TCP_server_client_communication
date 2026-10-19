#include "tcp.h"
#include <iostream>

using namespace std;

// 由 main() 调用；本函数负责一次完整的服务器通信过程。
int runServer()
{
    // 1. io_context 提供 Asio 运行环境；本版使用同步接口，无须调用 run()。
    asio::io_context context;
    asio::error_code error;

    // endpoint 把 IP 和端口放在一起，字节序转换由 Asio 处理。
    asio::ip::tcp::endpoint address(asio::ip::make_address(SERVER_IP), SERVER_PORT);

    // acceptor 是专门用来监听和接受连接的类。
    // address.protocol() 根据 127.0.0.1 这个 IPv4 地址选择 TCP/IPv4。
    asio::ip::tcp::acceptor listenSocket(context);
    listenSocket.open(address.protocol(), error);
    if (error)
    {
        cout << "创建监听 socket 失败，错误码：" << error.value() << endl;
        return 1;
    }

    // 2. 把监听 socket 绑定到服务器地址。
    listenSocket.bind(address, error);
    if (error)
    {
        cout << "绑定端口失败，错误码：" << error.value() << endl;
        cout << "请检查是否已经运行了另一份服务器。" << endl;
        // 提前返回时，局部 Asio 对象也会析构，自动释放它们管理的资源。
        return 1;
    }

    // 3. 开始监听。参数 1 是等待连接队列长度的提示值。
    listenSocket.listen(1, error);
    if (error)
    {
        cout << "监听失败，错误码：" << error.value() << endl;
        return 1;
    }

    cout << "服务器已启动：" << SERVER_IP << ":" << SERVER_PORT << endl;
    cout << "正在等待客户端连接……" << endl;

    // 4. accept() 会等待客户端连接，成功后把新连接交给 connection 管理。
    // listenSocket 负责接待连接；connection 负责和已连接的客户端收发。
    asio::ip::tcp::socket connection(context);
    listenSocket.accept(connection, error);
    if (error)
    {
        cout << "接受客户端连接失败，错误码：" << error.value() << endl;
        return 1;
    }

    // 入门版只接待一个客户端，建立连接后不再监听新的连接。
    // 这里只关闭监听器，不会关闭已经建立的 connection。
    listenSocket.close(error);
    if (error)
    {
        cout << "关闭监听 socket 失败，错误码：" << error.value() << endl;
        return 1;
    }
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

    // 6. 返回 main()。connection 离开作用域时析构，自动关闭通信 socket。
    // context 最先创建、最后销毁，保证网络对象清理时运行环境仍然存在。
    return 0;
}
