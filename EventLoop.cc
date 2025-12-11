#include "EventLoop.h"
#include "Channel.h"
#include "Poller.h"
#include <iostream>
#include <cassert>
#include <sys/eventfd.h>
#include <unistd.h>
#include <cstring>
#include <cerrno>

thread_local EventLoop* t_loopInThisThread = nullptr;

// 定义默认的 Poller IO复用接口的超时时间（10秒）
const int kPollTimeMs = 10000;

// 创建 wakeupfd，用来唤醒事件循环
int createWakeupFd()
{
    int evtfd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if(evtfd < 0)
    {
        std::cerr << "EventLoop::createWakeupFd error: " << strerror(errno) << std::endl;
    }

    return evtfd;
}

EventLoop::EventLoop()
    : looping_(false)
    , quit_(false)
    , threadId_(std::this_thread::get_id())
    , poller_(std::make_unique<Poller>(this))
    , activeChannels_()
    , wakeupFd_(createWakeupFd())
    , wakeupChannel_(std::make_unique<Channel>(this, wakeupFd_))
{
    if(t_loopInThisThread != nullptr)
    {
        std::cerr << "Another EventLoop " <<
        t_loopInThisThread->threadId_ << " exists in this thread." << std::endl;
        assert(false);
    }else
    {
        t_loopInThisThread = this;
    }

    wakeupChannel_->setReadCallback(std::bind(&EventLoop::handleRead, this));
    wakeupChannel_->enableReading();
}

EventLoop::~EventLoop()
{
    wakeupChannel_->disableAll();
    wakeupChannel_->remove();
    ::close(wakeupFd_);
    looping_ = false;
    t_loopInThisThread = nullptr;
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
        
        // 1. 处理自己注册的感兴趣事件（IO事件）
        // 遍历activeChannels_，处理发生的事件
        for(Channel* channel : activeChannels_)
        {
            // Poller监听哪些channel发生事件了，然后上报给EventLoop，通知channel处理相应的事件
            channel->handleEvent();
        }
        // 2. 执行非 IO 事件的回调函数 (Computation / Control Tasks)
        // 之前的 poll 返回可能是因为 wakeupFd 被写入（其他线程唤醒了本线程），
        // 或者是 IO 事件处理完毕自然走到这里。
        // 此时需要把 pendingFunctors_ 队列中积累的任务（如 runInLoop 跨线程任务）
        // 全部 swap 出来并在当前线程安全执行。
        doPendingFunctors();
    }
    
    looping_ = false;
}

void EventLoop::quit()
{
    quit_ = true;
    // 如果当前不在事件循环中，需要等待loop()退出
    // 单线程版本中，如果不在loop线程，说明loop还没开始或已经结束
    if(!isInLoopThread())
    {
        wakeup();
    }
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

void EventLoop::runInLoop(Functor cb)
{
    if(isInLoopThread())
    {
        cb();
    }else
    {
        // 避免拷贝；所有权转移
        queueInLoop(std::move(cb));
    }
}

void EventLoop::queueInLoop(Functor cb)
{
    {
        std::unique_lock<std::mutex> lock(mutex_);
        pendingFunctors_.emplace_back(std::move(cb));
    }

    // 唤醒loop线程
    // 1. 不在当前 loop 线程
    // 2. 正在执行等待执行的任务
    if(!isInLoopThread() || callingPendingFunctors_)
    {
        wakeup();
    }
}

void EventLoop::wakeup()
{
    uint64_t one = 1;
    ssize_t n = ::write(wakeupFd_, &one, sizeof(one));
    if(n != sizeof(one))
    {
        std::cerr << "EventLoop::wakeup error: " << strerror(errno) << std::endl;
    }
}

void EventLoop::handleRead()
{
    uint64_t one = 1;
    ssize_t n = ::read(wakeupFd_, &one, sizeof(one));
    if(n != sizeof(one))
    {
        std::cerr << "EventLoop::handleRead error: " << strerror(errno) << std::endl;
    }
}

void EventLoop::doPendingFunctors()
{
    std::vector<Functor> functors;
    callingPendingFunctors_ = true;

    {
        std::unique_lock<std::mutex> lock(mutex_);
        functors.swap(pendingFunctors_);
    }

    for(const Functor& functor : functors)
    {
        try{
            // 执行任务
            functor();
        }catch(const std::exception& e){
            std::cerr << "EventLoop::doPendingFunctors error: " << e.what() << std::endl;
        }catch(...){
            std::cerr << "EventLoop::doPendingFunctors unknown error" << std::endl;
        }
    }

    callingPendingFunctors_ = false;
}