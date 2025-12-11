#include "TcpServer.h"

// 以下头文件是 .cc 实现文件特有的，不在 .h 中
#include <arpa/inet.h>  // 用于 inet_addr()
#include <iostream>     // 用于 std::cout
#include <cstring>      // 用于 memset()

/**
 * @file TcpServer.cc
 * @brief TcpServer 实现文件
 *  */
TcpServer::TcpServer(EventLoop* loop, const std::string& ip, uint16_t port, const std::string& name)
    : loop_(loop)
    , name_(name)
    , connIndex_(1)
    , started_(false)
    , threadPool_(std::make_shared<EventLoopThreadPool>(loop_, name_))
    , messageCallback_()
    , connectionCallback_()
{
    memset(&listenAddr_, 0, sizeof(listenAddr_));
    listenAddr_.sin_family = AF_INET;
    listenAddr_.sin_port = htons(port);
    listenAddr_.sin_addr.s_addr = inet_addr(ip.c_str());

    // 创建接收器
    acceptor_ = std::make_unique<Acceptor>(loop_, listenAddr_);
    // 设置新连接回调
    acceptor_->setNewConnectionCallback(
        std::bind(&TcpServer::newConnection, this,
        std::placeholders::_1, std::placeholders::_2)
    );

    threadInitCallback_ = [this](EventLoop* loop)
    {
        std::cout << "TcpServer::threadInitCallback_ [" << name_ << "] - loop " << loop << " is running" << std::endl;
    };

}

TcpServer::~TcpServer()
{
    for(auto& it : connections_)
    {
        TcpConnectionPtr conn(it.second);
        it.second.reset();
        conn->getLoop()->runInLoop(
            std::bind(&TcpConnection::close, conn));
    }
}

void TcpServer::start(){
    if(started_.exchange(true))
    {
        return;
    }

    threadPool_->start(threadInitCallback_);
    loop_->runInLoop(
        std::bind(&Acceptor::listen, acceptor_.get())
    );
}

void TcpServer::newConnection(int sockfd, const struct sockaddr_in& clientAddr)
{
    // 轮询算法，选择一个 subLoop，来管理 Channel
    EventLoop* ioLoop = threadPool_->getNextLoop();

    // 创建 TcpConnection 对象（使用 shared_ptr 管理）
    auto conn = std::make_shared<TcpConnection>(ioLoop, sockfd, clientAddr);

    // 设置消息到达回调（回显功能）
    conn->setMessageCallback(
        messageCallback_
    );

    // 设置连接建立回调
    conn->setConnectionCallback(
        connectionCallback_
    );

    // 设置连接关闭回调
    conn->setCloseCallback(
        std::bind(&TcpServer::removeConnection, this,
        std::placeholders::_1)
    );

    // 保存连接（防止被提前释放）
    connections_[sockfd] = conn;

    // 连接建立
    ioLoop->runInLoop(
        std::bind(&TcpConnection::connectEstablished, conn)
    );
}

void TcpServer::removeConnection(const TcpConnectionPtr& conn)
{
    loop_->runInLoop(std::bind(&TcpServer::removeConnectionInLoop, this, conn));
}

void TcpServer::removeConnectionInLoop(const TcpConnectionPtr& conn)
{
    connections_.erase(conn->getFd());
    auto* ioLoop = conn->getLoop();
    // removeConnectionInLoop 已经在正确的 loop 线程中（通过 runInLoop 调用）
    // 但 close() 方法内部会再次检查线程，所以直接调用是安全的
    ioLoop->runInLoop(std::bind(&TcpConnection::close, conn));
}
