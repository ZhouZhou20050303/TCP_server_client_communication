#include "tcp.h"
#include <iostream>

using namespace std;

// 由 main() 调用；客户端主动连接服务器，再根据用户输入发送消息。
int runClient()
{
    // 1. io_context 为 Asio 对象提供运行环境，必须比 socket 活得更久。
    // 所以先创建 context，再创建 connection。这里全用同步接口，无须调用 run()。
    asio::io_context context;
    asio::ip::tcp::socket connection(context);
    asio::error_code error;

    // 2. endpoint 保存 IP 和端口；make_address() 把 IP 字符串转成地址对象。
    // 端口直接填 9000，字节序转换由 Asio 内部处理。
    asio::ip::tcp::endpoint address(asio::ip::make_address(SERVER_IP), SERVER_PORT);

    // 3. connect() 主动发起连接，所以应先在另一个终端启动服务器。
    cout << "正在连接服务器……" << endl;
    // connect() 会在需要时打开底层 socket，并尝试连接到 address。
    connection.connect(address, error);
    if (error)
    {
        cout << "连接失败，请先在另一个窗口启动服务器。" << endl;
        cout << "错误码：" << error.value() << endl;
        return 1;
    }

    cout << "连接成功！输入文字后按回车，输入 quit 退出。" << endl;

    // 4. 每次先发送用户输入，再等待服务器回复。
    while (true)
    {
        cout << "请输入：" << endl;
        string message;
        if (!getline(cin, message))
        {
            break; // 输入结束时退出，不再继续等待。
        }

        // size() 统计字节数，一个中文字符通常占多个 UTF-8 字节。
        if (message.size() > MAX_MESSAGE_BYTES)
        {
            cout << "消息太长，请输入 " << MAX_MESSAGE_BYTES
                 << " 字节以内的文字。" << endl;
            continue;
        }

        if (!sendLine(connection, message))
        {
            break;
        }

        string reply;
        if (!receiveLine(connection, reply))
        {
            cout << "服务器连接已结束。" << endl;
            break;
        }

        cout << "服务器回复：" << reply << endl;
        if (message == "quit")
        {
            break; // 读到服务器的告别消息后再退出。
        }
    }

    // 5. 返回 main()。connection 是局部对象，离开函数时会析构并自动关闭连接。
    // 即使前面提前 return，这个自动清理过程也会发生。
    return 0;
}
