#include "TcpConnection.h"
#include "EventLoop.h"
#include "Channel.h"
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <iostream>
#include <cstring>
#include <cerrno>
#include <cassert>

TcpConnection::TcpConnection(EventLoop* loop, int sockfd, const struct sockaddr_in& clientAddr)
    : loop_(loop)
    , sockfd_(sockfd)
    , clientAddr_(clientAddr)
    , disconnected_(false)
{
    assert(loop_ != nullptr);

    // 创建 Channel 用于监听该连接上的事件
    channel_ = std::make_unique<Channel>(loop_, sockfd_);

    // 设置各种事件回调
    channel_->setReadCallback(std::bind(&TcpConnection::handleRead, this));
    channel_->setWriteCallback(std::bind(&TcpConnection::handleWrite, this));
    channel_->setErrorCallback(std::bind(&TcpConnection::handleError, this));
    channel_->setCloseCallback(std::bind(&TcpConnection::handleClose, this));
}

TcpConnection::~TcpConnection()
{
    assert(disconnected_);
    if(sockfd_ >= 0)
    {
        ::close(sockfd_); // 使用 ::close 调用系统函数，避免与成员函数 close() 冲突
    }
}

void TcpConnection::connectEstablished()
{
    // 设置 tie，确保在回调执行时 TcpConnection 对象不会被销毁
    channel_->tie(shared_from_this());
    
    // 启用读事件监听
    channel_->enableReading();

    // 调用连接建立回调
    if(connectionCallback_)
    {
        connectionCallback_(shared_from_this());
    }

    std::cout << "Connection established, fd = " << sockfd_
              << ", from " << inet_ntoa(clientAddr_.sin_addr) 
              << ":" << ntohs(clientAddr_.sin_port) << std::endl;
}

void TcpConnection::send(const std::string& message)
{
    if(disconnected_)
    {
        std::cerr << "Connection already disconnected" << std::endl;
        return;
    }

    // 如果输出缓冲区为空且能直接发送，则直接发送
    if(outputBuffer_.empty())
    {
        ssize_t n = write(sockfd_, message.data(), message.size());

        if(n >= 0)
        {
            if(static_cast<size_t>(n) < message.size())
            {
                // 只发送了部分数据，剩余数据放入输出缓冲区
                outputBuffer_.append(message.data() + n, message.size() - n);
                // 启用写事件监听，等待可写时继续发送
                channel_->enableWriting();
            }
        }else
        {
            if(errno == EAGAIN || errno == EWOULDBLOCK)
            {
                // 写缓冲区满，数据放入输出缓冲区，等待可写事件
                outputBuffer_.append(message);
                channel_->enableWriting();
            }else
            {
                std::cerr << "write error: " << strerror(errno) << std::endl;
                handleError();
            }
        }
    }else
    {
        // 输出缓冲区不为空，数据放入输出缓冲区
        outputBuffer_.append(message);
        // 启用写事件监听，等待可写时继续发送
        channel_->enableWriting();
    }
}

void TcpConnection::close()
{
    // 确保在正确的线程中执行
    if(loop_->isInLoopThread())
    {
        if(!disconnected_)
        {
            handleClose();
        }
    }
    else
    {
        loop_->runInLoop(std::bind(&TcpConnection::close, shared_from_this()));
    }
}

void TcpConnection::handleRead()
{
    char buffer[65536];  // 64KB 缓冲区
    
    // ET 模式需要循环读取，直到没有数据可读
    while (true)
    {
        ssize_t n = read(sockfd_, buffer, sizeof(buffer));
 
        if(n > 0)
        {
            // 成功读取数据，添加到输入缓冲区
            inputBuffer_.append(buffer, n);
        }else if(n == 0)
        {
            // 对端关闭连接
            handleClose();
            return;
        }else
        {
            if(errno == EAGAIN || errno == EWOULDBLOCK)
            {
                // ET 模式下，EAGAIN 表示数据已读完
                break;
            }else
            {
                std::cerr << "read error: " << strerror(errno) << std::endl;
                handleError();
                return;
            }
        }
    }

    // 调用消息到达回调（在循环读取完成后）
    if(!inputBuffer_.empty() && messageCallback_)
    {
        std::string msg = inputBuffer_;
        inputBuffer_.clear();  // 清空缓冲区
        messageCallback_(shared_from_this(), msg);
    }
}

void TcpConnection::handleWrite()
{
    if(outputBuffer_.empty())
    {
        // 没有数据要发送，禁用写事件监听
        channel_->disableWriting();
        return;
    }

    // 发送输出缓冲区中的数据
    ssize_t n = write(sockfd_, outputBuffer_.data(), outputBuffer_.size());

    if(n > 0)
    {
        // 成功发送，移除已发送的数据
        outputBuffer_.erase(0, n);

        if(outputBuffer_.empty())
        {
            // 数据发送完毕，禁用写事件监听
            channel_->disableWriting();
        }
    }else
    {
        // 发送出错
        if(errno != EAGAIN && errno != EWOULDBLOCK)
        {
            std::cerr << "write error: " << strerror(errno) << std::endl;
            handleError();
        }
        // EAGAIN 表示写缓冲区满，等待下次可写事件
    }
}

void TcpConnection::handleError()
{
    std::cerr << "TcpConnection error, fd = " << sockfd_ << std::endl;
    handleClose();
}

void TcpConnection::handleClose()
{
    if(disconnected_)
    {
        return;
    }

    disconnected_ = true;

    // 禁用所有事件监听
    channel_->disableAll();

    // 从 Reactor 中移除
    loop_->removeChannel(channel_.get());

    // 调用关闭回调
    if(closeCallback_)
    {
        closeCallback_(shared_from_this());
    }
}