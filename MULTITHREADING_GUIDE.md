# myReactor 多线程多 Reactor 实现指南

## 一、架构概述

### 1.1 当前架构（单线程单 Reactor）

当前 myReactor 项目采用**单线程单 Reactor**模型：
- 只有一个 `EventLoop`（主循环）
- `Acceptor` 和所有 `TcpConnection` 共享同一个 `EventLoop`
- 所有 I/O 操作和事件处理都在同一个线程中完成

**架构图：**
```
┌─────────────────────────────────┐
│   Main Thread                   │
│  ┌───────────────────────────┐  │
│  │  EventLoop                │  │
│  │  ┌─────────────────────┐   │  │
│  │  │  Acceptor          │   │  │
│  │  │  (监听新连接)       │   │  │
│  │  └─────────────────────┘   │  │
│  │  ┌─────────────────────┐   │  │
│  │  │  TcpConnection 1    │   │  │
│  │  │  TcpConnection 2    │   │  │
│  │  │  TcpConnection N    │   │  │
│  │  └─────────────────────┘   │  │
│  └───────────────────────────┘  │
└─────────────────────────────────┘
```

### 1.2 目标架构（多线程多 Reactor - One Loop Per Thread）

目标实现**多线程多 Reactor**模型（One Loop Per Thread）：
- **主 Reactor（MainLoop）**：只负责接受新连接（`Acceptor`）
- **子 Reactor（SubLoop）**：处理已建立连接的 I/O 事件
- **One Loop Per Thread**：每个线程拥有一个独立的 `EventLoop`

**架构图：**
```
┌─────────────────────────────────────────┐
│         MainLoop (主线程)                │
│  ┌──────────────────────────────────┐   │
│  │  Acceptor (监听新连接)            │   │
│  │  listenfd -> Channel -> Poller   │   │
│  └──────────────────────────────────┘   │
│           │                              │
│           │ 新连接到达                    │
│           ▼                              │
│  ┌──────────────────────────────────┐   │
│  │  EventLoopThreadPool              │   │
│  │  轮询分配连接给 SubLoop           │   │
│  └──────────────────────────────────┘   │
└─────────────────────────────────────────┘
           │
           │ 分配连接
           ▼
┌──────────────────┐  ┌──────────────────┐  ┌──────────────────┐
│  SubLoop 1       │  │  SubLoop 2       │  │  SubLoop N       │
│  (线程1)         │  │  (线程2)         │  │  (线程N)         │
│  ┌────────────┐  │  │  ┌────────────┐  │  │  ┌────────────┐  │
│  │ EventLoop  │  │  │  │ EventLoop  │  │  │  │ EventLoop  │  │
│  │ Poller     │  │  │  │ Poller     │  │  │  │ Poller     │  │
│  └────────────┘  │  │  └────────────┘  │  │  └────────────┘  │
│  ┌────────────┐  │  │  ┌────────────┐  │  │  ┌────────────┐  │
│  │TcpConn 1   │  │  │  │TcpConn 3   │  │  │  │TcpConn 5   │  │
│  │TcpConn 2   │  │  │  │TcpConn 4   │  │  │  │TcpConn 6   │  │
│  └────────────┘  │  │  └────────────┘  │  │  └────────────┘  │
└──────────────────┘  └──────────────────┘  └──────────────────┘
```

---

## 二、核心组件设计

### 2.1 Thread 类（线程封装）

**职责：** 封装 `std::thread`，提供线程管理功能

**需要实现的功能：**
- 线程创建和启动
- 线程 ID 获取
- 线程名称设置
- 线程生命周期管理（start、join）

**设计要点：**
- 使用 `std::thread` 作为底层线程实现
- 使用 `syscall(SYS_gettid)` 获取真实的线程 ID（Linux 特有）
- 支持线程名称设置，便于调试
- 实现 `start()` 和 `join()` 方法

**关键成员：**
- `std::shared_ptr<std::thread> thread_`：线程句柄
- `pid_t tid_`：线程 ID
- `std::string name_`：线程名称
- `ThreadFunc func_`：线程执行函数

---

### 2.2 EventLoopThread 类（One Loop Per Thread 实现）

**职责：** 封装一个线程和一个 `EventLoop`，实现 "一个线程一个循环"

**需要实现的功能：**
- 在新线程中创建独立的 `EventLoop`
- 提供线程同步机制，确保主线程能获取到子线程的 `EventLoop` 指针
- 支持线程初始化回调

