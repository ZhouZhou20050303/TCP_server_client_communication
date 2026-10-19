#include "tcp.h"
#include <iostream>

using namespace std;

// 服务器和客户端都需要收发文字，所以把这两个函数放在一起共用。
// TCP 传递的是字节流，不保证一次底层读取就得到一条完整消息。
// 本项目约定：以换行符 '\n' 标记每条消息的结束。

bool sendLine(asio::ip::tcp::socket& connection, const string& text)
{
    string message = text + "\n";
    asio::error_code error; // 保存这次操作的错误信息；没有错误时可以当作 false。

    // buffer() 告诉 Asio 数据放在哪里、有多少字节，并不复制字符串。
    // write() 会处理分次写入，直到所有字节写完或发生错误。
    // 这里使用同步接口：完成这次操作之后，程序才会继续执行下一行。
    asio::write(connection, asio::buffer(message), error);
    if (error)
    {
        cout << "发送失败，错误码：" << error.value() << endl;
        return false;
    }

    // 成功表示数据已经交给本机网络系统，不代表对方程序已经处理完毕。
    return true;
}

bool receiveLine(asio::ip::tcp::socket& connection, string& text)
{
    text.clear(); // 先清空上一次接收的内容。

    while (true)
    {
        // 入门版每次读取一个字节，容易看清“读到换行就结束”的过程。
        // 这种写法以易读为主，以后学习缓冲区后可以提高效率。
        char character = '\0';
        asio::error_code error;
        // read() 等待缓冲区填满或发生错误；这里缓冲区只有 1 字节。
        asio::read(connection, asio::buffer(&character, 1), error);

        if (error == asio::error::eof)
        {
            // eof 表示对方正常关闭了发送方向，不再有数据可读。
            return false;
        }

        if (error)
        {
            cout << "接收失败，错误码：" << error.value() << endl;
            return false;
        }

        if (character == '\n')
        {
            return true; // 一条消息收完，不把末尾的换行存进 text。
        }

        // 即使对方一直不发换行，也不让字符串无限增长。
        if (text.size() >= 4096)
        {
            cout << "收到的消息过长，结束连接。" << endl;
            return false;
        }

        text += character;
    }
}
