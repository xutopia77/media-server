
#ifndef _TCP_CLI_IMPL_HPP
#define _TCP_CLI_IMPL_HPP

#include <functional>
#include <memory>

#include "SslCtx.hpp"
#include "TcpCon.hpp"
#include "SocketAddr.hpp"
#include "include/TcpCli.hpp"

namespace uv {
class TcpConImpl;
class TcpCliImpl {
private:
    std::shared_ptr<SslCtx> m_ssl_ctx = nullptr;

public:
    bool m_b_ssl = false;
    TcpCli *m_cli = nullptr;

    TcpCliImpl(EventLoop *loop, std::shared_ptr<TcpCli> _cli, bool _b_ssl = false, bool tcpNoDelay = true);
    virtual ~TcpCliImpl();

    bool isTcpNoDelay();
    void setTcpNoDelay(bool isNoDelay);
    void connect(SocketAddr &addr);
    void connect(SocketAddr &local_addr, SocketAddr &srv_addr);
    void close(std::function<void(uv::TcpCli *)> callback);

    bool write(const char *buf, unsigned int size, AfterWriteCallback callback = nullptr);
    void writeInLoop(const char *buf, unsigned int size, AfterWriteCallback callback);

    void set_status_cbk(TcpCli::ConnectStatusCallback callback);
    void set_msg_cbk(NewMessageCallback callback);

    // Tear down all uv activity synchronously and drop every callback so the
    // owner object can be freed immediately, even from inside a uv callback
    // (replicates the legacy TcpClient destructor semantics). Not reusable
    // after the call.
    void silent_destroy();

    EventLoop *Loop();
    PacketBufferPtr getCurrentBuf();

public:
    EventLoop *loop_;

    void onConnect(bool success);
    void onConnectClose(std::string &name);
    void onMessage(TcpConnectionPtr connection, const char *buf, ssize_t size);

private:
    uv_tcp_t* socket_;
    uv_connect_t *connect_;
    SocketAddr::IPV ipv;
    bool tcpNoDelay_;

    TcpCli::ConnectStatusCallback connectCallback_;
    NewMessageCallback onMessageCallback_;

    std::shared_ptr<TcpConImpl> m_con = nullptr;
    void update();
    void runConnectCallback(TcpConStatus success);
    void onClose(std::string &name);
};

} // namespace uv
#endif
