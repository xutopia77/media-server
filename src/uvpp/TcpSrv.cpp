#include <functional>
#include <memory>
#include <string>

#include "include/TcpSrv.hpp"
#include "SocketAddr.hpp"
#include "SslCtx.hpp"
#include "include/LogWriter.hpp"
#include "TcpConImpl.hpp"
#include "TcpSrvImpl.hpp"

using namespace std;
namespace uv{

shared_ptr<TcpCon> TcpSrvImpl::getConnection(const string &name) {
    auto rst = connnections_.find(name);
    if (rst == connnections_.end()) {
        LOG_D("not find con[%s]", name.c_str());
        return nullptr;
    }
    return rst->second->get_conn();
}

void TcpSrvImpl::set_new_con_cbk(OnConnectionStatusCallback callback) {
    this->m_on_conn_new_cbk = callback;
}

void TcpSrvImpl::set_close_cbk(OnConnectionStatusCallback callback) {
    m_on_conn_close_cbk = callback;
}

void TcpSrvImpl::set_msg_cbk(OnMessageCallback callback) {
    m_on_msg_cbk = callback;
}

void TcpSrvImpl::setTimeout(unsigned int seconds) {
    timerWheel_.setTimeout(seconds);
}

void TcpSrvImpl::write(shared_ptr<TcpCon> connection, const char *buf, unsigned int size,
                       AfterWriteCallback callback) {
    if (nullptr != connection) {
        connection->write(buf, size, callback);
    }
    else if (callback) {
        WriteInfo info = {WriteInfo::Disconnected, const_cast<char *>(buf), size};
        callback(info);
    }
}

void TcpSrvImpl::write(string &name, const char *buf, unsigned int size, AfterWriteCallback callback) {
    auto connection = getConnection(name);
    write(connection, buf, size, callback);
}

void TcpSrvImpl::writeInLoop(shared_ptr<TcpCon> connection, const char *buf, unsigned int size,
                             AfterWriteCallback callback) {
    if (nullptr != connection) {
        connection->writeInLoop(buf, size, callback);
    }
    else if (callback) {
        NET_LOG_W("try write a disconnect connection.");
        WriteInfo info = {WriteInfo::Disconnected, const_cast<char *>(buf), size};
        callback(info);
    }
}

void TcpSrvImpl::writeInLoop(string &name, const char *buf, unsigned int size, AfterWriteCallback callback) {
    auto connection = getConnection(name);
    writeInLoop(connection, buf, size, callback);
}

void TcpSrvImpl::handle_close(){
            for (auto &connection : connnections_) {
                auto con = connection.second;
                if (con) {
                    con->onSocketClose();
                }
            }
            // do NOT clear the map here: each connection removes itself in its
            // close-complete callback; clearing now would destroy TcpConImpl
            // while its uv_close is still pending (use-after-free).
            if (m_on_close_cbk) {
                m_on_close_cbk();
            }
}

void TcpSrvImpl::close(std::function<void()> callback) {
    m_on_close_cbk = callback;

if (accetper_)
        accetper_->close(std::bind(&TcpSrvImpl::handle_close, this));






    // if (accetper_)
    //     accetper_->close([this, callback]() {
    // LOG_I("=====================%d", connnections_.size());
    //         for (auto &connection : connnections_) {
    //             auto con = connection.second;
    //             if (con) {
    //                 con->onSocketClose();
    //             }
    //         }
    //         if (callback) {
    //             callback();
    //         }
    //     });
    timerWheel_.clsoe();
}

bool TcpSrvImpl::bindAndListen(SocketAddr& addr){
    if(m_b_ssl){
        if(!init_tls(m_crt_file, m_key_file, 0)){
            return false;
        }
    }
    ipv_ = addr.Ipv();
    accetper_ = std::make_shared<TcpAcceptor>(loop_, tcpNoDelay_);
    auto rst = accetper_->bind(addr);
    if (true != rst){
        return rst;
    }
	accetper_->setNewConnectionCallback(std::bind(&TcpSrvImpl::onAccept, this, std::placeholders::_1, std::placeholders::_2));
    timerWheel_.start();
    return accetper_->listen();
}

TcpSrvImpl::TcpSrvImpl(EventLoop* loop, bool tcpNoDelay, std::string _crt_file, std::string _key_file )
    :loop_(loop),
    tcpNoDelay_(tcpNoDelay),
    accetper_(nullptr),
    m_on_msg_cbk(nullptr),
    m_on_conn_new_cbk(nullptr),
    m_on_conn_close_cbk(nullptr),
    timerWheel_(loop){
    m_crt_file  = _crt_file;
    m_key_file  = _key_file;
    m_ssl_ctx = std::make_shared<SslCtx>();
}

bool TcpSrvImpl::init_tls(std::string cert, std::string key, int verify_mode){
    if(cert.empty() || key.empty() ){
        return false;
    }
    m_b_ssl = true;
    return m_ssl_ctx->init_tls(cert, key, verify_mode);
}

void TcpSrvImpl::onMessage(TcpConnectionPtr connection, const char *buf, ssize_t size) {
    if (m_on_msg_cbk) m_on_msg_cbk(connection, buf, size);
    if (timerWheel_.getTimeout() > 0) { timerWheel_.insert(connection->getWrapper()); }
}

void TcpSrvImpl::onAccept(EventLoop *loop, uv_tcp_t* client) {
    
    SocketAddr peer_addr;
    SocketAddr::AddrToStr(client, peer_addr, ipv_);
    string key = peer_addr.to_string();

    NET_LOG_T("new connect%s%s\n", m_b_ssl?" in ssl " : "", key.c_str());
    shared_ptr<TcpConImpl> connection = nullptr;
    if (!m_b_ssl) {
        connection = TcpConImpl::New(loop, key, client);
    }
    else {
        connection = TcpConImpl::New(loop, key, client, SslCtxSession::SslRole::Srv, m_ssl_ctx);
    }

    if (connection) {
        connection->m_peer_addr = peer_addr;
        connection->set_msg_cbk(
            std::bind(&TcpSrvImpl::onMessage, this, placeholders::_1, placeholders::_2, placeholders::_3));
        connection->set_close_cbk(std::bind(&TcpSrvImpl::close_con, this, placeholders::_1));
        // final cleanup on any close path: notify business layer and remove from connection map.
        // capture key by value before addConnection (which moves it).
        connection->set_internal_close_cbk([this, key]() mutable {
            auto connection = getConnection(key);
            if (nullptr != connection) {
                if (m_on_conn_close_cbk) {
                    m_on_conn_close_cbk(connection);
                }
                removeConnection(key);
            }
        });
        addConnection(key, connection);
        if (timerWheel_.getTimeout() > 0) {
            auto wrapper = std::make_shared<ConnectionWrapper>(connection);
            connection->setWrapper(wrapper);
            timerWheel_.insert(wrapper);
        }
        if (m_b_ssl) {
            connection->set_con_new_cbk(m_on_conn_new_cbk);
            connection->start_ssl();
        }
        else {
            if (m_on_conn_new_cbk) m_on_conn_new_cbk(connection->get_conn());
        }
    }
    else {
        NET_LOG_E(std::string("create connection fail. :" + key).c_str());
    }
}

void TcpSrvImpl::close_con(const string &name) {
    auto connection = getConnection(name);
    if (nullptr != connection) {
        // final notify + removeConnection are done by the internal close cbk
        connection->close(nullptr);
    }
}

#ifdef _SUP_SSL_

// void SslTcpServer::SetBufferMode(GlobalConfig::BufferMode mode){
//     return TcpSrvImpl::SetBufferMode(mode);
// }

// SslTcpServer::SslTcpServer(std::string _crt_file, std::string _key_file, EventLoop* loop, bool tcpNoDelay)
// :TcpSrv(loop, tcpNoDelay){
//     m_crt_file  = _crt_file;
//     m_key_file  = _key_file;
// }

// bool SslTcpServer::bindAndListen(SocketAddr &addr) {
//     if(!m_impl->init_tls(m_crt_file, m_key_file, 0)){
//         return false;
//     }
//     return m_impl->bindAndListen(addr);
// }
#endif

std::shared_ptr<TcpSrv> TcpSrv::New(EventLoop *loop, bool tcpNoDelay) {
    auto p = make_shared<TcpSrvImpl>(loop, tcpNoDelay, "", "");
    p->m_b_ssl = false;
    return p;
}
std::shared_ptr<TcpSrv> TcpSrv::New(std::string _crt_file, std::string _key_file,EventLoop *loop, bool tcpNoDelay) {
    auto p = make_shared<TcpSrvImpl>(loop, tcpNoDelay, _crt_file, _key_file);
    p->m_b_ssl = true;
    return p;
}
}


