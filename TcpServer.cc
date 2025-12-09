#include "TcpServer.h"
#include "Acceptor.h"
#include "TcpConnection.h"
#include "EventLoop.h"

// 以下头文件是 .cc 实现文件特有的，不在 .h 中
#include <arpa/inet.h>  // 用于 inet_addr()
#include <iostream>     // 用于 std::cout
#include <cstring>      // 用于 memset()

/**
 * @file TcpServer.cc
 * @brief TcpServer 实现文件
 *  */
TcpServer::TcpServer(EventLoop* loop, const std::string& ip, uint16_t port)
    : loop_(loop)
    , messageCallback_()
{
    memset(&listenAddr_, 0, sizeof(listenAddr_));
    listenAddr_.sin_family = AF_INET;
    listenAddr_.sin_port = htons(port);
    listenAddr_.sin_addr.s_addr = inet_addr(ip.c_str());

    acceptor_ = std::make_unique<Acceptor>(loop_, listenAddr_);

    // 设置新连接回调
    acceptor_->setNewConnectionCallback(
        std::bind(&TcpServer::newConnection, this,
        std::placeholders::_1, std::placeholders::_2)
    );
}

void TcpServer::start(){
    acceptor_->listen();
}

void TcpServer::newConnection(int sockfd, const struct sockaddr_in& clientAddr){
    // 创建 TcpConnection 对象（使用 shared_ptr 管理）
    auto conn = std::make_shared<TcpConnection>(loop_, sockfd, clientAddr);

    // 设置消息到达回调（回显功能）
    conn->setMessageCallback(
        messageCallback_
    );

    // 设置连接关闭回调
    conn->setCloseCallback(
        std::bind(&TcpServer::onConnectionClose, this,
        std::placeholders::_1)
    );

    // 保存连接（防止被提前释放）
    connections_[sockfd] = conn;

    // 连接建立
    conn->connectEstablished();
}

void TcpServer::onConnectionClose(TcpConnectionPtr conn){
    std::cout << "Connection closed, fd = " << conn->fd() << std::endl;

    // 从连接表中移除
    connections_.erase(conn->fd());
}

