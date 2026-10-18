
#ifndef _TCP_SERVER_IMPL_HPP
#define _TCP_SERVER_IMPL_HPP

#include <functional>
#include <list>
#include <memory>
#include <set>
#include <map>
#include <string>

#include "SslCtx.hpp"
#include "TcpAcceptor.hpp"
#include "TcpConImpl.hpp"
#include "TcpCon.hpp"
#include "TimerWheel.hpp"
#include "TcpSrv.hpp"

namespace uv {

class TcpSrvImpl : public TcpSrv {
private:

    EventLoop *loop_;
    bool tcpNoDelay_;
    SocketAddr::IPV ipv_;
    std::string m_crt_file;
    std::string m_key_file;
    std::shared_ptr<TcpAcceptor> accetper_;
    std::map<std::string, std::shared_ptr<TcpConImpl> > connnections_;
    void onAccept(EventLoop *loop, uv_tcp_t* client);
    void onMessage(TcpConnectionPtr connection, const char *buf, ssize_t size);
    void addConnection(std::string &name, std::shared_ptr<TcpConImpl> connection) {
        connnections_.insert(std::pair<std::string, std::shared_ptr<TcpConImpl>>(std::move(name), connection));
    }
    void removeConnection(std::string &name) { connnections_.erase(name); }
    void handle_close();
    std::function<void()> m_on_close_cbk;
public:
    bool m_b_ssl = false;
    OnMessageCallback m_on_msg_cbk;
    OnConnectionStatusCallback m_on_conn_new_cbk = nullptr;
    OnConnectionStatusCallback m_on_conn_close_cbk;
    TimerWheel<ConnectionWrapper> timerWheel_;
    virtual void set_new_con_cbk(OnConnectionStatusCallback callback) override;
    virtual void set_close_cbk(OnConnectionStatusCallback callback) override;
    virtual void set_msg_cbk(OnMessageCallback callback) override;
    virtual void setTimeout(unsigned int seconds) override;
    virtual void close_con(const std::string &name) override;
    #if 1
    std::shared_ptr<SslCtx> m_ssl_ctx = nullptr;
    bool init_tls(std::string cert, std::string key, int verify_mode);
    #endif

    TcpSrvImpl(EventLoop *loop, bool tcpNoDelay,std::string _crt_file, std::string _key_file);
    ~TcpSrvImpl(){
        connnections_.clear();
    }
    bool bindAndListen(SocketAddr &addr) override;
    void close(DefaultCallback callback) override;
    TcpConnectionPtr getConnection(const std::string &name) override;

    void write(TcpConnectionPtr connection, const char *buf, unsigned int size,
               AfterWriteCallback callback = nullptr) override;
    void write(std::string &name, const char *buf, unsigned int size, AfterWriteCallback callback = nullptr) override;
    void writeInLoop(TcpConnectionPtr connection, const char *buf, unsigned int size, AfterWriteCallback callback) override;
    void writeInLoop(std::string &name, const char *buf, unsigned int size, AfterWriteCallback callback) override;
};

} // namespace uv

#endif
