#pragma once

#include <vector>
#include <memory>
#include <atomic>
#include <thread>
#include <mutex>
#include <functional>

class Channel;
class Poller;

// 事件循环类，主要包含两大模块：Channel 和 Poller（暂时使用epoll，后序可选择epoll、select、poll）
// 单线程版本
class EventLoop
{
    using Functor = std::function<void()>;
    using ChannelList = std::vector<Channel*>;
public:
    explicit EventLoop();
    ~EventLoop();

    // 开启事件循环
    void loop();
    // 退出事件循环
    void quit();

    // 更新channel
    void updateChannel(Channel* channel);
    // 删除channel
    void removeChannel(Channel* channel);
    // 检查channel是否存在
    bool hasChannel(Channel* channel);

    // 判断是否在事件循环线程中（单线程版本简化实现）
    bool isInLoopThread() const { return threadId_ == gettid(); }
    // 在当前loop中执行任务
    void runInLoop(Functor cb);
    // 将任务添加到队列中，让loop线程执行
    void queueInLoop(Functor cb);
    // 唤醒loop线程
    void wakeup();

private:
   
    std::atomic<bool>       looping_;                   // 是否正在循环
    std::atomic<bool>       quit_;                      // 是否退出
    std::atomic<bool>       callingPendingFunctors_;    // 是否正在执行等待执行的任务
    const std::thread::id   threadId_;                  // 当前loop的线程id
    std::unique_ptr<Poller> poller_;                    // poller对象
    ChannelList             activeChannels_;            // 当前有事件发生的channel列表
    int                     wakeupFd_;                  // 唤醒事件的文件描述符
    std::unique_ptr<Channel> wakeupChannel_;            // 唤醒事件的channel
    std::vector<Functor>    pendingFunctors_;           // 等待执行的任务队列
    std::mutex              mutex_;                     // 互斥锁，用于保护 pendingFunctors_ 的线程安全

private:
    // 获取当前线程ID（使用 std::thread::id）
    static std::thread::id gettid() { return std::this_thread::get_id(); }

    /**
    * @brief 执行所有等待中的任务（Functors）。
    * * 这些任务是由其他线程（通过 queueInLoop）或当前线程追加的。
    * * @note 内部实现使用了 vector::swap 技巧，将任务队列交换到局部变量执行。
    * 这做到了：
    * 1. 极大减小锁的持有时间（仅在 swap 时持有），提高并发性能。
    * 2. 避免在回调中再次调用 queueInLoop 时发生死锁。
    */
    void doPendingFunctors();
    
    /**
     * @brief 处理 wakeupFd_ 的读事件
     * 当其他线程写入 wakeupFd_ 时，会触发此回调，读取数据以清空事件
     */
    void handleRead();
};