#include "EventLoop.h"
#include "Channel.h"
#include "Poller.h"
#include <iostream>

// 定义默认的 Poller IO复用接口的超时时间（10秒）
const int kPollTimeMs = 10000;

EventLoop::EventLoop()
    : looping_(false)
    , quit_(false)
    , threadId_(std::this_thread::get_id())
    , poller_(std::make_unique<Poller>(this))
    , activeChannels_()
{
}

EventLoop::~EventLoop()
{
    looping_ = false;
}

void EventLoop::loop()
{
    looping_ = true;
    quit_ = false;

    while(!quit_)
    {
        activeChannels_.clear();
        
        // 调用poller的poll方法，获取发生事件的channel列表
        poller_->poll(kPollTimeMs, &activeChannels_);
        
        // 遍历activeChannels_，处理发生的事件
        for(Channel* channel : activeChannels_)
        {
            // Poller监听哪些channel发生事件了，然后上报给EventLoop，通知channel处理相应的事件
            channel->handleEvent();
        }
    }
    
    looping_ = false;
}

void EventLoop::quit()
{
    quit_ = true;
    // 如果当前不在事件循环中，需要等待loop()退出
    // 单线程版本中，如果不在loop线程，说明loop还没开始或已经结束
}

void EventLoop::updateChannel(Channel* channel)
{
    // 确保在EventLoop线程中调用
    // 单线程版本可以简化，但保留检查以便后续扩展
    poller_->updateChannel(channel);
}

void EventLoop::removeChannel(Channel* channel)
{
    // 确保在EventLoop线程中调用
    poller_->removeChannel(channel);
}

bool EventLoop::hasChannel(Channel* channel)
{
    return poller_->hasChannel(channel);
}

