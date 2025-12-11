#include "EventLoopThread.h"
#include "EventLoopThreadPool.h"

EventLoopThreadPool::EventLoopThreadPool(EventLoop* baseLoop, const std::string& name)
    : baseLoop_(baseLoop)
    , name_(name)
    , started_(false)
    , numThreads_(0)
    , next_(0)
    , loops_()
    , threads_()
{
}

EventLoopThreadPool::~EventLoopThreadPool()
{
}

void EventLoopThreadPool::start(const ThreadInitCallback& cb)
{
    started_ = true;
    for(int i = 0; i < numThreads_; ++i)
    {
        std::string threadName = name_ + "_Thread_" + std::to_string(i);
        threads_.push_back(
            std::make_unique<EventLoopThread>(cb, threadName)
        );
        loops_.push_back(threads_[i]->startLoop());
    }

    if(numThreads_ == 0 && cb)
    {
        cb(baseLoop_);
    }
}

EventLoop* EventLoopThreadPool::getNextLoop()
{
    EventLoop* loop = baseLoop_;

    if(!loops_.empty())
    {
        // 非空，说明 numThreads_ > 0， 需要轮询获取下一个事件循环
        // round robin
        loop = loops_[next_];
        next_ = (next_ + 1) % loops_.size();
    }
    return loop;
}

std::vector<EventLoop*> EventLoopThreadPool::getAllLoops()
{
    if(loops_.empty())
    {
        return {baseLoop_};
    }
    return loops_;
}