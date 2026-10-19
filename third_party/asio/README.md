# Asio 1.36.0

本目录保存独立版 Asio 的官方头文件及随附实现（`.hpp`、`.ipp`），无需另装 Boost。
项目通过 `include/tcp.h` 包含 Asio。编译路径已经写入 `.vscode` 配置。
无需单独编译本目录，也不要把这里的文件加入自己的 CPP 编译列表。

- 官方源码：https://github.com/chriskohlhoff/asio/tree/asio-1-36-0
- 使用说明：https://think-async.com/Asio/asio-1.36.0/doc/asio/using.html
- 上游标签：`asio-1-36-0`
- 下载归档 SHA-256：`bcc4e7143352e4556d22cbfd0f072f352bfa87bd6f454fe8d7b1d55cdc8f8695`
- 许可证：同目录 `LICENSE_1_0.txt`（Boost Software License 1.0）。

Asio 是跨平台网络接口封装。在 Windows 上，其内部使用系统的 Winsock，
并在 MSVC 下自动链接所需系统库；我们的业务代码不直接调用这些接口。
在 Linux 上，Asio 使用对应的系统网络接口。当前 `.vscode` 编译配置针对本机 Windows/MSVC。
