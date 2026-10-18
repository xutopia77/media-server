#ifndef UV_TIMER_HPP
#define UV_TIMER_HPP

#include <functional>
#include "EventLoop.hpp"
namespace uv {

class Timer {
public:
    using TimerCallback = std::function<void(Timer *)>;
    using TimerCloseComplete = std::function<void(Timer *)>;

    Timer(EventLoop *loop, uint64_t timeout, uint64_t repeat, std::function<void(Timer *_timer)> callback);
    virtual ~Timer();

    void start();
    void close(std::function<void(Timer *)> callback);
    void setTimerRepeat(uint64_t ms);

private:
    // Liveness token shared with uv callbacks (forward-declared, defined in
    // Timer.cpp). The uv handle may be freed behind our back by
    // EventLoop::stop (it force-closes every remaining handle), and this
    // object may be destroyed while a close is still pending. The ref-counted
    // token lets the callbacks detect both cases without touching freed
    // memory.
    struct TimerCtl;
    TimerCtl* ctl_;
    uv_timer_t *handle_;
    bool started_;
    uint64_t timeout_;
    uint64_t repeat_;
    std::function<void(Timer *)> callback_;

    TimerCloseComplete closeComplete_;

private:
    void onTimeOut();
    void closeComplete();

    static void process(uv_timer_t *handle);
};

} // namespace uv
#endif
