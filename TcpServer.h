#pragma once

#include <memory>
#include <string>
#include <functional>
#include <unordered_map>
#include <netinet/in.h>
#include <cstdint>

// 需要包含 Acceptor.h，因为使用了 std::unique_ptr<Acceptor>
// std::unique_ptr 的析构函数需要完整类型
#include "Acceptor.h"

// 需要包含 TcpConnection.h，因为用户回调函数中需要使用 TcpConnection 的方法
// MessageCallback 的参数类型是 TcpConnectionPtr，用户需要调用其方法
#include "TcpConnection.h"

// 需要包含 EventLoop.h，因为用户代码中通常需要创建 EventLoop 对象
#include "EventLoop.h"

class TcpServer{
    using TcpConnectionPtr = std::shared_ptr<TcpConnection>;
    using ConnectionMap = std::unordered_map<int, TcpConnectionPtr>;
    // MessageCallback 必须与 TcpConnection::MessageCallback 匹配
    using MessageCallback = std::function<void(TcpConnectionPtr, const std::string&)>;
public:
    TcpServer(EventLoop* loop, const std::string& ip, uint16_t port);
    /**
     * @brief 启动服务器
     */
    
    void setMessageCallback(const MessageCallback& cb) { messageCallback_ = cb; }
    void start();

private:
    struct sockaddr_in listenAddr_;

    EventLoop* loop_;
    std::unique_ptr<Acceptor> acceptor_;
    ConnectionMap connections_;
    MessageCallback messageCallback_;

private:
    /**
     * @brief 处理新连接
     * @param sockfd 新连接的 socket 文件描述符
     * @param clientAddr 客户端地址
     */
    void newConnection(int sockfd, const struct sockaddr_in& clientAddr);

    /**
     * @brief 处理连接关闭
     * @param conn 连接指针
     */
    void onConnectionClose(TcpConnectionPtr conn);
};