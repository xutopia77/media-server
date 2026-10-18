
#include "include/Async.hpp"
#include <cstdio>
#include "logger.hpp"
#include "EventLoop.hpp"
namespace uv {

Async::Async(EventLoop *loop) : loop_(loop), handle_(nullptr), onCloseCompletCallback_(nullptr) {}

void Async::init() {
    if (nullptr == handle_) {
        handle_ = new uv_async_t;
        ::uv_async_init(loop_->handle(), handle_, [](uv_async_t *handle) {
            auto async = static_cast<Async *>(handle->data);
            async->process();
        });
        handle_->data = static_cast<void *>(this);
        ::uv_async_send(handle_);
    }
}

Async::~Async() {}

void Async::runInThisLoop(std::function<void()> callback) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        callbacks_.push(callback);
    }
    if (handle_ != nullptr) ::uv_async_send(handle_);
}

void Async::process() {
    std::queue<std::function<void()>> callbacks;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        callbacks_.swap(callbacks);
    }
    while (!callbacks.empty()) {
        auto func = callbacks.front();
        func();
        callbacks.pop();
    }
}

void Async::close(Async::OnCloseCompletedCallback callback) {
    onCloseCompletCallback_ = callback;
    runInThisLoop([this]() {
        if (::uv_is_closing((uv_handle_t *)handle_) == 0) {
            ::uv_close((uv_handle_t *)handle_, [](uv_handle_t *handle) {
                auto ptr = static_cast<Async *>(handle->data);
                if(nullptr != ptr->onCloseCompletCallback_){
                    ptr->onCloseCompletCallback_(ptr);
                }
                delete (uv_async_t *)handle;
            });
        }
    });
}

EventLoop *Async::Loop() {
    return loop_;
}
}
