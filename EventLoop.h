#pragma once

#include <vector>
#include <memory>
#include <atomic>
#include <unistd.h>
#include <sys/syscall.h>

class Channel;
class Poller;

// 事件循环类，主要包含两大模块：Channel 和 Poller（暂时使用epoll，后序可选择epoll、select、poll）
// 单线程版本
class EventLoop
{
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

private:
    // 获取当前线程ID（Linux系统调用）
    static pid_t gettid() { return static_cast<pid_t>(::syscall(SYS_gettid)); }

    std::atomic_bool looping_;      // 是否正在循环
    std::atomic_bool quit_;         // 是否退出
    const pid_t threadId_;          // 当前loop的线程id
    std::unique_ptr<Poller> poller_; // poller对象
    ChannelList activeChannels_;     // 当前有事件发生的channel列表
};