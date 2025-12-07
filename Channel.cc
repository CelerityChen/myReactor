#include "Channel.h"
#include "EventLoop.h"

#include <sys/epoll.h>

const int Channel::kNoneEvent = 0;
const int Channel::kReadEvent = EPOLLIN | EPOLLRDHUP;   // 关注可读 + 对端关闭
const int Channel::kWriteEvent = EPOLLOUT;

Channel::Channel(EventLoop* loop, int fd)
    : m_loop_(loop)
    , m_fd_(fd)
    , m_events_(0)
    , m_revents_(0)
    , m_index_(-1)
{

}

Channel::~Channel()
{}

void Channel::handleEvent()
{
    // 单线程情况下的处理
    if((m_revents_ & EPOLLHUP) && !(m_revents_ & EPOLLIN))
    {
        if(m_closeCallback_) m_closeCallback_();
    }
    if(m_revents_ & EPOLLERR)
    {
        if(m_errorCallback_) m_errorCallback_();
    }
    if(m_revents_ & (EPOLLIN | EPOLLPRI | EPOLLRDHUP))
    {
        if(m_readCallback_) m_readCallback_();
    }
    if(m_revents_ & EPOLLOUT)
    {
        if(m_writeCallback_) m_writeCallback_();
    }
}

void Channel::remove()
{
    m_loop_->removeChannel(this);
}
void Channel::update()
{
    m_loop_->updateChannel(this);
}