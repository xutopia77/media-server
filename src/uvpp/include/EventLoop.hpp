
#ifndef _EVENT_LOOP_HPP
#define _EVENT_LOOP_HPP

#include <uv.h>
#include <thread>
#include <atomic>
#include <functional>
#include <memory>

namespace uv {
using DefaultCallback = std::function<void()>;

class Async;
class EventLoop {
public:
    enum Mode { Default, New, External };
    enum Status { NotStarted, Started, Stopped };
    EventLoop();
    // Wrap an externally owned uv_loop_t without taking its ownership.
    EventLoop(uv_loop_t* external_loop);
    ~EventLoop();

    static EventLoop *DefaultLoop();
    void prt_handlers_info();
    void run();
    int runNoWait();
    int stop();
    bool isStopped();
    Status getStatus();
    bool isRunInLoopThread();
    void runInThisLoop(const DefaultCallback func);
    uv_loop_t *handle();

    static const char *GetErrorMessage(int status);

private:
    EventLoop(Mode mode);

    std::thread::id loopThreadId_;
    uv_loop_t *loop_ = nullptr;
    Async *async_;
    std::atomic<Status> status_;
    Mode mode_;
};

using EventLoopPtr = std::shared_ptr<uv::EventLoop>;
} // namespace uv
#endif
