#ifndef UV_TCP_ACCEPTER_HPP
#define UV_TCP_ACCEPTER_HPP

#include <functional>
#include "EventLoop.hpp"
#include "SocketAddr.hpp"

namespace uv {

using NewConnectionCallback = std::function<void(EventLoop *, uv_tcp_t*)>;

class TcpAcceptor {
public:
    TcpAcceptor(EventLoop *loop, bool tcpNoDelay);

    virtual ~TcpAcceptor();

    bool bind(SocketAddr &addr);
    bool listen();
    bool isListen();
    void close(DefaultCallback callback);
    bool isTcpNoDelay();
    void setNewConnectionCallback(NewConnectionCallback callback);

    EventLoop *Loop();

private:
    bool listened_;
    bool tcpNoDelay_;
    EventLoop *loop_;
    NewConnectionCallback callback_;
    DefaultCallback onCloseCompletCallback_;
    uv_tcp_t* server_;
    SocketAddr m_addr;

    void onNewConnect(uv_tcp_t* client);
    void onCloseComplete();
};

} // namespace uv

#endif
