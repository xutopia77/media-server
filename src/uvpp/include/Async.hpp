
#ifndef _ASYNC_HPP
#define _ASYNC_HPP

#include <memory>
#include <functional>
#include <queue>
#include <mutex>
#include "uv.h"

namespace uv {

class EventLoop;

class Async : public std::enable_shared_from_this<Async> {
public:
    using OnCloseCompletedCallback = std::function<void(Async *)>;
    Async(EventLoop *loop);
    void init();
    virtual ~Async();

    void runInThisLoop(std::function<void()> callback);

    void close(OnCloseCompletedCallback callback);
    EventLoop *Loop();

private:
    EventLoop *loop_;
    std::mutex mutex_;
    uv_async_t *handle_;
    std::queue<std::function<void()>> callbacks_;
    OnCloseCompletedCallback onCloseCompletCallback_;
    void process();
};

using AsyncPtr = std::shared_ptr<Async>;

} // namespace uv
#endif
