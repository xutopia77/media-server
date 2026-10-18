
#ifndef UV_UDP_HPP
#define UV_UDP_HPP

#include <cstddef>
#include <functional>

#include "EventLoop.hpp"
#include "SocketAddr.hpp"

namespace uv
{


class Udp
{
public:
    using OnUdpMessageCallback = std::function<void(SocketAddr& _addr, const char* _buf, size_t _len)>;
    Udp(EventLoop* loop);
    virtual ~Udp();

    int bindAndRead(SocketAddr& addr);
    int send(SocketAddr& to, const char* buf, unsigned size);
    void close(DefaultCallback callback);
    void set_msg_cbk(OnUdpMessageCallback callback);

    // Split bind/read for callers that need to bind first and arm the
    // receive loop later (or never). bindAndRead() == bind() + start_read().
    int bind(SocketAddr& addr);
    int start_read();

    // Local bound endpoint (ip:port). Useful for ephemeral-port sockets.
    void get_sock_name(SocketAddr& out);

private:
    // Liveness token shared with uv callbacks (same pattern as Timer): the
    // uv handle may be freed behind our back by EventLoop::stop (it
    // force-closes and deletes every remaining handle), so the destructor and
    // the callbacks must never touch handle_ directly.
    struct UdpCtl;
    UdpCtl* ctl_;
    void onCloseCompleted();
    void onMessage(const sockaddr* from, const char* data, unsigned size);

    static void onMesageReceive(uv_udp_t* handle, ssize_t nread, const uv_buf_t* buf, const struct sockaddr* addr, unsigned flags);
private:
    SocketAddr::IPV ipv_;
    uv_udp_t* handle_;
    DefaultCallback onClose_;

    OnUdpMessageCallback onMessageCallback_;
};

}
#endif
