#include "tcp.h"
#include <iostream>

using namespace std;

// 由 main() 调用；客户端主动连接服务器，再根据用户输入发送消息。
int runClient()
{
    // 1. 创建 TCP socket。
    SOCKET connection = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (connection == INVALID_SOCKET)
    {
        cout << "创建 socket 失败。" << endl;
        return 1;
    }

    // 2. 填写要连接的服务器地址，IP 和端口必须与服务器一致。
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(SERVER_PORT);
    inet_pton(AF_INET, SERVER_IP, &address.sin_addr);

    // 3. connect() 主动发起连接，所以应先在另一个终端启动服务器。
    cout << "正在连接服务器……" << endl;
    if (connect(connection, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR)
    {
        cout << "连接失败，请先在另一个窗口启动服务器。" << endl;
        closesocket(connection);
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

    // 5. 关闭通信 socket，返回 main()。
    closesocket(connection);
    return 0;
}
