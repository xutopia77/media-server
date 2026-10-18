
#include <cstdio>
#include <memory>
#include <string>

#include "appKernel.h"

#ifndef WIN32
#include <netinet/in.h>
#include <sys/socket.h>
#endif

#include "include/TcpCli.hpp"
#include "SocketAddr.hpp"
#include "SslCtx.hpp"
#include "TcpCliImpl.hpp"
#include "TcpConImpl.hpp"
#include "uv.h"

namespace uv{
using namespace std;

TcpCli::TcpCli(EventLoop *loop, bool tcpNoDelay) {
    m_impl = std::make_shared<TcpCliImpl>(loop, nullptr, false, tcpNoDelay);
    m_impl->m_cli = this;
}

bool TcpCli::isTcpNoDelay() {
    return m_impl->isTcpNoDelay();
}

void TcpCli::setTcpNoDelay(bool isNoDelay) {
    return m_impl->setTcpNoDelay(isNoDelay);
}

void TcpCli::connect(SocketAddr &addr) {
    return m_impl->connect(addr);
}
void TcpCli::connect(SocketAddr &local_addr,SocketAddr &srv_addr) {
    return m_impl->connect(local_addr, srv_addr);
}

void TcpCli::onMessage(shared_ptr<TcpCon> connection, const char *buf, ssize_t size) {
    return m_impl->onMessage(connection, buf, size);
}
void TcpCli::close(std::function<void(TcpCli *)> callback) {
    return m_impl->close(callback);
}
bool TcpCli::write(const char *buf, unsigned int size, AfterWriteCallback callback) {
    return m_impl->write(buf, size);
}
void TcpCli::writeInLoop(const char *buf, unsigned int size, AfterWriteCallback callback) {
    return m_impl->writeInLoop(buf, size, callback);
}
void TcpCli::set_status_cbk(ConnectStatusCallback callback) {
    return m_impl->set_status_cbk(callback);
}

void TcpCli::set_msg_cbk(NewMessageCallback callback) {
    return m_impl->set_msg_cbk(callback);
}

void TcpCli::silent_destroy() {
    return m_impl->silent_destroy();
}

void TcpCliImpl::silent_destroy() {
    // Drop every callback first: no pending uv callback may reach the owner.
    connectCallback_ = nullptr;
    onMessageCallback_ = nullptr;
    if (m_con) {
        if (TcpConImpl::close_chain_in_flight()) {
            // A close-completion chain (quite possibly the one that led here)
            // is on the stack: the connection must outlive it. Hand the last
            // reference to the internal close hook, which fires after every
            // other touch of the connection object.
            auto *holder = new std::shared_ptr<TcpConImpl>(m_con);
            m_con->set_internal_close_cbk([holder]() { delete holder; });
            m_con->detach();
        }
        else {
            // Either the close chain already completed (nothing pending, safe
            // to release now) or data callbacks are active and any in-flight
            // stack frames keep the connection alive via shared_ptr.
            m_con->detach();
        }
        m_con = nullptr;
    }
    if (socket_ && !::uv_is_closing((uv_handle_t *)socket_)) {
        // A connect may still be in flight on this socket (owner destroyed
        // without any callback involvement). Neutralize it: the connect
        // callback ignores requests with a null data pointer. The small
        // connect request object is intentionally left for that callback.
        connect_->data = nullptr;
        socket_->data = nullptr;
        ::uv_close((uv_handle_t *)socket_, [](uv_handle_t *h) { delete h; });
        socket_ = nullptr;
    }
    else if (connect_) {
        // Connect already completed (success or failure): safe to free.
        delete connect_;
    }
    connect_ = nullptr;
}

EventLoop *TcpCli::Loop() {
    return m_impl->Loop();
}
PacketBufferPtr TcpCli::getCurrentBuf() {
    return m_impl->getCurrentBuf();
}

SslTcpCli::SslTcpCli(EventLoop *loop, bool tcpNoDelay) : TcpCli(loop, tcpNoDelay) {
    m_impl->m_b_ssl = true;
}

void SslTcpCli::connect(SocketAddr &addr) {
    m_impl->m_cli = this;
    return m_impl->connect(addr);
}

TcpCliImpl::TcpCliImpl(EventLoop *loop, std::shared_ptr<TcpCli> _cli, bool _b_ssl, bool tcpNoDelay) :
    loop_(loop),
    connect_(new uv_connect_t()),
    ipv(SocketAddr::Ipv4),
    tcpNoDelay_(tcpNoDelay),
    connectCallback_(nullptr),
    onMessageCallback_(nullptr),
    m_con(nullptr) {
    m_b_ssl = _b_ssl;
    connect_->data = static_cast<void *>(this);
}

TcpCliImpl::~TcpCliImpl() {
    delete connect_;
}

bool TcpCliImpl::isTcpNoDelay() {
    return tcpNoDelay_;
}

void TcpCliImpl::setTcpNoDelay(bool isNoDelay) {
    tcpNoDelay_ = isNoDelay;
}

void on_con_status(TcpConStatus _status ){

}


void TcpCliImpl::connect(SocketAddr &addr) {
    SocketAddr laddr;
    laddr.port = 0;
    return this->connect( laddr, addr);
}

void TcpCliImpl::connect(SocketAddr &local_addr, SocketAddr &srv_addr){
    if (m_b_ssl) {
        m_ssl_ctx = std::make_shared<SslCtx>();
        m_ssl_ctx->init_tls();
    }
    update();
    if(local_addr.port!=0){
        struct sockaddr_in la;
        uv_ip4_addr(local_addr.ip.c_str(), local_addr.port, &la);
        uv_tcp_bind(socket_, (const struct sockaddr*)&la, 0);
    }
    ipv = srv_addr.Ipv();
    int ire = ::uv_tcp_connect(connect_, socket_, srv_addr.Addr(), [](uv_connect_t *req, int status) {
        auto handle = static_cast<TcpCliImpl *>((req->data));
        if (!handle) {
            return; // request was neutralized by silent_destroy()
        }
        if (0 != status) {
            NET_LOG_E("connect failed %d", status);
            handle->onConnect(false);
            return;
        }
        handle->onConnect(true);
    });
    if(ire != 0){
        LOG_E("con err %d", ire );
    }
}

void TcpCliImpl::onConnect(bool success) {
    if (success) {
        SocketAddr addr_tmp;
        SocketAddr::AddrToStr(socket_, addr_tmp, ipv);
        string name  =addr_tmp.to_string();
        if(m_b_ssl){
            m_con = TcpConImpl::New(loop_, name, socket_, SslCtxSession::SslRole::Cli, m_ssl_ctx );
        }
        else {
            m_con = TcpConImpl::New(loop_, name, socket_); 
        }
        
        m_con->set_msg_cbk(std::bind(&TcpCliImpl::onMessage, this, std::placeholders::_1,
                                                  std::placeholders::_2, std::placeholders::_3));
        m_con->set_close_cbk(std::bind(&TcpCliImpl::onConnectClose, this, std::placeholders::_1));
        if(m_b_ssl){
            m_con->set_con_new_cbk([this](std::weak_ptr<TcpCon> _con){
                runConnectCallback(TcpConStatus::Success);
            });
            m_con->start_ssl();
        }
        else {
            runConnectCallback(TcpConStatus::Success);
        }
    }
    else {
        if (::uv_is_active((uv_handle_t *)socket_)) {
            ::uv_read_stop((uv_stream_t *)socket_);
        }
        if (::uv_is_closing((uv_handle_t *)socket_) == 0) {
            socket_->data = static_cast<void *>(this);
            ::uv_close((uv_handle_t *)socket_, [](uv_handle_t *handle) {
                auto client = static_cast<TcpCliImpl *>(handle->data);
                delete client->socket_;
                client->socket_ = nullptr;
                client->runConnectCallback(TcpConStatus::Error);
            });
        }
    }
}
void TcpCliImpl::onConnectClose(string &name) {
    if (m_con) {
        m_con->close(std::bind(&TcpCliImpl::onClose, this, std::placeholders::_1));
    }
}
void TcpCliImpl::onMessage(shared_ptr<TcpCon> connection, const char *buf, ssize_t size) {
    if (onMessageCallback_) onMessageCallback_(buf, size);
}

void TcpCliImpl::close(std::function<void(TcpCli *)> callback) {
    if (m_con) {
        m_con->close([this, callback](std::string &) {
            //onClose(name);
            if (callback) callback(this->m_cli);
        });
    }
    else if (callback) {
        callback(this->m_cli);
    }
}

bool TcpCliImpl::write(const char *buf, unsigned int size, AfterWriteCallback callback) {
    if (m_con) {
        return m_con->write(buf, size, callback);
    }
    else if (callback) {
        NET_LOG_W("try write a disconnect connection.");
        WriteInfo info = {WriteInfo::Disconnected, const_cast<char *>(buf), size};
        callback(info);
    }
    return false;
}

void TcpCliImpl::writeInLoop(const char *buf, unsigned int size, AfterWriteCallback callback) {
    if (m_con) {
        m_con->writeInLoop(buf, size, callback);
    }
    else if (callback) {
        NET_LOG_W("try write a disconnect connection.");
        WriteInfo info = {WriteInfo::Disconnected, const_cast<char *>(buf), size};
        callback(info);
    }
}

void TcpCliImpl::set_status_cbk(TcpCli::ConnectStatusCallback callback) {
    connectCallback_ = callback;
}

void TcpCliImpl::set_msg_cbk(NewMessageCallback callback) {
    onMessageCallback_ = callback;
}

EventLoop *TcpCliImpl::Loop() {
    return loop_;
}

PacketBufferPtr TcpCliImpl::getCurrentBuf() {
    if (m_con) return m_con->getPacketBuffer();
    return nullptr;
}

void TcpCliImpl::update() {
    socket_ = new uv_tcp_t();
    ::uv_tcp_init(loop_->handle(), socket_);
    if (tcpNoDelay_) ::uv_tcp_nodelay(socket_, 1);
}

void TcpCliImpl::runConnectCallback(TcpConStatus status) {
    // printf("=====%s:%d:%s\n",__FILE__,__LINE__,__FUNCTION__ );
    if (connectCallback_) connectCallback_(status);
    // else
    //  printf("===1==%s:%d:%s\n",__FILE__,__LINE__,__FUNCTION__ );;
}

void TcpCliImpl::onClose(std::string &name) {
    //connection_ = nullptr;
    NET_LOG_D("Close tcp client connection complete.");
    runConnectCallback(TcpConStatus::Close);
}
}