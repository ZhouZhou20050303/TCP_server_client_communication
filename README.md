# TCP

一个 main()，启动时输入 1 运行服务器，输入 2 运行客户端。
使用独立版 Asio，同一份 C++ 源码用于 Windows 和 Linux。

## 客户端地址

选择客户端后，按提示输入服务器 IPv4 地址，端口固定为 9000。

- 输入 `192.168.88.128`：连接 CentOS 虚拟机。
- 输入 `mySever` 或直接回车：同样连接 `192.168.88.128`。
- 输入 `127.0.0.1`：连接当前电脑上另一个窗口启动的服务器。

`mySever` 是本程序内的名称映射，不是已注册的 DNS 域名，也没有修改系统 hosts 文件。
因此其他程序不一定能识别这个名字。本版接受 IPv4 地址和这个固定名称。
以后虚拟机 IP 改变，可以直接输入新 IP；要更新名称对应的 IP，修改 `include/tcp.h` 中的 `SERVER_IP` 并重新编译。

服务器监听 `0.0.0.0:9000`，表示接收本机所有 IPv4 网卡上的连接。客户端应输入服务器实际 IP。
服务器会显示连接进来的客户端 IP 和端口，这些信息由 TCP 提供。

两端都在各自窗口输入 `/quit` 退出。客户端断开不影响服务器；服务器关闭也不会结束客户端。
连接被拒绝或等待超过 5 秒会提示失败；再次输入消息会尝试重连原先选定的地址。
未完成的消息不自动重发。若要换另一台服务器，退出客户端后重新选择地址。

## Windows

VS Code 打开外层 TCP 文件夹，按 F5 运行。现有配置使用本机 MSVC。
双击 `build/tcp_demo.exe` 可以再开一个窗口。修改源文件后先重新编译。

## CentOS

把 `src`、`include`、`third_party` 三个文件夹复制到 Linux 的同一个项目目录，保留层级。
在该目录打开终端。如果使用先前安装的 devtoolset-11，先启用它，再编译：

```bash
source /opt/rh/devtoolset-11/enable
mkdir -p build
g++ -std=c++14 -g -Wall -Wextra -pthread -Iinclude -Ithird_party/asio/include src/*.cpp -o build/tcp_demo
./build/tcp_demo
```

输入 `1` 启动服务器，再到 Windows 启动客户端，输入 `2`，地址输入 `mySever`。
Linux 需要重新编译源文件，不能直接运行 Windows 生成的 exe；现有 `.vscode` 编译配置用于 Windows。

如果两台系统之间无法连接，先确认虚拟机当前 IP 仍是 `192.168.88.128`、服务器已运行、虚拟机网络允许 Windows 访问。
如果 CentOS 的 firewalld 正在运行，并且其当前活动区域拦截 9000/TCP，可在该区域放行此端口。

