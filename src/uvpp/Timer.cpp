#include "include/Timer.hpp"

namespace uv{

// Liveness token shared between the Timer object and the uv callbacks.
// refs holds 1 base reference owned by the Timer object itself, plus one
// extra reference for the duration of a pending close callback.
struct Timer::TimerCtl {
    Timer* self; // null once the Timer C++ object has been destroyed
    int refs;
};

Timer::Timer(EventLoop * loop, uint64_t timeout, uint64_t repeat, TimerCallback callback)
    :started_(false),
    handle_(new uv_timer_t),
    timeout_(timeout),
    repeat_(repeat),
    callback_(callback),
    closeComplete_(nullptr)
{
    ctl_ = new TimerCtl{this, 1};
    handle_->data = static_cast<void*>(ctl_);
    ::uv_timer_init(loop->handle(), handle_);
}

Timer::~Timer() {
    // Never touch handle_ here: the uv handle may already have been freed by
    // EventLoop::stop (it force-closes and deletes every remaining handle),
    // or it may still be owned by a pending close callback. Detaching through
    // the ref-counted token makes both cases safe.
    ctl_->self = nullptr;
    if (--ctl_->refs == 0) {
        delete ctl_;
    }
}

void Timer::start()
{
    if (!started_)
    {
        started_ = true;
        ::uv_timer_start(handle_, Timer::process, timeout_, repeat_);
    }
}

void Timer::close(std::function<void(Timer* _timer)> callback)
{
    closeComplete_ = callback;
    if (!handle_)
    {
        // close() already completed earlier (the close cb cleared it);
        // idempotent no-op, just notify
        closeComplete();
        return;
    }
    if (uv_is_active((uv_handle_t*)handle_))
    {
        uv_timer_stop(handle_);
    }
    if (uv_is_closing((uv_handle_t*)handle_) == 0)
    {
        ctl_->refs = 2; // one for this object, one for the pending close cb
        ::uv_close((uv_handle_t*)handle_,
            [](uv_handle_t* handle)
        {
            auto ctl = static_cast<Timer::TimerCtl*>(handle->data);
            delete reinterpret_cast<uv_timer_t*>(handle);
            Timer* self = ctl->self;
            ctl->self = nullptr;
            if (--ctl->refs == 0)
            {
                // the Timer object was destroyed while this close was pending
                delete ctl;
                return;
            }
            if (self)
            {
                self->handle_ = nullptr;
                self->closeComplete(); // may destroy the Timer (and free ctl)
            }
        });
    }
    else
    {
        closeComplete();
    }
}


void Timer::setTimerRepeat(uint64_t ms)
{
    repeat_ = ms;
    ::uv_timer_set_repeat(handle_, ms);
}


void Timer::onTimeOut()
{
    if (callback_)
    {
        callback_(this);
    }
}

void Timer::closeComplete()
{
    if (closeComplete_)
        closeComplete_(this);
}

void Timer::process(uv_timer_t * handle)
{
    auto ctl = static_cast<Timer::TimerCtl*>(handle->data);
    // self is null when the Timer object was destroyed without close(); the
    // uv timer may still fire until the loop drains it, so skip.
    if (ctl->self)
    {
        ctl->self->onTimeOut();
    }
}

}
