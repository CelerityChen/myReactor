#pragma once

#include <mutex>
#include <condition_variable>
#include <functional>
#include <string>

#include "Thread.h"

class EventLoop;

class EventLoopThread
{
    using ThreadInitCallback = std::function<void(EventLoop*)>;
public:
    // ThreadInitCallback() 表示调用其默认构造函数，产生一个空的回调（即可调用对象为空）
    EventLoopThread(const ThreadInitCallback& cb = ThreadInitCallback(),
                    const std::string& name = std::string());
    ~EventLoopThread();

    /**
     * @brief 启动线程
     * @return 返回子线程中的 EventLoop 对象指针
     */
    EventLoop* startLoop();

private:
    EventLoop*                  loop_;      // 指向子线程中的事件循环
    Thread                      thread_;    // 子线程
    std::mutex                  mutex_;     // 互斥锁
    std::condition_variable     cond_;      // 条件变量
    ThreadInitCallback          callback_;  // 线程初始化回调

private:
    /**
     * @brief 子线程运行的函数
     * @details 创建一个 EventLoop 对象，并执行回调函数
     */
    void threadFunc();
};