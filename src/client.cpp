#include "tcp.h"
#include <deque>
#include <iostream>
#include <memory>
#include <thread>

using namespace std;

// 保存“一次连接”使用的数据。服务器断开后重连，会创建新的 ClientConnection。
struct ClientConnection
{
    // Asio 提供的 TCP 套接字类；记录收发地址与内容
    asio::ip::tcp::socket socket;
    // Asio 的接收缓冲区类，用来暂存从 TCP 连接读到的字节。
    asio::streambuf receiveBuffer;
    // 排队发送，避免同一个 socket 上同时启动多次写入。
    deque<string> pendingMessages; 

    bool connected = false;

    // 构造函数
    explicit ClientConnection(asio::io_context& context)
        : socket(context), receiveBuffer(MAX_RECEIVE_BYTES + 1)
    {
    }
};

// 保存“整个客户端”的状态。即使一次连接失败，客户端仍然可以继续运行。
struct ClientState
{
    asio::io_context context;//网络运行环境
    shared_ptr<ClientConnection> current;//当前连接指针
};

void disconnect(ClientState& client, shared_ptr<ClientConnection> connection, const string& reason);
void receiveReply(ClientState& client, shared_ptr<ClientConnection> connection);
void sendNextMessage(ClientState& client, shared_ptr<ClientConnection> connection);
void connectToServer(ClientState& client, shared_ptr<ClientConnection> connection);
void submitMessage(ClientState& client, const string& message);

//客户端正式调用
int runClient()
{
    ClientState client;
    // 即使暂时没有连接或网络任务，也让网络线程等待以后提交的输入任务。
    auto work = asio::make_work_guard(client.context);
    connectToServer(client, make_shared<ClientConnection>(client.context));//client.context构造一个ClientConnection类的指针
    thread networkThread([&client] { client.context.run(); });

    printLine("客户端已启动：随时输入文字，输入 /quit 退出。");
    string message;
    while (getline(cin, message))
    {
        // /quit 是当前窗口的控制命令，不发送给服务器。
        if (message == "/quit")
            break;
        if (message.size() > MAX_MESSAGE_BYTES)
        {
            printLine("消息太长，请输入 " + to_string(MAX_MESSAGE_BYTES) + " 字节以内的文字。");
            continue;
        }

        // 按值捕获 message，防止下一次 getline 覆盖尚未发送的内容。
        // 网络状态只由网络线程访问，因此不用给连接和队列再加锁。
        asio::post(client.context, [&client, message] { submitMessage(client, message); });
    }

    asio::post(client.context, [&client]
        {
            if (client.current)
            {
                closeConnection(client.current->socket);
            }
            client.context.stop();
        });
    networkThread.join();
    printLine("客户端已关闭。");
    return 0;
}

void disconnect(ClientState& client, shared_ptr<ClientConnection> connection, const string& reason)
{
    // 旧连接被取消后，回调可能稍晚执行；不能让它影响新连接。
    if (client.current != connection)
        return;

    closeConnection(connection->socket);
    client.current.reset();
    printLine(reason);
    if (!connection->pendingMessages.empty())
        printLine("尚未完成的消息不自动重发，请确认后重新输入。");
    printLine("客户端继续运行：输入消息重试连接，输入 /quit 退出。");
}

void receiveReply(ClientState& client, shared_ptr<ClientConnection> connection)
{
    receiveLine(connection->socket, connection->receiveBuffer,
        [&client, connection](asio::error_code error, string reply)
        {
            if (client.current != connection)
                return;
            if (error)
            {
                disconnect(client, connection, "服务器连接已断开。");
                return;
            }
            printLine("服务器回复：" + reply);
            receiveReply(client, connection); // 持续接收回复，不占用键盘输入线程。
        });
}

void sendNextMessage(ClientState& client, shared_ptr<ClientConnection> connection)
{
    sendLine(connection->socket, connection->pendingMessages.front(),
        [&client, connection](asio::error_code error)
        {
            if (client.current != connection)
                return;
            if (error)
            {
                disconnect(client, connection, "发送失败，服务器可能已关闭。");
                return;
            }
            connection->pendingMessages.pop_front();
            if (!connection->pendingMessages.empty())
                sendNextMessage(client, connection);
        });
}

void connectToServer(ClientState& client, shared_ptr<ClientConnection> connection)
{
    client.current = connection;
    printLine("正在连接服务器……");
    asio::ip::tcp::endpoint address(asio::ip::make_address(SERVER_IP), SERVER_PORT);
    // 异步连接：服务器没启动，或者连接正在等待时，也不会阻塞用户输入。
    connection->socket.async_connect(address,
        [&client, connection](asio::error_code error)
        {
            if (client.current != connection)
                return;
            if (error)
            {
                disconnect(client, connection, "连接失败：服务器未启动或不可用，当前无法传输。");
                return;
            }
            connection->connected = true;
            printLine("连接成功！可以发送消息。");
            receiveReply(client, connection);
            if (!connection->pendingMessages.empty())
                sendNextMessage(client, connection);
        });
}

void submitMessage(ClientState& client, const string& message)
{
    if (!client.current)
    {
        // 失败的旧连接不复用；新消息会尝试建立新连接。
        auto connection = make_shared<ClientConnection>(client.context);
        connection->pendingMessages.push_back(message);
        connectToServer(client, connection);
        return;
    }

    auto connection = client.current;
    if (connection->pendingMessages.size() >= MAX_PENDING_MESSAGES)
    {
        printLine("待发送消息较多，本条未加入队列，请稍后重新输入。");
        return;
    }
    connection->pendingMessages.push_back(message);
    if (connection->connected && connection->pendingMessages.size() == 1)
        sendNextMessage(client, connection);
}