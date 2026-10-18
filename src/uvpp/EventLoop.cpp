
#include "include/EventLoop.hpp"
#include "include/TcpCon.hpp"
#include "include/Async.hpp"
#include "logger.hpp"
#include "uv.h"
#include <cstddef>
#include <cstdio>
#include <sstream>

namespace uv {

EventLoop::EventLoop() : EventLoop(EventLoop::Mode::New) {}

EventLoop::EventLoop(EventLoop::Mode mode) : loop_(nullptr), async_(nullptr), status_(NotStarted), mode_(mode) {
    if (mode == EventLoop::Mode::New) {
        loop_ = new uv_loop_t();
        ::uv_loop_init(loop_);
    }
    else {
        loop_ = uv_default_loop();
    }
    async_ = new Async(this);
}

EventLoop::EventLoop(uv_loop_t* external_loop)
    : loop_(external_loop), async_(nullptr), status_(NotStarted), mode_(Mode::External) {
    async_ = new Async(this);
}

EventLoop::~EventLoop() {
    int ire = 0;
    // External mode: the loop is owned by the caller, do not close or free it.
    if (mode_ != Mode::External && 0 != (ire = uv_loop_close(loop_))) {
        printf("Failed to close uv_loop_t,(%s)%s\n", uv_err_name(ire), uv_strerror(ire));
    }
    if (async_) {
        delete async_;
        async_ = nullptr;
    }
    if (mode_ == Mode::New && loop_) {
        delete loop_;
        loop_ = nullptr;
    }
}

void EventLoop::prt_handlers_info() {
    uv_walk(
        loop_,
        [](uv_handle_t *handle, void *arg) {
            NET_LOG_I("Active handle found desc:%p, %s", handle, uv_handle_type_name(handle->type));
        },
        NULL);
}

EventLoop *EventLoop::DefaultLoop() {
    static EventLoop defaultLoop(EventLoop::Mode::Default);
    return &defaultLoop;
}

uv_loop_t *EventLoop::handle() {
    return loop_;
}

void EventLoop::run() {
    if (status_ == Status::NotStarted) {
        async_->init();
        loopThreadId_ = std::this_thread::get_id();
        status_ = Status::Started;
        ::uv_run(loop_, UV_RUN_DEFAULT);
        status_ = Status::Stopped;
    }
}

int EventLoop::runNoWait() {
    if (status_ == Status::NotStarted) {
        async_->init();
        loopThreadId_ = std::this_thread::get_id();
        status_ = Status::Started;
        auto rst = ::uv_run(loop_, UV_RUN_NOWAIT);
        status_ = Status::NotStarted;
        return rst;
    }
    return -1;
}

/*
Main thread calls loop->stop()
    ↓
async_->close() sends close request
    ↓
Event loop thread executes callback
    ↓
uv_walk() iterates all handles
    ↓
uv_close() closes each handle
    ↓
while (uv_loop_alive()) loop
    ↓
uv_run(UV_RUN_ONCE) processes close callbacks
    ↓
All handles closed
    ↓
::uv_stop() stops event loop
    ↓
uv_loop_close() success ✓
*/
int EventLoop::stop() {
    if (status_ == Status::Started) {
        async_->close([](Async *ptr) {
            LOG_I("close event loop handle %p", ptr);
            // close all handles
            uv_walk(
                ptr->Loop()->handle(),
                [](uv_handle_t *handle, void *arg) {
                    if (!uv_is_closing(handle)) {
                        uv_close(handle, [](uv_handle_t *h) {
                            NET_LOG_I("close event handle %p,type:%s", h, uv_handle_type_name(h->type));
                            delete h;
                        });
                    }
                    else {
                        NET_LOG_I("close event is not closing, handle %p,type:%s", handle,
                                  uv_handle_type_name(handle->type));
                    }
                },
                nullptr);

            // run event loop until all handles are closed
            while (uv_loop_alive(ptr->Loop()->handle())) {
                uv_run(ptr->Loop()->handle(), UV_RUN_ONCE);
            }
            // stop event loop
            ::uv_stop(ptr->Loop()->handle());
        });
        return 0;
    }
    return -1;
}

bool EventLoop::isStopped() {
    return status_ == Status::Stopped;
}

EventLoop::Status EventLoop::getStatus() {
    return status_;
}

bool EventLoop::isRunInLoopThread() {
    if (status_ == Status::Started) {
        return std::this_thread::get_id() == loopThreadId_;
    }
    //EventLoop未运行.
    return false;
}

void EventLoop::runInThisLoop(const DefaultCallback func) {
    if (nullptr == func) return;
    if (isRunInLoopThread() || isStopped()) {
        func();
        return;
    }
    async_->runInThisLoop(func);
}

const char *EventLoop::GetErrorMessage(int status) {
    if (WriteInfo::Disconnected == status) {
        static char info[] = "the connection is disconnected";
        return info;
    }
    return uv_strerror(status);
}
} // namespace uv