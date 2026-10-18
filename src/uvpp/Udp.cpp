#include "include/Udp.hpp"
#include "include/LogWriter.hpp"
#include "logger.hpp"
#include "uv.h"
#include <cstdio>

namespace uv{

// Liveness token shared between the Udp object and the uv callbacks.
// refs holds 1 base reference owned by the Udp object itself, plus one
// extra reference for the duration of a pending close callback.
struct Udp::UdpCtl {
    Udp* self; // null once the Udp C++ object has been destroyed
    int refs;
};

Udp::Udp(EventLoop *loop) : handle_(new uv_udp_t()), onMessageCallback_(nullptr) {
    ctl_ = new UdpCtl{this, 1};
    ::uv_udp_init(loop->handle(), handle_);
    handle_->data = static_cast<void*>(ctl_);
}

Udp::~Udp() {
    // Never touch handle_ here: the uv handle may already have been freed by
    // EventLoop::stop (it force-closes and deletes every remaining handle),
    // or it may still be owned by a pending close callback. Detaching through
    // the ref-counted token makes both cases safe (same contract as Timer).
    ctl_->self = nullptr;
    if (--ctl_->refs == 0) {
        delete ctl_;
    }
}

int Udp::bind(SocketAddr& addr)
{
    if (nullptr == handle_) {
        return -1;
    }
    ipv_ = addr.Ipv();
    return uv_udp_bind(handle_, addr.Addr(), 0);
}

int Udp::start_read()
{
    if (nullptr == handle_) {
        return -1;
    }
    return ::uv_udp_recv_start(handle_,
        [](uv_handle_t *handle, size_t suggested_size, uv_buf_t *buf)
    {
        buf->base = new char[suggested_size];
#if _MSC_VER
        buf->len = (ULONG)suggested_size;
#else
        buf->len = suggested_size;
#endif
    },
        &Udp::onMesageReceive);
}

int Udp::bindAndRead(SocketAddr& addr)
{
    auto rst = bind(addr);
    if (0 != rst)
    {
        return rst;
    }
    return start_read();
}

void Udp::get_sock_name(SocketAddr& out)
{
    if (nullptr == handle_) {
        return;
    }
    struct sockaddr_storage ss;
    int len = sizeof(ss);
    if (0 != ::uv_udp_getsockname(handle_, (struct sockaddr *)&ss, &len)) {
        return;
    }
    out = SocketAddr((const sockaddr *)&ss, ipv_);
}

int Udp::send(SocketAddr& to, const char* buf, unsigned size)
{
    if (nullptr == handle_) {
        return -1;
    }
    const uv_buf_t uvbuf = uv_buf_init(const_cast<char*>(buf), size);
    int iRe = ::uv_udp_try_send(handle_, &uvbuf, 1, to.Addr());
    if(iRe <= 0){
        NET_LOG_I("to=%s, hdl=%p,len=%d,%s", to.to_string().c_str(), handle_, size, uv_strerror(iRe));
    }
    return iRe;
}

void Udp::close(std::function<void()> callback) {
    onClose_ = callback;
    if (nullptr == handle_)
    {
        // close() already completed earlier (the close cb cleared it);
        // idempotent no-op, just notify
        onCloseCompleted();
        return;
    }
    if (uv_is_active((uv_handle_t *)handle_)) {
        uv_udp_recv_stop(handle_);
    }
    if (uv_is_closing((uv_handle_t *)handle_) == 0)
    {
        ctl_->refs = 2; // one for this object, one for the pending close cb
        ::uv_close((uv_handle_t *)handle_, [](uv_handle_t *handle) {
            auto ctl = static_cast<Udp::UdpCtl*>(handle->data);
            delete reinterpret_cast<uv_udp_t*>(handle);
            Udp* self = ctl->self;
            ctl->self = nullptr;
            if (--ctl->refs == 0)
            {
                // the Udp object was destroyed while this close was pending
                delete ctl;
                return;
            }
            if (self)
            {
                self->handle_ = nullptr;
                self->onCloseCompleted(); // may destroy the Udp (and free ctl)
            }
        });
    }
    else
    {
        onCloseCompleted();
    }
}

void Udp::onCloseCompleted() {
    // fire exactly once: clear before invoking so a re-entrant or repeated
    // close() never double-fires the callback
    if (onClose_) {
        auto callback = onClose_;
        onClose_ = nullptr;
        callback();
    }
}

void Udp::onMessage(const sockaddr *from, const char *data, unsigned size) {
    if (nullptr != onMessageCallback_) {
        SocketAddr addr(from, ipv_);
        onMessageCallback_(addr, data, size);
    }
}

void Udp::set_msg_cbk(std::function<void(SocketAddr &_addr, const char *_buf, size_t _len)> callback) {
    onMessageCallback_ = callback;
}

void Udp::onMesageReceive(uv_udp_t* handle, ssize_t nread, const uv_buf_t* buf, const sockaddr* addr, unsigned flags)
{
    auto ctl = static_cast<Udp::UdpCtl*>(handle->data);
    // self is null when the Udp object was destroyed without close(); the
    // receive callback may still fire until the loop drains it, so skip.
    if (nullptr == ctl->self)
    {
        delete[](buf->base);
        return;
    }

    if (nread < 0)
    {
        std::string info("udp read error :");
        info += EventLoop::GetErrorMessage((int)nread);
        NET_LOG_E(info.c_str());
    }
    else if(nread >0)
    {
        ctl->self->onMessage(addr, buf->base, (unsigned)nread);
    }
    else;

    delete[](buf->base);
}

}