**设计要点：**
- 使用条件变量（`std::condition_variable`）同步线程创建
- 子线程创建 `EventLoop` 后，通过条件变量通知主线程
- 主线程通过 `startLoop()` 方法等待并获取 `EventLoop` 指针
- 每个线程拥有独立的 `EventLoop` 实例（线程局部存储）

**关键成员：**
- `EventLoop* loop_`：指向子线程中的 `EventLoop`
- `Thread thread_`：封装的线程对象
- `std::mutex mutex_`：保护共享数据
- `std::condition_variable cond_`：线程同步
- `ThreadInitCallback callback_`：线程初始化回调

**关键方法：**
- `EventLoop* startLoop()`：启动线程，返回 `EventLoop` 指针
- `void threadFunc()`：线程函数，创建 `EventLoop` 并进入循环

**工作流程：**
1. 主线程调用 `startLoop()`
2. `startLoop()` 启动新线程，执行 `threadFunc()`
3. 新线程创建 `EventLoop`，通过条件变量通知主线程
4. 主线程获取 `EventLoop` 指针后返回
5. 新线程进入 `EventLoop::loop()`，开始事件循环

---

### 2.3 EventLoopThreadPool 类（线程池管理）

**职责：** 管理多个 `EventLoopThread`，提供连接分配策略

**需要实现的功能：**
- 创建和管理多个 `EventLoopThread`
- 提供连接分配策略（轮询算法）
- 支持单线程模式（向后兼容）
- 支持线程初始化回调

**设计要点：**
- 使用 `std::vector` 存储多个 `EventLoopThread` 和对应的 `EventLoop` 指针
- 实现轮询算法（Round-Robin）分配新连接
- 当 `numThreads_ == 0` 时，退化为单线程模式，使用 `baseLoop_`
- 提供 `getNextLoop()` 方法，返回下一个可用的 `EventLoop`

**关键成员：**
- `EventLoop* baseLoop_`：主 `EventLoop`（MainLoop）
- `int numThreads_`：线程数量
- `int next_`：轮询索引
- `std::vector<std::unique_ptr<EventLoopThread>> threads_`：线程池
- `std::vector<EventLoop*> loops_`：所有 SubLoop 指针

**关键方法：**
- `void setThreadNum(int numThreads)`：设置线程数量
- `void start(const ThreadInitCallback& cb)`：启动线程池
- `EventLoop* getNextLoop()`：获取下一个 `EventLoop`（轮询）
- `std::vector<EventLoop*> getAllLoops()`：获取所有 `EventLoop` 指针

**工作流程：**
1. 调用 `setThreadNum()` 设置线程数
2. 调用 `start()` 创建并启动所有线程
3. 每个线程创建独立的 `EventLoop`，加入 `loops_` 数组
4. 新连接到达时，通过 `getNextLoop()` 轮询分配

---

### 2.4 EventLoop 增强（线程间通信）

**职责：** 增强 `EventLoop`，支持跨线程安全调用

**需要新增的功能：**
- **wakeupFd**：用于唤醒阻塞在 `epoll_wait` 的线程
- **runInLoop**：在 `EventLoop` 所在线程中执行回调
- **queueInLoop**：将回调加入队列，并唤醒线程
- **doPendingFunctors**：执行队列中的回调

**设计要点：**

#### 2.4.1 wakeupFd（事件通知机制）

**作用：** 当其他线程需要唤醒阻塞在 `epoll_wait` 的线程时使用

**实现方式：**
- 使用 `eventfd()` 创建文件描述符（Linux 特有）
- 将 `wakeupFd_` 注册到 `Poller`，监听 `EPOLLIN` 事件
- 写入数据到 `wakeupFd_` 会触发 `EPOLLIN` 事件，唤醒线程
- 读取数据清除事件状态

**关键成员：**
- `int wakeupFd_`：唤醒文件描述符
- `std::unique_ptr<Channel> wakeupChannel_`：对应的 `Channel`

**关键方法：**
- `void wakeup()`：写入数据，触发事件
- `void handleRead()`：读取数据，清除事件

#### 2.4.2 runInLoop 和 queueInLoop（跨线程调用）

**runInLoop：** 在 `EventLoop` 所在线程中执行回调
- 如果当前线程就是 `EventLoop` 线程，直接执行
- 否则，调用 `queueInLoop` 加入队列

