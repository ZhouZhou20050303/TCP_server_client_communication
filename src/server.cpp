#include "tcp.h"
#include <deque>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <thread>

using namespace std;

// 每个客户端有自己的连接、接收缓冲区、发送队列和编号，彼此不会混用数据。
struct ServerConnection
{
    asio::ip::tcp::socket socket;
    asio::streambuf receiveBuffer;
    // 服务器回显和其他客户端转来的消息，都放入这个队列，依次发送。
    deque<string> pendingMessages;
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
void sendNextToClient(ServerState& server, shared_ptr<ServerConnection> client);
bool sendToClient(ServerState& server, shared_ptr<ServerConnection> client, const string& message);
void handleClientMessage(ServerState& server, shared_ptr<ServerConnection> client, const string& message);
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

void sendNextToClient(ServerState& server, shared_ptr<ServerConnection> client)
{
    if (!client->socket.is_open() || client->pendingMessages.empty())
        return;

    // 每次只发送队首的一条。发送完成后，才能开始发送下一条。
    sendLine(client->socket, client->pendingMessages.front(),
        [&server, client](asio::error_code error)
        {
            if (!client->socket.is_open())
                return;
            if (error)
            {
                removeClient(server, client);
                return;
            }
            client->pendingMessages.pop_front();
            if (!client->pendingMessages.empty())
                sendNextToClient(server, client);
        });
}

bool sendToClient(ServerState& server, shared_ptr<ServerConnection> client, const string& message)
{
    if (!client->socket.is_open())
        return false;
    if (client->pendingMessages.size() >= MAX_PENDING_MESSAGES)
    {
        printLine("客户端 " + to_string(client->number) + " 待发送消息较多，本条未加入队列。");
        return false;
    }

    client->pendingMessages.push_back(message);
    // 原来的队列为空，才需要在这里启动发送；否则由上一次发送的回调继续处理。
    if (client->pendingMessages.size() == 1)
        sendNextToClient(server, client);
    return true; // 只表示加入了发送队列，不代表对方已经收到或阅读。
}

void handleClientMessage(ServerState& server, shared_ptr<ServerConnection> client, const string& message)
{
    if (message.size() > MAX_MESSAGE_BYTES)
    {
        sendToClient(server, client, "消息太长，请缩短后再发送。");
        return;
    }

    istringstream input(message);
    string action;
    input >> action;
    if (action != "/send")
    {
        // 普通文字保留原来的回显功能；客户端发来的 /quit n 也不会关闭别人。
        sendToClient(server, client, "收到：" + message);
        return;
    }

    // 例如 /send 2 你好：先取编号，再把这一行剩下的文字作为消息内容。
    string numberText;
    input >> numberText;
    istringstream numberInput(numberText);
    int number;
    string extra;
    string text;
    getline(input >> ws, text);
    // 编号必须完整地表示一个正整数，不能写成 2abc、2.5，也不能超过 int 范围。
    if (!(numberInput >> number) || number <= 0 || (numberInput >> extra) || text.empty())
    {
        sendToClient(server, client, "命令格式：/send 编号 消息内容，例如 /send 2 你好。");
        return;
    }

    // clients 保存服务器与各个客户端的连接，find() 根据接收方编号查找连接。
    auto found = server.clients.find(number);
    if (found == server.clients.end())
    {
        sendToClient(server, client, to_string(number) + " 号客户端不在线。");
        return;
    }

    // client 是发送方，found->second 是接收方；它们通常是两个不同的连接。
    // 发送方编号由服务器从连接中取得，不使用客户端自己填写的身份。
    string forwarded = to_string(client->number) + " 号客户端：" + text;
    if (!sendToClient(server, found->second, forwarded))
    {
        sendToClient(server, client, "转发失败：" + to_string(number)
            + " 号客户端暂时无法接收，本条消息未加入发送队列。");
        return;
    }
    sendToClient(server, client, "已加入发往 " + to_string(number) + " 号客户端的发送队列。");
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
            handleClientMessage(server, client, message);

            // 发送由每个连接的队列负责，接收可以继续等待下一条消息。
            // 同一个 socket 可以同时接收和发送，但不能同时启动两次发送。
            if (client->socket.is_open())
                receiveFromClient(server, client);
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
                // 把服务器分配的编号告诉客户端，方便其他客户端给它发消息。
                sendToClient(server, client, "你的客户端编号是 " + to_string(client->number)
                    + "，断开重连后会获得新编号。");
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
