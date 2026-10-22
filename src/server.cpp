#include "tcp.h"
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <thread>

using namespace std;

// 每个客户端有自己的连接、接收缓冲区和编号，彼此不会混用数据。
struct ServerConnection
{
    asio::ip::tcp::socket socket;
    asio::streambuf receiveBuffer;
    int number;

    ServerConnection(asio::io_context& context, int clientNumber)
        : socket(context), receiveBuffer(MAX_RECEIVE_BYTES + 1), number(clientNumber)
    {
    }
};

struct ServerState
{
    // 声明顺序决定析构顺序：context 最先创建、最后销毁。
    asio::io_context context;
    asio::ip::tcp::acceptor listener{context};
    map<int, shared_ptr<ServerConnection>> clients;
    int nextNumber = 1;
};

void receiveFromClient(ServerState& server, shared_ptr<ServerConnection> client);
void removeClient(ServerState& server, shared_ptr<ServerConnection> client);
void quitClient(ServerState& server, int number);
void acceptNextClient(ServerState& server);

int runServer()
{
    ServerState server;
    // 监听本机所有 IPv4 网卡，既能接收回环连接，也能接收另一台电脑的连接。
    asio::ip::tcp::endpoint address(asio::ip::make_address(LISTEN_IP), SERVER_PORT);
    asio::error_code error;

    server.listener.open(address.protocol(), error);
#ifndef _WIN32
    // Linux 上允许服务器重启后重新绑定端口，避免旧连接的 TIME_WAIT 影响启动。
    if (!error)
        server.listener.set_option(asio::socket_base::reuse_address(true), error);
#endif
    if (!error)
        server.listener.bind(address, error);
    if (!error)
        server.listener.listen(asio::socket_base::max_listen_connections, error);
    if (error)
    {
        printLine("服务器启动失败，错误码：" + to_string(error.value()));
        printLine("请检查端口是否已被其他服务器占用。");
        return 1;
    }

    string myIP;
    getLocalIP (myIP);
    printLine(string("服务器已启动：") + myIP + ":" + to_string(SERVER_PORT));
    if (myIP=="192.168.88.128")
        printLine(string("服务器名称：") + SERVER_NAME + "；正在监听本机所有 IPv4 网卡。");
    else
        printLine(string("服务器名称：") + SERVER_NAME2 + "；正在监听本机所有 IPv4 网卡。");
    printLine("在本窗口输入 /quit 关闭服务器。");
    printLine("输入 /quit n 断开 n 号客户端，例如 /quit 2；其他客户端继续通信。");
    acceptNextClient(server);

    // 一个线程负责网络，当前线程负责键盘；等待网络时也能随时输入 /quit。
    thread networkThread([&server] { server.context.run(); });
    string command;
    while (getline(cin, command))
    {
        // 把整行命令拆成操作名和编号，空格、制表符都可以作为分隔。
        istringstream input(command);
        string action;
        input >> action;
        if (action == "/quit")
        {
            input >> ws; // 跳过空白；后面没有内容时，表示关闭整个服务器。
            if (input.eof())
                break;

            int number;
            string extra;
            // 编号必须是正整数，而且后面不能再带其他参数。
            if ((input >> number) && number > 0 && !(input >> extra))
            {
                // clients 和 socket 都由网络线程操作；按值捕获本次输入的编号。
                asio::post(server.context, [&server, number] { quitClient(server, number); });
                continue;
            }
        }
        printLine("命令格式：/quit 关闭服务器；/quit n 断开 n 号客户端。");
    }

    // 把关闭操作交给网络线程，避免两个线程同时操作同一个 socket。
    // 输入流被关闭（例如关闭输入管道）时，也执行这段清理。
    asio::post(server.context, [&server]
        {
            asio::error_code ignored;
            server.listener.close(ignored);
            for (auto& entry : server.clients)
                closeConnection(entry.second->socket);
            server.context.stop();
        });
    networkThread.join(); // 等待网络线程结束，局部对象才可以安全销毁。
    printLine("服务器已关闭。");
    return 0;
}


void removeClient(ServerState& server, shared_ptr<ServerConnection> client)
{
    // 主动关闭后，原来的异步操作可能再回调一次；同一连接只清理、提示一次。
    if (server.clients.erase(client->number) == 0)
        return;
    closeConnection(client->socket);
    printLine("客户端 " + to_string(client->number) + " 已断开，服务器继续接收其他连接。");
}

void quitClient(ServerState& server, int number)
{
    // find() 只查找已有编号，不会因为编号不存在而插入新元素。
    auto found = server.clients.find(number);
    if (found == server.clients.end())
    {
        printLine("客户端 " + to_string(number) + " 当前未连接。");
        return;
    }
    removeClient(server, found->second);
}

void receiveFromClient(ServerState& server, shared_ptr<ServerConnection> client)
{
    // 捕获 shared_ptr：即使客户端从 clients 表中移除，回调结束前对象仍然存在。
    receiveLine(client->socket, client->receiveBuffer,
        [&server, client](asio::error_code error, string message)
        {
            // /quit n 已经关闭该连接时，忽略随后到达的旧回调。
            if (!client->socket.is_open())
                return;
            if (error)
            {
                if (error == asio::error::not_found)
                    printLine("客户端消息超过接收上限，关闭该连接。");
                removeClient(server, client);
                return;
            }

            printLine("客户端 " + to_string(client->number) + " 说：" + message);
            string reply = message.size() > MAX_MESSAGE_BYTES
                ? "消息太长，请缩短后再发送。" : "收到：" + message;

            // 先回复这一条，再接收下一条，保证同一连接的发送不会重叠。
            // 别的客户端不需要等待这个客户端的读写完成。
            sendLine(client->socket, reply,
                [&server, client](asio::error_code sendError)
                {
                    if (!client->socket.is_open())
                        return;
                    if (sendError)
                        removeClient(server, client);
                    else
                        receiveFromClient(server, client);
                });
        });
}

void acceptNextClient(ServerState& server)
{
    auto client = make_shared<ServerConnection>(server.context, server.nextNumber++);
    server.listener.async_accept(client->socket,
        [&server, client](asio::error_code error)
        {
            if (!error)
            {
                server.clients[client->number] = client;
                printLine("客户端 " + to_string(client->number) + " 已连接！");
                // TCP 已经记录了对方地址，不需要客户端再发一条消息报告自己的 IP。
                asio::error_code addressError;
                auto peer = client->socket.remote_endpoint(addressError);
                if (!addressError)
                    printLine("客户端地址：" + peer.address().to_string() + ":" + to_string(peer.port()));
                receiveFromClient(server, client);
            }
            else if (error != asio::error::operation_aborted)
            {
                printLine("接受连接失败，错误码：" + to_string(error.value()));
            }

            // 不关闭监听器：每接待一个客户端，都继续等待下一个。
            if (server.listener.is_open())
                acceptNextClient(server);
        });
}
