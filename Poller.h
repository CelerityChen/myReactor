#pragma once

#include <vector>
#include <unordered_map>
#include <sys/epoll.h>

class Channel;
class EventLoop;

class Poller{
    public:
        using ChannelList = std::vector<Channel*>;
        Poller(EventLoop* loop);
        ~Poller();

        void poll(int timeoutMs, ChannelList* activeChannels);
        void updateChannel(Channel* channel);
        void removeChannel(Channel* channel);

        bool hasChannel(Channel* channel) const;
    private:
        using EventList = std::vector<struct epoll_event>;
        using ChannelMap = std::unordered_map<int, Channel*>;

        static const int kInitEventListSize = 16;

        int         epollfd_;
        EventList   events_;
        ChannelMap  channels_;
        EventLoop*  ownerLoop_;

        void fillActiveChannels(int numEvents, ChannelList* activeChannels) const;
        void update(int operation, Channel* channel);
};