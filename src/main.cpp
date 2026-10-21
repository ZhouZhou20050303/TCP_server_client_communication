/*
    C++ TCP 通信入门（Asio 持续运行版）

    文件分工：
    main.cpp   ：程序入口，选择服务器或客户端。
    tcp.h      ：函数声明和公共常量。
    tcp.cpp    ：异步发送、接收一行文字和安全输出的公共函数。
    server.cpp ：服务器的连接和回复逻辑。
    client.cpp ：客户端的连接和输入逻辑。
*/

#include "tcp.h"
#include <iostream>
#include <exception>

// Windows 的控制台编码设置；网络收发代码本身使用跨平台的 Asio。
#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

// 程序从这里开始执行，整个项目只有一个 main()。
int main()
{
    // 控制台使用 UTF-8，方便显示和输入中文。这两行不是网络函数。
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    cout << "===== C++ TCP 通信入门 =====" << endl;
    cout << "输入 1：作为服务器" << endl;
    cout << "输入 2：作为客户端" << endl;
    cout << "请选择：" << endl;

    string mode;
    getline(cin, mode);
    if (mode != "1" && mode != "2")
    {
        cout << "请选择 1 或 2。" << endl;
        return 1;
    }

    // 调用其他 CPP 文件中的函数；不再手动初始化或清理系统网络库。
    int result = 1;
    try
    {
        if (mode == "1")
        {
            result = runServer(); // 实现在 server.cpp 中。
        }
        else
        {
            result = runClient(); // 实现在 client.cpp 中。
        }
    }
    catch (const std::exception& error)
    {
        // 通常的网络错误在各函数内处理；这里处理对象创建等操作的异常。
        // 局部 Asio 对象会在退出函数时自动释放资源。
        cout << "程序运行失败：" << error.what() << endl;
        result = 1;
    }

    cout << "程序结束。" << endl;
    return result;
}
