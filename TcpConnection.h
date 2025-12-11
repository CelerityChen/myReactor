#pragma once

#include <memory>
#include <string>
#include <functional>
#include <netinet/in.h>

class Channel;
class EventLoop;

/**
 * @brief TcpConnection 类 - TCP 连接封装
 * 
 * TcpConnection 代表一个已建立的 TCP 连接，负责：
 * 1. 管理连接的生命周期
 * 2. 处理数据的读取和发送
 * 3. 处理连接关闭
 * 
 * 每个 TcpConnection 都对应一个 Channel，用于监听该连接上的事件。
 * 
 * 使用 shared_from_this 确保在回调函数中能够正确获取 shared_ptr 对象。
 */
class TcpConnection : public std::enable_shared_from_this<TcpConnection>
{
    // 消息到达的回调函数类型：参数为连接指针和接收到的消息
    using MessageCallback = std::function<void(std::shared_ptr<TcpConnection>, const std::string&)>;
    using ConnectionCallback = std::function<void(const std::shared_ptr<TcpConnection>&)>;
    // 连接关闭的回调函数类型：参数为连接指针
    using CloseCallback = std::function<void(std::shared_ptr<TcpConnection>)>;
public:
    /**
     * @brief 构造函数
     * @param loop 事件循环指针
     * @param sockfd 已连接的 socket 文件描述符
     * @param clientAddr 客户端地址
     */
    TcpConnection(EventLoop* loop, int sockfd, const struct sockaddr_in& clientAddr);
    ~TcpConnection();

    int getFd() const { return sockfd_; }
    EventLoop* getLoop() const { return loop_; }
    void send(const std::string& message);
    void close();
    void setMessageCallback(const MessageCallback& cb) { messageCallback_ = cb; }
    void setConnectionCallback(const ConnectionCallback& cb) { connectionCallback_ = cb; }
    void setCloseCallback(const CloseCallback& cb) { closeCallback_ = cb; }
    void connectEstablished();

private:
    EventLoop*                  loop_;              // 事件循环指针
    int                         sockfd_;            // socket 文件描述符
    struct sockaddr_in          clientAddr_;        // 客户端地址
    std::unique_ptr<Channel>    channel_;           // 对应的 Channel
    std::string                 inputBuffer_;       // 输入缓冲区（接收数据）
    std::string                 outputBuffer_;      // 输出缓冲区（发送数据）
    MessageCallback             messageCallback_;   // 消息到达回调
    ConnectionCallback          connectionCallback_; // 连接建立回调
    CloseCallback               closeCallback_;     // 连接关闭回调
    bool                        disconnected_;      // 连接是否已断开

private:
    /**
     * @brief 处理读事件
     */
    void handleRead();
    /**
     * @brief 处理写事件
     */
    void handleWrite();
    /**
     * @brief 处理错误事件
     */
    void handleError();
    /**
     * @brief 处理关闭事件
     */
    void handleClose();
};