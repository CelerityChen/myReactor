# myReactor

一个基于单 Reactor 单线程模型的高性能网络库实现。

## 项目简介

本项目是一个轻量级、高性能的网络库，采用单 Reactor 单线程模型。该模型通过事件驱动的方式处理 I/O 操作，适合高并发、低延迟的网络应用场景。项目使用 C++14 实现，基于 Linux epoll 实现高效的 I/O 多路复用。

## 架构设计

### 单 Reactor 单线程模型

- **Reactor (EventLoop)**: 负责监听和分发事件，是整个网络库的核心
- **单线程**: 所有 I/O 操作和事件处理都在同一个线程中完成，避免了线程同步的复杂性
- **事件驱动**: 基于 epoll 实现高效的 I/O 多路复用
- **模块化设计**: 清晰的模块划分，便于理解和维护

### 核心模块

- **Channel**: 封装文件描述符和事件回调
- **Poller**: 基于 epoll 的 I/O 多路复用器
- **EventLoop**: 事件循环，协调 Channel 和 Poller
- **Acceptor**: 接受新连接
- **TcpConnection**: TCP 连接管理
- **TcpServer**: TCP 服务器封装

## 已实现功能

- [x] **Channel 模块** - 封装文件描述符和事件回调
- [x] **Poller 模块** - 基于 epoll 的 I/O 多路复用
- [x] **EventLoop 模块** - 事件循环核心
- [x] **Acceptor 模块** - 接受新连接
- [x] **TcpConnection 模块** - TCP 连接管理
- [x] **TcpServer 模块** - TCP 服务器封装
- [x] **EchoServer 示例** - 完整的回显服务器示例

## 编译

```bash
mkdir build && cd build
cmake ..
make
```

编译产物：
- 共享库：`lib/libmyreactor.so`
- 示例程序：`bin/EchoServer`

## 运行示例

```bash
# 运行 EchoServer
./bin/EchoServer

# 使用 telnet 或 nc 测试
telnet localhost 8000
# 或
nc localhost 8000
```

## 依赖

- C++14 或更高版本
- CMake 3.10 或更高版本
- Linux 系统（使用 epoll）

## 项目特点

- **单线程模型**: 避免线程同步开销，适合 I/O 密集型应用
- **事件驱动**: 基于 epoll 的高效事件处理
- **模块化设计**: 清晰的模块划分，易于扩展
- **现代 C++**: 使用 C++14 特性，代码简洁高效

