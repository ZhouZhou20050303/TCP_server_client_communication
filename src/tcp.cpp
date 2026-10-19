#include "tcp.h"
#include <iostream>
#include <memory>
#include <mutex>

using namespace std;

void closeConnection(asio::ip::tcp::socket& connection)
{
    asio::error_code ignored;
    connection.shutdown(asio::ip::tcp::socket::shutdown_both, ignored);
    connection.close(ignored);
}

void printLine(const string& text)
{
    static mutex outputMutex;
    lock_guard<mutex> lock(outputMutex); // 函数结束时自动解锁。
    cout << text << endl;
}

void sendLine(asio::ip::tcp::socket& connection, const string& text,
              SendHandler onSent)
{
    // 仍然约定以换行符结束一条消息。
    // 异步发送会在本函数返回后继续，因此不能把数据保存在普通局部字符串里。
    // shared_ptr 让字符串一直保留到发送回调执行完，避免访问失效的内存。
    auto message = make_shared<string>(text + "\n");
    asio::async_write(connection, asio::buffer(*message),
        [message, onSent](asio::error_code error, size_t)
        {
            onSent(error);
        });
}

void receiveLine(asio::ip::tcp::socket& connection, asio::streambuf& receiveBuffer,
                 ReceiveHandler onReceived)
{
    // 遇到换行才完成；TCP 分段、合并读取不会破坏消息边界。
    // 缓冲区由调用者保存，下一次接收可以继续使用里面剩下的数据。
    asio::async_read_until(connection, receiveBuffer, '\n',
        [&receiveBuffer, onReceived](asio::error_code error, size_t)
        {
            if (error)
            {
                onReceived(error, "");
                return;
            }

            istream input(&receiveBuffer);
            string text;
            getline(input, text); // 取走一行，不包含末尾的换行符。
            onReceived(error, text);
        });
}
