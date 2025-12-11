#pragma once

#include <functional>
#include <string>
#include <vector>
#include <memory>

class EventLoop;
class EventLoopThread;

class EventLoopThreadPool
{
    using ThreadInitCallback = std::function<void(EventLoop*)>;
public:
    /**
     * @brief 构造函数
     * @param baseLoop 基础循环(main loop)
     * @param name 线程池名称
     */
    EventLoopThreadPool(EventLoop* baseLoop, const std::string& name);
    ~EventLoopThreadPool();

    /**
     * @brief 启动线程池
     * @param cb 线程初始化回调
     */
    void start(const ThreadInitCallback& cb = ThreadInitCallback());

    /**
     * @brief 获取下一个事件循环
     * @return 下一个事件循环
     */
    EventLoop* getNextLoop();

    /**
     * @brief 获取所有事件循环
     * @return 所有事件循环
     */
    std::vector<EventLoop*> getAllLoops();

    const std::string& getName() const { return name_;}
    bool getStarted() const { return started_;}
    int getNumThreads() const { return numThreads_;}
    void setNumThreads(int numThreads) { numThreads_ = numThreads; }

private:
    EventLoop*              baseLoop_;          // 基础循环(main loop)
    std::string             name_;              // 线程池名称
    bool                    started_;           // 是否启动线程池
    int                     numThreads_;        // 线程数量
    int                     next_;              // 轮询索引
    std::vector<EventLoop*> loops_;            // 事件循环数组
    std::vector<std::unique_ptr<EventLoopThread>>  threads_;    // 线程数组
};