**queueInLoop：** 将回调加入队列，并唤醒线程
- 将回调加入 `pendingFunctors_` 队列
- 如果不在 `EventLoop` 线程，或正在执行 `doPendingFunctors`，则唤醒线程

**doPendingFunctors：** 执行队列中的回调
- 在 `EventLoop::loop()` 中，处理完 I/O 事件后调用
- 执行所有待处理的回调函数

**关键成员：**
- `std::vector<Functor> pendingFunctors_`：待执行的回调队列
- `std::mutex mutex_`：保护 `pendingFunctors_`
- `bool callingPendingFunctors_`：是否正在执行回调

**关键方法：**
- `void runInLoop(Functor cb)`：在 Loop 线程中执行
- `void queueInLoop(Functor cb)`：加入队列，唤醒线程
- `void doPendingFunctors()`：执行队列中的回调

**工作流程：**
1. 其他线程调用 `ioLoop->runInLoop(callback)`
2. `runInLoop` 检查是否在 `EventLoop` 线程
3. 如果不在，调用 `queueInLoop` 加入队列
4. `queueInLoop` 唤醒 `EventLoop` 线程（通过 `wakeup()`）
5. `EventLoop` 线程从 `epoll_wait` 返回，处理 `wakeupFd_` 事件
6. 在 `doPendingFunctors()` 中执行回调

---

## 三、实现步骤

### 步骤 1：创建线程基础设施

#### 1.1 实现 Thread 类

**文件：** `Thread.h` 和 `Thread.cc`

**需要实现：**
- 构造函数：接受线程函数和线程名称
- `start()`：启动线程
- `join()`：等待线程结束
- `tid()`：获取线程 ID
- `name()`：获取线程名称

**注意事项：**
- 使用 `std::thread` 作为底层实现
- 使用 `syscall(SYS_gettid)` 获取真实线程 ID
- 线程启动后才获取线程 ID（在 `threadFunc` 中）

---

### 步骤 2：实现 EventLoopThread

#### 2.1 创建 EventLoopThread 类

**文件：** `EventLoopThread.h` 和 `EventLoopThread.cc`

**需要实现：**
- 构造函数：接受线程初始化回调和线程名称
- `EventLoop* startLoop()`：启动线程，返回 `EventLoop` 指针
- `void threadFunc()`：线程函数，创建 `EventLoop` 并进入循环

**关键实现细节：**
- 使用 `std::mutex` 和 `std::condition_variable` 同步
- 主线程调用 `startLoop()` 后，等待子线程创建 `EventLoop`
- 子线程创建 `EventLoop` 后，通过条件变量通知主线程
- 主线程获取 `EventLoop` 指针后返回，子线程继续运行

**伪代码流程：**
```
主线程：startLoop()
  └─> 启动新线程 threadFunc()
      └─> 等待条件变量（获取 loop_ 指针）

子线程：threadFunc()
  └─> 创建 EventLoop loop
  └─> 执行初始化回调 callback_(loop)
  └─> 设置 loop_ = &loop
  └─> 通知条件变量
  └─> 进入 loop.loop()（阻塞）
```

---

### 步骤 3：实现 EventLoopThreadPool

#### 3.1 创建 EventLoopThreadPool 类

**文件：** `EventLoopThreadPool.h` 和 `EventLoopThreadPool.cc`

**需要实现：**
- 构造函数：接受 `baseLoop` 和名称
- `setThreadNum(int numThreads)`：设置线程数量
- `start(const ThreadInitCallback& cb)`：启动线程池
- `EventLoop* getNextLoop()`：轮询获取下一个 `EventLoop`
- `std::vector<EventLoop*> getAllLoops()`：获取所有 `EventLoop` 指针

**关键实现细节：**
- 如果 `numThreads_ == 0`，使用 `baseLoop_`（单线程模式）
- 创建 `numThreads_` 个 `EventLoopThread`
- 调用每个线程的 `startLoop()`，获取 `EventLoop` 指针
- 实现轮询算法：`next_` 索引递增，到达末尾时重置为 0

---

### 步骤 4：增强 EventLoop（线程间通信）

#### 4.1 添加 wakeupFd 支持

**修改文件：** `EventLoop.h` 和 `EventLoop.cc`

**需要添加：**
- `int wakeupFd_`：唤醒文件描述符
- `std::unique_ptr<Channel> wakeupChannel_`：对应的 `Channel`
- `void wakeup()`：写入数据，触发事件
- `void handleRead()`：读取数据，清除事件

