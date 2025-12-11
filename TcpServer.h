#pragma once

#include <memory>
#include <string>
#include <functional>
#include <unordered_map>
#include <netinet/in.h>
#include <cstdint>

#include "Acceptor.h"
#include "TcpConnection.h"
#include "EventLoop.h"
#include "EventLoopThreadPool.h"

class TcpServer{
    using TcpConnectionPtr = std::shared_ptr<TcpConnection>;
    using ConnectionMap = std::unordered_map<int, TcpConnectionPtr>;
    // MessageCallback 必须与 TcpConnection::MessageCallback 匹配
    using MessageCallback = std::function<void(TcpConnectionPtr, const std::string&)>;
    using ConnectionCallback = std::function<void(const TcpConnectionPtr&)>;
    using ThreadInitCallback = std::function<void(EventLoop*)>;
public:
    TcpServer(EventLoop* loop, const std::string& ip, uint16_t port, const std::string& name = "TcpServer");
    /**
     * @brief 启动服务器
     */
     ~TcpServer();
    
    void setNumThreads(int numThreads) { threadPool_->setNumThreads(numThreads); }
    void setMessageCallback(const MessageCallback& cb) { messageCallback_ = cb; }
    void setThreadInitCallback(const ThreadInitCallback& cb) { threadInitCallback_ = cb; }
    void setConnectionCallback(const ConnectionCallback& cb) { connectionCallback_ = cb; }
    void start();

private:
    struct sockaddr_in listenAddr_;

    EventLoop*                              loop_;          // 主循环
    std::string                             name_;          // 服务器名称
    std::unique_ptr<Acceptor>               acceptor_;      // 接收器
    int                                     connIndex_;     // 连接索引
    std::atomic<bool>                       started_;       // 是否启动
    ConnectionMap                           connections_;   // 连接映射
    std::shared_ptr<EventLoopThreadPool>    threadPool_;    // 线程池


    MessageCallback     messageCallback_;     
    ThreadInitCallback  threadInitCallback_; 
    ConnectionCallback  connectionCallback_;  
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

    void removeConnection(const TcpConnectionPtr& conn);
    void removeConnectionInLoop(const TcpConnectionPtr& conn);
};