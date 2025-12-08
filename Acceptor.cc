#include "Acceptor.h"
#include "EventLoop.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <iostream>
#include <cstring>
#include <cerrno>
#include <cassert>
#include <cstdlib>

Acceptor::Acceptor(EventLoop* loop, const struct sockaddr_in& listenAddr)
    : loop_(loop)
    , listenFd_(socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0))
    , listening_(false)
    {
        assert(loop_ != nullptr);

        if(listenFd_ < 0)
        {
            std::cerr << "socket failed" << std::endl;
            exit(1);
        }

        // 设置 SO_REUSEADDR 选项，允许地址复用
        int opt = 1;
        setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        // 绑定地址
        if(bind(listenFd_, (struct sockaddr*)&listenAddr, sizeof(listenAddr)) < 0)
        {
            std::cerr << "bind failed: " << strerror(errno) << std::endl;
            close(listenFd_);
            exit(1);
        }

        // 创建 Channel 用于监听新连接事件
        acceptChannel_ = std::make_unique<Channel>(loop_, listenFd_);

        // 设置读事件回调（有新连接时会触发）
        acceptChannel_->setReadCallback(std::bind(&Acceptor::handleRead, this));
    }

Acceptor::~Acceptor()
{
    // 禁用所有事件
    acceptChannel_->disableAll();
    acceptChannel_->setReadCallback(nullptr);

    // 关闭文件描述符
    if(listenFd_ >= 0)
    {
        close(listenFd_);
    }
}

void Acceptor::listen()
{
    listening_ = true;
    if(::listen(listenFd_, SOMAXCONN) < 0)
    {
        std::cerr << "listen failed: " << strerror(errno) << std::endl;
        exit(1);
    }

    // 启用读事件监听（监听新连接）
    acceptChannel_->enableReading();

    // 获取端口号
    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);
    if(getsockname(listenFd_, (struct sockaddr*)&addr, &len) == 0)
    {
        std::cout << "Acceptor listening on port " << ntohs(addr.sin_port) << std::endl;
    }
}

void Acceptor::handleRead()
{
    struct sockaddr_in clientAddr;
    socklen_t clientLen = sizeof(clientAddr);

    // 循环接受所有新连接（ET 模式下需要这样做）
    while(true)
    {
        // 使用 accept4 直接创建非阻塞和 close-on-exec 的 socket
        int connFd = accept4(listenFd_, (struct sockaddr*)&clientAddr, &clientLen, SOCK_NONBLOCK | SOCK_CLOEXEC);
        if(connFd < 0)
        {
            if(errno == EAGAIN || errno == EWOULDBLOCK)
            {
                // 没有更多连接了（ET 模式正常现象）
                break;
            }
            else
            {
                std::cerr << "accept4 failed: " << strerror(errno) << std::endl;
                break;
            }
        }
        if(newConnectionCallback_)
        {
            newConnectionCallback_(connFd, clientAddr);
        }
        else
        {
            // 没有设置回调，直接关闭连接
            close(connFd);
        }
    }
}