#include "Poller.h"
#include "Channel.h"
#include <errno.h>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <cstring>

const int kNew = -1;    // 表示 Channel 未添加到 poller 中， Channel 的成员 index_ = -1
const int kAdded = 1;   // 表示 Channel 已经添加到 poller 中， Channel 的成员 index_ = 1
const int kDeleted = 2; // 表示 Channel 已经从 poller 中删除， Channel 的成员 index_ = 2

Poller::Poller(EventLoop* loop)
    : epollfd_(epoll_create1(EPOLL_CLOEXEC))
    , events_(kInitEventListSize)
    , channels_()
    , ownerLoop_(loop)
{
    if(epollfd_ < 0){
        printf("epoll_create error:%d \n", errno);
        abort();
    }
}

Poller::~Poller()
{
    ::close(epollfd_);
}

void Poller::poll(int timeoutMs, ChannelList* activeChannels)
{
    int numEvents = ::epoll_wait(epollfd_, events_.data(), static_cast<int>(events_.size()), timeoutMs);

    if(numEvents > 0)
    {
        fillActiveChannels(numEvents, activeChannels);
        if(static_cast<size_t>(numEvents) == events_.size())
        {
            events_.resize(events_.size() * 2);
        }
    }
    else if(numEvents < 0)
    {
        int savedErrno = errno;
        // EINTR 表示被信号中断，这是正常的，可以忽略
        if(savedErrno != EINTR)
        {
            printf("epoll_wait error:%d\n", savedErrno);
        }
    }
    // numEvents == 0 表示超时，这是正常情况，不需要处理
}

bool Poller::hasChannel(Channel* channel) const
{
    return channels_.find(channel->fd()) != channels_.end();
}

void Poller::updateChannel(Channel* channel)
{
    const int index = channel->index();
    if(index == kNew || index == kDeleted)
    {
        if(index == kNew)
        {
            int fd = channel->fd();
            channels_[fd] = channel;
        }
        channel->setIndex(kAdded);
        update(EPOLL_CTL_ADD, channel);
    }else{
        // channel 已经在 poller 上注册了
        if(channel->isNoneEvent())
        {
            update(EPOLL_CTL_DEL, channel);
            channel->setIndex(kDeleted);
        }else{
            update(EPOLL_CTL_MOD, channel);
        }
    }
}

void Poller::removeChannel(Channel* channel)
{
    int fd = channel->fd();
    channels_.erase(fd);

    int index = channel->index();
    if(index == kAdded)
    {
        update(EPOLL_CTL_DEL, channel);
    }
    channel->setIndex(kNew);
}

void Poller::fillActiveChannels(int numEvents, ChannelList* activeChannels) const
{
    for(int i = 0; i < numEvents; ++i)
    {
        Channel* channel = static_cast<Channel*>(events_[i].data.ptr);
        channel->setRevents(events_[i].events);
        activeChannels->push_back(channel);
    }
}

void Poller::update(int operation, Channel* channel)
{
    epoll_event event;
    memset(&event, 0, sizeof(event));
    int fd = channel->fd();

    event.events = channel->events();
    event.data.ptr = channel;
    if(::epoll_ctl(epollfd_, operation, fd, &event) < 0)
    {
        int savedErrno = errno;
        if(operation == EPOLL_CTL_DEL)
        {
            // ENOENT 表示文件描述符不存在，这在删除时可能是正常的
            if(savedErrno != ENOENT)
            {
                printf("epoll_ctl DEL error:%d\n", savedErrno);
            }
        }
        else
        {
            printf("epoll_ctl error:%d, operation:%d, fd:%d\n", savedErrno, operation, fd);
        }
    }
}