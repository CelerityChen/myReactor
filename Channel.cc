#include "Channel.h"
#include "EventLoop.h"

#include <sys/epoll.h>

const int Channel::kNoneEvent = 0;
const int Channel::kReadEvent = EPOLLIN | EPOLLRDHUP;   // 关注可读 + 对端关闭
const int Channel::kWriteEvent = EPOLLOUT;

Channel::Channel(EventLoop* loop, int fd)
    : loop_(loop)
    , fd_(fd)
    , events_(0)
    , revents_(0)
    , index_(-1)
    , tied_(false)
{

}

Channel::~Channel()
{}

void Channel::handleEvent()
{
    std::shared_ptr<void> guard;
    if(tied_)
    {
        // 目标：TcpConnection
        guard = tie_.lock();
        if(guard)
        {
            handleEventWithGuard();
        }
    }else{
        // 目标：Acceptor、EventLoop等
        handleEventWithGuard();
    }
}

void Channel::remove()
{
    loop_->removeChannel(this);
}
void Channel::update()
{
    loop_->updateChannel(this);
}

void Channel::tie(const std::shared_ptr<void>& obj)
{
    tie_ = obj;
    tied_ = true;
}

void Channel::handleEventWithGuard()
{
    // 单线程情况下的处理
    if((revents_ & EPOLLHUP) && !(revents_ & EPOLLIN))
    {
        if(closeCallback_) closeCallback_();
    }
    if(revents_ & EPOLLERR)
    {
        if(errorCallback_) errorCallback_();
    }
    if(revents_ & (EPOLLIN | EPOLLPRI | EPOLLRDHUP))
    {
        if(readCallback_) readCallback_();
    }
    if(revents_ & EPOLLOUT)
    {
        if(writeCallback_) writeCallback_();
    }
}