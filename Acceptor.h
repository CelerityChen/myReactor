#pragma once

#include <memory>
#include <functional>
#include "Channel.h"

class EventLoop;

/**
 * @brief Acceptor 类 - 接受新连接
 * 
 * Acceptor 负责：
 * 1. 创建和绑定监听 socket
 * 2. 接受新的客户端连接
 * 3. 为新连接创建 TcpConnection
 * 
 * 这是 Reactor 模式中的接受器组件，专门处理新连接建立。
 */
class Acceptor
{
    // 新连接建立的回调函数类型：参数为新连接的 socket fd 和 客户端地址
    // 用于在 Acceptor 接受新连接时调用回调函数
    using NewConnectionCallback = std::function<void(int sockfd, const struct sockaddr_in&)>;

    public:
        Acceptor(EventLoop* loop, const struct sockaddr_in& listenAddr);
        ~Acceptor();

        /**
         * @brief 设置新连接回调函数
         * 当有新连接建立时，会调用此回调函数
         */
        void setNewConnectionCallback(const NewConnectionCallback& cb) { newConnectionCallback_ = cb; }

        /**
         * @brief 开始监听
         */
        void listen();

    private:
        EventLoop* loop_;                               // 所属的事件循环对象
        int listenFd_;                                  // 监听 socket 文件描述符
        std::unique_ptr<Channel> acceptChannel_;        // 监听 socket 对应的 Channel
        NewConnectionCallback newConnectionCallback_;   // 新连接回调函数
        bool listening_;                                // 是否正在监听

    private:
        /**
         * @brief 处理新连接
         * 当监听 socket 有可读事件时调用（表示有新连接）
         */
        void handleRead();
};