**实现细节：**
- 在构造函数中使用 `eventfd()` 创建 `wakeupFd_`
- 创建 `wakeupChannel_`，监听 `EPOLLIN` 事件
- 设置 `wakeupChannel_` 的读回调为 `handleRead`
- 在析构函数中关闭 `wakeupFd_`

#### 4.2 实现 runInLoop 和 queueInLoop

**修改文件：** `EventLoop.h` 和 `EventLoop.cc`

**需要添加：**
- `using Functor = std::function<void()>`：回调函数类型
- `std::vector<Functor> pendingFunctors_`：待执行的回调队列
- `std::mutex mutex_`：保护 `pendingFunctors_`
- `bool callingPendingFunctors_`：是否正在执行回调
- `void runInLoop(Functor cb)`：在 Loop 线程中执行
- `void queueInLoop(Functor cb)`：加入队列，唤醒线程
- `void doPendingFunctors()`：执行队列中的回调

**实现细节：**
- `runInLoop`：检查 `isInLoopThread()`，如果是直接执行，否则调用 `queueInLoop`
- `queueInLoop`：加锁将回调加入队列，如果不在 `EventLoop` 线程或正在执行回调，则调用 `wakeup()`
- `doPendingFunctors`：在 `loop()` 中，处理完 I/O 事件后调用，执行所有回调

**修改 `loop()` 方法：**
- 在处理完 I/O 事件后，调用 `doPendingFunctors()`

---

### 步骤 5：修改 TcpServer（集成线程池）

#### 5.1 添加线程池成员

**修改文件：** `TcpServer.h` 和 `TcpServer.cc`

**需要添加：**
- `std::shared_ptr<EventLoopThreadPool> threadPool_`：线程池指针
- `void setThreadNum(int numThreads)`：设置线程数量

**修改构造函数：**
- 创建 `EventLoopThreadPool` 对象，传入 `baseLoop_`（即 `loop_`）
- 在 `start()` 方法中启动线程池

#### 5.2 修改 newConnection 方法

**修改文件：** `TcpServer.cc`

**需要修改：**
- 从线程池获取一个 `SubLoop`：`EventLoop* ioLoop = threadPool_->getNextLoop()`
- 创建 `TcpConnection` 时，使用 `ioLoop` 而不是 `loop_`
- 使用 `ioLoop->runInLoop()` 在 `ioLoop` 的线程中执行 `connectEstablished()`

**关键点：**
- 新连接不再绑定到主 `EventLoop`，而是绑定到从线程池获取的 `SubLoop`
- 使用 `runInLoop` 确保在正确的线程中执行操作

---

### 步骤 6：确保线程安全

#### 6.1 增强 isInLoopThread 检查

**修改文件：** `EventLoop.h` 和 `EventLoop.cc`

**确保：**
- `threadId_` 正确记录创建 `EventLoop` 的线程 ID
- `isInLoopThread()` 方法正确判断当前线程是否是 `EventLoop` 线程
- 所有对 `Channel` 的操作都必须在 `EventLoop` 线程中执行

#### 6.2 添加线程局部存储检查（可选）

**修改文件：** `EventLoop.cc`

**可选实现：**
- 使用 `thread_local` 变量防止同一线程创建多个 `EventLoop`
- 在构造函数中检查，如果已存在则报错

---

## 四、关键设计模式

### 4.1 One Loop Per Thread

**核心思想：** 每个线程拥有一个独立的 `EventLoop`

**实现方式：**
- `EventLoopThread` 在新线程中创建 `EventLoop`
- 每个线程的 `EventLoop` 独立运行，互不干扰
- 通过线程局部存储确保线程安全

**优势：**
- 无锁设计：同一线程内的操作无需加锁
- 简单高效：避免了复杂的线程同步
- 充分利用多核 CPU

---

### 4.2 主从 Reactor 模式

**核心思想：** 主 Reactor 接受连接，从 Reactor 处理 I/O

**实现方式：**
- 主 `EventLoop`（MainLoop）只负责 `Acceptor`
- 子 `EventLoop`（SubLoop）处理已建立的连接
- 通过 `EventLoopThreadPool` 管理多个 SubLoop

**优势：**
- 职责分离：连接建立与 I/O 处理分离
- 性能提升：主 Reactor 不会被 I/O 操作阻塞
- 扩展性好：可以根据负载调整 SubLoop 数量

