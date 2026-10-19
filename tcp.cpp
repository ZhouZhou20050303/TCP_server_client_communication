#include "tcp.h"
#include <iostream>

using namespace std;

// 服务器和客户端都需要收发文字，所以把这两个函数放在一起共用。
// TCP 传递的是字节流，不保证一次 recv() 就得到一条完整消息。
// 本项目约定：以换行符 '\n' 标记每条消息的结束。

bool sendLine(SOCKET connection, const string& text)
{
    string message = text + "\n";
    int totalBytes = static_cast<int>(message.size());
    int sentBytes = 0;

    // send() 可能只发送一部分，循环把剩余字节也发送出去。
    while (sentBytes < totalBytes)
    {
        int result = send(connection,
                          message.c_str() + sentBytes, // 从尚未发送的位置开始。
                          totalBytes - sentBytes,     // 还需要发送的字节数。
                          0);

        if (result == SOCKET_ERROR || result == 0)
        {
            cout << "发送失败。" << endl;
            return false;
        }

        sentBytes += result;
    }

    return true;
}

bool receiveLine(SOCKET connection, string& text)
{
    text.clear(); // 先清空上一次接收的内容。

    while (true)
    {
        // 入门版每次读取一个字节，容易看清“读到换行就结束”的过程。
        // 这种写法以易读为主，以后学习缓冲区后可以提高效率。
        char character;
        int result = recv(connection, &character, 1, 0);

        if (result == 0)
        {
            // 返回 0 表示对方正常关闭了发送方向。
            return false;
        }

        if (result == SOCKET_ERROR)
        {
            cout << "接收失败，错误码：" << WSAGetLastError() << endl;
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
