#include "include/TcpAcceptor.hpp"
#include "include/LogWriter.hpp"
#include "uv.h"

using namespace std;
namespace uv {
TcpAcceptor::TcpAcceptor(EventLoop *loop, bool tcpNoDelay) :
    listened_(false), tcpNoDelay_(tcpNoDelay), loop_(loop), callback_(nullptr), onCloseCompletCallback_(nullptr), server_(nullptr) {
    server_ = new uv_tcp_t();
    ::uv_tcp_init(loop_->handle(), server_);
    LOG_T("tcp srv %p\n", server_);
    if (tcpNoDelay_) ::uv_tcp_nodelay(server_, 1);
    server_->data = (void *)this;
}

TcpAcceptor::~TcpAcceptor() {
}

EventLoop *TcpAcceptor::Loop() {
    return loop_;
}

void TcpAcceptor::onNewConnect(uv_tcp_t* client) {
    if (nullptr != callback_) {
        callback_(loop_, client);
    }
}

void TcpAcceptor::onCloseComplete() {
    if (onCloseCompletCallback_) onCloseCompletCallback_();
}

bool TcpAcceptor::bind(SocketAddr &addr) {
    m_addr = addr;
    int iRe = ::uv_tcp_bind(server_, addr.Addr(), 0);
    return iRe == 0 ? true : false;
}

bool TcpAcceptor::listen() {
    auto rst = ::uv_listen((uv_stream_t *)server_, 128, [](uv_stream_t *server, int status) {
        if (status < 0) {
            NET_LOG_E("New connection error :%s", EventLoop::GetErrorMessage(status));
            return;
        }
        TcpAcceptor *accept = static_cast<TcpAcceptor *>(server->data);
        uv_tcp_t* client = new uv_tcp_t();
        ::uv_tcp_init(accept->Loop()->handle(), client);
        if (accept->isTcpNoDelay()) ::uv_tcp_nodelay(client, 1);

        if (0 == ::uv_accept(server, (uv_stream_t *)client)) {
            accept->onNewConnect(client);
        }
        else {
            ::uv_close((uv_handle_t *)client, [](uv_handle_t *handle) {
                delete handle;
            });
        }
    });
    if (rst == 0) {
        listened_ = true;
    }
    if (rst) {
        LOG_I("listen err:ip:%s,%d,%s", m_addr.to_string().c_str(), rst, uv_strerror(rst));
    }
    return rst == 0 ? true : false;
}

bool TcpAcceptor::isListen() {
    return listened_;
}

void TcpAcceptor::close(std::function<void()> callback) {
    onCloseCompletCallback_ = callback;
    if (::uv_is_active((uv_handle_t *)server_)) {
        ::uv_read_stop((uv_stream_t *)server_);
    }
    if (::uv_is_closing((uv_handle_t *)server_) == 0) {
        ::uv_close((uv_handle_t *)server_, [](uv_handle_t *handle) {
            auto accept = static_cast<TcpAcceptor *>(handle->data);
            accept->server_ = nullptr;
            accept->onCloseComplete();
        });
    }
    else {
        LOG_I("what closing??");
        onCloseComplete();
    }
}

bool TcpAcceptor::isTcpNoDelay() {
    return tcpNoDelay_;
}

void TcpAcceptor::setNewConnectionCallback(NewConnectionCallback callback) {
    callback_ = callback;
}
} // namespace uv
