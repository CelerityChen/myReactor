#include "Thread.h"

#include <future>

// 静态成员变量初始化
std::atomic<int> Thread::numCreated_{0};

Thread::Thread(ThreadFunc func, const std::string& name)
    : started_(false)
    , joined_(false)
    , tid_(0)
    , func_(func)
    , name_(name)
{
    setDefaultName();
}

Thread::~Thread()
{
    if(started_ && !joined_)
    {
        // 如果线程启动了但没有被join，则detach线程
        thread_->detach();
    }
}

void Thread::start()
{
    if(started_)
    {
        return; // 防止重复启动
    }

    started_ = true;

    std::promise<void> promise;
    std::future<void> future = promise.get_future();

    thread_ = std::make_shared<std::thread>([this, promise = std::move(promise)]() mutable {
        tid_ = std::this_thread::get_id();  // 获取线程子线程ID
        promise.set_value();                // 通知主线程线程已启动
        func_();                            // 执行线程函数
    });

    // 等待线程启动完成
    future.wait();
}

void Thread::join()
{
    if(!started_ || joined_)
    {
        // 线程未启动或已join，直接返回
        return;
    }

    joined_ = true;
    if(thread_ && thread_->joinable())
    {
        thread_->join();
    }
}

void Thread::setDefaultName()
{
    int num = numCreated_.fetch_add(1);
    if(name_.empty())
    {
        name_ = "Thread: " + std::to_string(num);
    }
}