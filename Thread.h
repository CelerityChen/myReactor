#pragma once

#include <functional>
#include <thread>
#include <memory>
#include <unistd.h>
#include <string>
#include <atomic>

class Thread{
    using ThreadFunc = std::function<void()>;
public:
    /**
     * @brief 构造函数
     * @param func 线程函数
     * @param name 线程名称
     */
    Thread(ThreadFunc func, const std::string& name = std::string());
    ~Thread();

    void start();
    void join();

    // Getters
    bool getStarted() const { return started_; }
    bool getJoined() const { return joined_; }
    std::thread::id getTid() const { return tid_; }
    const std::string& getName() const { return name_; }
    static int getNumCreated() { return numCreated_; }

    // Setters
    void setDefaultName();

private:
    bool                            started_;       // 是否启动
    bool                            joined_;        // 是否加入
    std::thread::id                 tid_;           // 线程ID
    ThreadFunc                      func_;          // 线程函数
    std::string                     name_;          // 线程名称
    std::shared_ptr<std::thread>    thread_;        // 线程对象
    static std::atomic<int>         numCreated_;    // 创建的线程数量
};