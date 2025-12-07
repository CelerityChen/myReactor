#pragma once

class Channel;

// EventLoop 的前向声明和最小接口，用于编译测试
class EventLoop
{
public:
    void updateChannel(Channel* channel);
    void removeChannel(Channel* channel);
};

