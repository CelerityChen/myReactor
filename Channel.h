#pragma once

#include <functional>
#include <memory>

class EventLoop;

class Channel
{
    public:
        using EventCallback = std::function<void()>;

        Channel(EventLoop* loop, int fd);
        ~Channel();

        // 由 EventLoop 调用， 根据 revents_ 执行对应的回调
        void handleEvent();

        // 设置回调对象
        void setReadCallback(EventCallback cb) { readCallback_ = std::move(cb);  }
        void setWriteCallback(EventCallback cb) { writeCallback_ = std::move(cb);  }
        void setErrorCallback(EventCallback cb) { errorCallback_ = std::move(cb);  }
        void setCloseCallback(EventCallback cb) { closeCallback_ = std::move(cb);  }

        // 向 Poller 注册/更新自己
        void enableReading() { events_ |= kReadEvent; update(); }
        void enableWriting() { events_ |= kWriteEvent; update(); }
        void disableWriting() { events_ &= ~kWriteEvent ; update(); }
        void disableAll() { events_ = 0; update(); }

        // Getters
        int fd() const { return fd_; }
        int events() const { return events_; }
        void setRevents(int revt) { revents_ = revt; }    // Poller 设置实际发生的事件
        bool isNoneEvent() const { return events_ == 0; }

        // 当前 Channel 在 Poller 中的状态（新建、已添加、已删除）
        int index() const { return index_; }
        void setIndex(int idx) { index_ = idx; }
        EventLoop* ownerLoop() const { return loop_; }
        void remove();

        // 在执行回调函数时，防止回调所依附的对象（
        // 通常是 TcpConnection，是 Channel 上层设计，未知）已经销毁
        void tie(const std::shared_ptr<void>&);

    private:
        static const int kNoneEvent;
        static const int kReadEvent;
        static const int kWriteEvent;

        EventLoop*  loop_;    //  所属的事件循环对象
        const int   fd_;      //  文件描述符
        int         events_;  //  事件类型
        int         revents_; //  实际发生的事件类型
        int         index_;   //  用于 Poller 状态追踪

        std::weak_ptr<void> tie_;   // 在执行回调时，延长 TcpConnection 的生命周期
        bool                tied_; 

        // 回调函数容器
        EventCallback readCallback_;
        EventCallback writeCallback_;
        EventCallback errorCallback_;
        EventCallback closeCallback_;

    private:
        void update();          // 调用 loop_->updateChannel(this)
        // handleEvent()所调用的（真正执行回调的函数）
        void handleEventWithGuard();
};