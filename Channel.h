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

        // 由 EventLoop 调用， 根据 m_revents_ 执行对应的回调
        void handleEvent();

        // 设置回调对象
        void setReadCallback(EventCallback cb) { m_readCallback_ = std::move(cb);  }
        void setWriteCallback(EventCallback cb) { m_writeCallback_ = std::move(cb);  }
        void setErrorCallback(EventCallback cb) { m_errorCallback_ = std::move(cb);  }
        void setCloseCallback(EventCallback cb) { m_closeCallback_ = std::move(cb);  }

        // 向 Poller 注册/更新自己
        void enableReading() { m_events_ |= kReadEvent; update(); }
        void enableWriting() { m_events_ |= kWriteEvent; update(); }
        void disableWriting() { m_events_ &= ~kWriteEvent ; update(); }
        void disableAll() { m_events_ = 0; update(); }

        // Getters
        int fd() const { return m_fd_; }
        int events() const { return m_events_; }
        void setRevents(int revt) { m_revents_ = revt; }    // Poller 设置实际发生的事件
        bool isNoneEvent() const { return m_events_ == 0; }

        // 当前 Channel 在 Poller 中的状态（新建、已添加、已删除）
        int index() const { return m_index_; }
        void setIndex(int idx) { m_index_ = idx; }
        EventLoop* ownerLoop() const { return m_loop_; }
        void remove();

    private:
        void update();          // 调用 m_loop_->updateChannel(this)

        static const int kNoneEvent;
        static const int kReadEvent;
        static const int kWriteEvent;

        EventLoop*  m_loop_;    //  所属的事件循环对象
        const int   m_fd_;      //  文件描述符
        int         m_events_;  //  事件类型
        int         m_revents_; //  实际发生的事件类型
        int         m_index_;   //  用于 Poller 状态追踪

        // 回调函数容器
        EventCallback m_readCallback_;
        EventCallback m_writeCallback_;
        EventCallback m_errorCallback_;
        EventCallback m_closeCallback_;
};