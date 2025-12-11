/**
 * @file EchoServer.cc
 * @brief 基于 TcpServer 的 Echo 服务器示例
 * 
 * 这是一个完整的单线程、单 Reactor 网络服务器示例。
 * 服务器功能：
 * - 接受客户端连接
 * - 接收客户端消息并回显
 * - 处理连接关闭
 * 
 * 使用 TcpServer 简化了服务器实现，只需设置消息回调即可。
 */

#include "TcpServer.h"
#include <iostream>
#include <thread>
#include <chrono>

/**
 * @brief 消息处理回调函数
 * @param conn 连接指针
 * @param message 接收到的消息
 */
void onMessage(std::shared_ptr<TcpConnection> conn, const std::string& message)
{
    std::cout << "Received from fd " << conn->getFd() << ": " << message;
    
    // 回显消息（原样返回）
    conn->send(message);
}

int main()
{
    std::cout << "=== Single-threaded Single-Reactor Echo Server ===" << std::endl;
    std::cout << "This is a basic Reactor pattern implementation for learning." << std::endl;
    std::cout << std::endl;
    
    // 创建事件循环
    EventLoop loop;
    
    // 创建 TCP 服务器，监听 0.0.0.0:8000
    TcpServer server(&loop, "0.0.0.0", 8000);

    // 设置 4 各工作线程（4个 SubLoop）
    server.setNumThreads(4);
    
    // 设置消息回调（回显功能）
    server.setMessageCallback(onMessage);
    
    // 启动服务器
    server.start();
    
    std::cout << "Server is running on port 8000" << std::endl;
    std::cout << "Waiting for connections..." << std::endl;
    std::cout << std::endl;
    
    std::thread quitThread([&loop](){
        std::this_thread::sleep_for(std::chrono::seconds(10));
        std::cout << "[QuitThread] calling loop.quit()..." << std::endl;
        loop.quit();
    });

    // 运行事件循环（阻塞调用）
    loop.loop();

    std::cout << "[MainThread] loop.loop() returned" << std::endl;
    quitThread.join();

    std::cout << "Server shutdown complete" << std::endl;
    return 0;
}