---

### 4.3 轮询分配策略

**核心思想：** 新连接按顺序分配给不同的 SubLoop

**实现方式：**
- 使用轮询算法（Round-Robin）
- `next_` 索引递增，到达末尾时重置为 0

**优势：**
- 简单高效：无需复杂的负载计算
- 负载均衡：新连接均匀分配到各 SubLoop
- 可预测：连接分配顺序确定

**可能的优化：**
- 可以根据各 SubLoop 的连接数进行负载均衡
- 可以根据 CPU 使用率进行动态调整

---

## 五、使用示例

### 5.1 单线程模式（向后兼容）

```cpp
EventLoop loop;
TcpServer server(&loop, "127.0.0.1", 8000);

// 不调用 setThreadNum，默认单线程
server.setMessageCallback(onMessage);
server.start();
loop.loop();
```

### 5.2 多线程模式

```cpp
EventLoop loop;
TcpServer server(&loop, "127.0.0.1", 8000);

// 设置 4 个工作线程（4 个 SubLoop）
server.setThreadNum(4);

server.setMessageCallback(onMessage);
server.start();
loop.loop();
```

---

## 六、注意事项

### 6.1 线程安全

**重要原则：**
- 所有对 `Channel` 的操作都必须在 `EventLoop` 线程中执行
- 跨线程操作必须通过 `runInLoop` 或 `queueInLoop`
- 不能在非 `EventLoop` 线程中直接操作 `Channel`

**常见错误：**
- 在其他线程中直接调用 `channel->update()`（错误）
- 在其他线程中直接调用 `conn->send()`（错误）

**正确做法：**
- 使用 `ioLoop->runInLoop([conn]() { conn->send(data); })`（正确）

---

### 6.2 回调函数

**注意事项：**
- 用户回调（如 `MessageCallback`）在 SubLoop 线程中执行
- 如果回调中有共享数据，需要加锁保护
- 回调函数应该尽量快速执行，避免阻塞

---

### 6.3 连接分配

**当前实现：**
- 使用轮询算法，简单但可能不够均衡
- 如果某个连接处理时间很长，可能导致负载不均

**可能的优化：**
- 根据各 SubLoop 的连接数进行负载均衡
- 根据 CPU 使用率进行动态调整
- 使用更复杂的分配策略（如最少连接数）

---

### 6.4 资源管理

**注意事项：**
- `EventLoopThread` 的生命周期管理
- `TcpConnection` 的生命周期管理
- 线程池的启动和关闭顺序

**建议：**
- 使用智能指针管理资源
- 确保线程池在 `TcpServer` 析构前正确关闭
- 确保所有连接在 `EventLoop` 关闭前正确清理

---

## 七、测试建议

### 7.1 功能测试

- **单线程模式测试**：确保向后兼容
- **多线程模式测试**：验证连接分配和 I/O 处理
- **并发测试**：多个客户端同时连接，验证线程安全

### 7.2 性能测试

- **吞吐量测试**：比较单线程和多线程模式的性能
- **延迟测试**：验证多线程模式是否降低延迟
- **CPU 使用率测试**：验证是否充分利用多核 CPU

### 7.3 压力测试

- **高并发连接**：测试大量并发连接的处理能力
- **长时间运行**：测试长时间运行的稳定性
- **资源泄漏测试**：确保没有内存泄漏或文件描述符泄漏

---

## 八、实现顺序建议

1. **第一步**：实现 `Thread` 类（线程基础设施）
2. **第二步**：实现 `EventLoopThread` 类（One Loop Per Thread）
3. **第三步**：增强 `EventLoop`（添加 wakeupFd 和 runInLoop）
4. **第四步**：实现 `EventLoopThreadPool` 类（线程池管理）
5. **第五步**：修改 `TcpServer`（集成线程池）
6. **第六步**：测试和优化

---

## 九、总结

实现多线程多 Reactor 模型的关键点：

1. **EventLoopThread**：实现 "One Loop Per Thread"
2. **EventLoopThreadPool**：管理多个工作线程
3. **wakeupFd**：实现线程间唤醒
4. **runInLoop/queueInLoop**：实现跨线程安全调用
5. **轮询分配**：新连接均匀分配到各 SubLoop

这种设计既保持了单线程编程的简单性，又充分利用了多核 CPU 的性能，是高性能网络库的经典架构。
