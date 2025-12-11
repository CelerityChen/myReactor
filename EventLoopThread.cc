#include "EventLoopThread.h"
#include "EventLoop.h"
#include "Thread.h"

EventLoopThread::EventLoopThread(const ThreadInitCallback& cb, const std::string& name)
    : loop_(nullptr)
    , thread_(std::bind(&EventLoopThread::threadFunc, this), name)
    , mutex_()
    , cond_()
    , callback_(cb)
{}

EventLoopThread::~EventLoopThread()
{
    if(loop_ != nullptr)
    {
        loop_->quit();
        thread_.join();
    }
}

EventLoop* EventLoopThread::startLoop()
{
    thread_.start();
    EventLoop* loop = nullptr;
    // 等待线程启动完成，设置 EventLoop 指针
    {
        std::unique_lock<std::mutex> lock(mutex_);
        while(loop_ == nullptr)
        {
            cond_.wait(lock);
        }
        loop = loop_;
    }
    return loop;
}

void EventLoopThread::threadFunc()
{
    EventLoop loop;

    // optional
    if(callback_)
    {
        callback_(&loop);
    }

    {
        std::unique_lock<std::mutex> lock(mutex_);
        loop_ = &loop;

        cond_.notify_one();
    }

    // 运行事件循环, 阻塞在poller的poll函数中
    loop.loop();

    // 当 loop.loop() 返回时，说明 EventLoop已经退出
    // 接下来 threadFunc 函数即将结束哦
    // 局部变量 loop 即将被销毁
    std::unique_lock<std::mutex> lock(mutex_);
    loop_ = nullptr;
}