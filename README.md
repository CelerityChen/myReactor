# myReactor

一个基于单 Reactor 单线程模型的高性能网络库实现。

## 项目简介

本项目旨在实现一个轻量级、高性能的网络库，采用单 Reactor 单线程模型。该模型通过事件驱动的方式处理 I/O 操作，适合高并发、低延迟的网络应用场景。

## 架构设计

### 单 Reactor 单线程模型

- **Reactor**: 负责监听和分发事件
- **单线程**: 所有 I/O 操作和事件处理都在同一个线程中完成
- **事件驱动**: 基于 epoll 实现高效的 I/O 多路复用

## 当前进度

- [x] Channel 模块 - 封装文件描述符和事件回调

## 模块说明

### Channel

Channel 模块封装了文件描述符和其关注的事件，提供了事件回调机制。主要功能包括：

- 事件注册与更新（可读、可写事件）
- 事件回调设置（读、写、错误、关闭回调）
- 与 EventLoop 的交互

## 编译

```bash
mkdir build && cd build
cmake ..
make
```

编译产物将生成在 `lib/` 目录下。

## 依赖

- C++11 或更高版本
- CMake 3.10 或更高版本
- Linux 系统（使用 epoll）

## 开发计划

- [ ] EventLoop 模块
- [ ] Poller/EPollPoller 模块
- [ ] Acceptor 模块
- [ ] TcpConnection 模块
- [ ] TcpServer 模块
- [ ] 示例程序

