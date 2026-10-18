
#ifndef _TCP_CONNECTION_IMPL_HPP
#define _TCP_CONNECTION_IMPL_HPP

#include <memory>

#include <chrono>
#include <functional>
#include <atomic>
#include <string>

#include "EventLoop.hpp"
#include "ListBuffer.hpp"
#include "CycleBuffer.hpp"
#include "SocketAddr.hpp"
#include "SslCtx.hpp"
#include "TcpCon.hpp"

namespace uv {

// struct WriteInfo
// {
// 	static const int Disconnected = -1;
// 	int status;
// 	char* buf;
// 	unsigned long size;
// };

class TcpSrv;
class ConnectionWrapper;

using AfterWriteCallback = std::function<void(WriteInfo &)>;
using OnCloseCallback = std::function<void(std::string &)>;
using CloseCompleteCallback = std::function<void(std::string &)>;

class TcpConImpl : public TcpCon, public std::enable_shared_from_this<TcpConImpl> {
private:

public:
    SocketAddr m_peer_addr;
    TcpConImpl(EventLoop *loop, std::string &name, uv_tcp_t* client,
               SslCtxSession::SslRole _role=SslCtxSession::SslRole::None, std::shared_ptr<SslCtx> _ctx = nullptr,
               bool isConnected = true);

    static std::shared_ptr<TcpConImpl> New(EventLoop *loop, std::string &name, uv_tcp_t* client,
               SslCtxSession::SslRole _role=SslCtxSession::SslRole::None, std::shared_ptr<SslCtx> _ctx = nullptr,
               bool isConnected = true);
    virtual ~TcpConImpl();
private:
    std::shared_ptr<SslCtxSession> m_ssl_session = nullptr;
    std::function<void(std::weak_ptr<TcpCon>)> m_on_conn_new_cbk = nullptr;
    bool m_b_ssl = false;
    void on_ssl_con(){
        if(m_on_conn_new_cbk){
            m_on_conn_new_cbk(shared_from_this());
        }
    }
    void on_ssl_rd(const uint8_t * _buf, size_t _len){
        if(onMessageCallback_){
            onMessageCallback_(shared_from_this(), (char*)_buf, _len);
        }
    }
private:
    bool do_write(const char *buf, ssize_t size, AfterWriteCallback callback);
public:
    bool start_ssl();

    std::shared_ptr<TcpCon> get_conn() {
        return shared_from_this();
    }

    void onSocketClose() override;
    void close(std::function<void(std::string &)> callback) override;
    bool write(const char *buf, ssize_t size, AfterWriteCallback callback) override;
    void writeInLoop(const char *buf, ssize_t size, AfterWriteCallback callback) override;

    void setWrapper(std::shared_ptr<ConnectionWrapper> wrapper) override;
    std::shared_ptr<ConnectionWrapper> getWrapper() override;

    void set_msg_cbk(OnMessageCallback callback) override;
    void set_close_cbk(OnCloseCallback callback) override;
    // Stop all socket activity and close the underlying handle with a
    // callback that never touches this object, so the owner may be freed
    // immediately afterwards (legacy TcpClient destructor semantics).
    // Used by TcpCli::silent_destroy(); do not mix with the regular close().
    void detach();
    // True while a TcpConImpl close-completion chain is executing on this
    // thread (see CloseComplete). TcpCli::silent_destroy uses it to detect
    // that it runs inside such a chain and must not free the connection
    // synchronously.
    static bool close_chain_in_flight();
    void set_con_new_cbk(std::function<void(std::weak_ptr<TcpCon>)> _cbk){
        m_on_conn_new_cbk = _cbk;
    }
    // internal final cleanup hook, always fired once when connection closed,
    // no matter close() is triggered by peer disconnect or by business layer.
    void set_internal_close_cbk(std::function<void()> _cbk){
        m_internal_close_cbk_ = _cbk;
    }
    void setConnectStatus(bool status) override;
    bool isConnected() override;

    const std::string &Name() override;

    PacketBufferPtr getPacketBuffer() override;
    SocketAddr get_peer_addr() override{
        return m_peer_addr;
    }

private:
    void onMessage(const char *buf, ssize_t size);
    void CloseComplete();
    char *resizeData(size_t size);
    static void onMesageReceive(uv_stream_t *client, ssize_t nread, const uv_buf_t *buf);

private:
    std::string name_;
    bool connected_;
    bool m_b_closed = false;
    EventLoop *loop_;
    uv_tcp_t* handle_;
    std::string data_;
    PacketBufferPtr buffer_;
    std::weak_ptr<ConnectionWrapper> wrapper_;

    std::function<void(TcpConnectionPtr, const char *, ssize_t)> onMessageCallback_;
    OnCloseCallback onConnectCloseCallback_;
    CloseCompleteCallback closeCompleteCallback_ = nullptr;
    std::function<void()> m_internal_close_cbk_ = nullptr;
};

} // namespace uv
#endif
