
#include "TcpCon.hpp"
#include "SslCtx.hpp"
#include "TcpConImpl.hpp"
#include "include/TcpSrv.hpp"
#include "include/Async.hpp"
#include "include/LogWriter.hpp"
#include "include/GlobalConfig.hpp"
#include "logger.hpp"
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>

using namespace std;
using namespace std::chrono;
namespace uv{


TcpCon::TcpCon(){
}

ConnectionWrapper::~ConnectionWrapper() {
    {
        auto connection = connection_.lock();
        if (connection) {
            connection->onSocketClose();
        }
    }
}

struct WriteReq {
    uv_write_t req;
    uv_buf_t buf;
    AfterWriteCallback callback;
};

struct WriteArgs {
    WriteArgs(shared_ptr<TcpConImpl> conn = nullptr, const char *buf = nullptr, ssize_t size = 0,
              AfterWriteCallback callback = nullptr) :
        connection(conn), buf(buf), size(size), callback(callback) {}
    shared_ptr<TcpConImpl> connection;
    const char *buf;
    ssize_t size;
    AfterWriteCallback callback;
};


TcpConImpl::~TcpConImpl() {
}

TcpConImpl::TcpConImpl(EventLoop *loop, std::string &name, uv_tcp_t* client,
                       SslCtxSession::SslRole _role, std::shared_ptr<SslCtx> _ctx, bool isConnected) :
    name_(name),
    connected_(isConnected),
    loop_(loop),
    handle_(client),
    buffer_(nullptr),
    onMessageCallback_(nullptr),
    onConnectCloseCallback_(nullptr){
    if( _role != SslCtxSession::SslRole::None ){
        m_ssl_session = std::make_shared<SslCtxSession>();
        m_ssl_session->m_role = _role;
        m_ssl_session->m_ssl_ctx = _ctx;
        m_b_ssl = true;
    }
    else {
        m_b_ssl = false;
    }
    handle_->data = static_cast<void *>(this);
    if(m_ssl_session) {
        m_ssl_session->set_send_cbk(
            std::bind(&TcpConImpl::do_write, this, std::placeholders::_1, std::placeholders::_2, placeholders::_3));
        m_ssl_session->set_on_conn_cbk(std::bind(&TcpConImpl::on_ssl_con, this));
        m_ssl_session->set_on_rd_cbk(std::bind(&TcpConImpl::on_ssl_rd, this, std::placeholders::_1, std::placeholders::_2));
    }

    ::uv_read_start((uv_stream_t *)handle_,
                    [](uv_handle_t *handle, size_t suggested_size, uv_buf_t *buf) {
                        auto conn = static_cast<TcpConImpl *>(handle->data);
                        buf->base = conn->resizeData(suggested_size);
#if _MSC_VER
                        buf->len = (ULONG)suggested_size;
#else
                        buf->len = suggested_size;
#endif
                    },
                    &TcpConImpl::onMesageReceive);
    if (GlobalConfig::BufferModeStatus == GlobalConfig::ListBuffer) {
        buffer_ = std::make_shared<ListBuffer>();
    }
    else if (GlobalConfig::BufferModeStatus == GlobalConfig::CycleBuffer) {
        buffer_ = std::make_shared<CycleBuffer>();
    }
}

std::shared_ptr<TcpConImpl> TcpConImpl::New(EventLoop *loop, std::string &name, uv_tcp_t* client,
                                            SslCtxSession::SslRole _role, std::shared_ptr<SslCtx> _ctx,
                                            bool isConnected) {
    auto con = std::make_shared<TcpConImpl>(loop, name, client, _role, _ctx, isConnected);
    return con;
}

bool TcpConImpl::start_ssl(){
    if(!m_ssl_session){
        return false;
    }
    bool bRe = m_ssl_session->init();
    if(!bRe){
        return false;
    }
    if(m_ssl_session->m_role == SslCtxSession::SslRole::Cli){
        m_ssl_session->do_handshake();
    }
    return true;
}

void TcpConImpl::onMessage(const char *_buf, ssize_t _len) {
    if(m_b_ssl){
        m_ssl_session->on_data((uint8_t*)_buf, _len);
    }
    else {
        if (onMessageCallback_) onMessageCallback_(shared_from_this(), _buf, _len);
    }
}

void TcpConImpl::onSocketClose() {
    if (onConnectCloseCallback_) onConnectCloseCallback_(name_);
}

void TcpConImpl::close(std::function<void(std::string &)> callback) {
    // close once only: keep the first completion callback untouched,
    // a second close (e.g. business layer) must not override it.
    if (m_b_closed) {
        return;
    }
    m_b_closed = true;

    onMessageCallback_ = nullptr;
    onConnectCloseCallback_ = nullptr;
    closeCompleteCallback_ = callback;

    if(m_ssl_session){
        if(m_ssl_session->m_role == SslCtxSession::SslRole::Srv){
            m_ssl_session->uv__tls_close();
        }
        else {
            m_ssl_session->tls_engine_stop();
        }
    }
    
    if (!handle_) {
        CloseComplete();
        return;
    }

    if (::uv_is_active((uv_handle_t *)handle_)) {
        ::uv_read_stop((uv_stream_t *)handle_);
    }
    if (::uv_is_closing((uv_handle_t *)handle_) == 0) {
        ::uv_close((uv_handle_t *)handle_, [](uv_handle_t *handle) {
            auto connection = static_cast<TcpConImpl *>(handle->data);
            delete connection->handle_;
            connection->handle_ = nullptr;
            connection->CloseComplete();
        });
    }
    else {
        CloseComplete();
    }
}

bool TcpConImpl::do_write(const char *buf, ssize_t size, AfterWriteCallback callback) {
    int rst;
    if (connected_) {
        WriteReq *req = new WriteReq;
        char* send_buf = new char[size]();
        memcpy(send_buf, buf, size);
        req->buf = uv_buf_init(const_cast<char *>(send_buf), static_cast<unsigned int>(size));
        req->callback = callback;
        rst = ::uv_write((uv_write_t *)req, (uv_stream_t *)handle_, &req->buf, 1, [](uv_write_t *req, int status) {
            WriteReq *wr = (WriteReq *)req;
            if (nullptr != wr->callback) {
                struct WriteInfo info;
                info.buf = const_cast<char *>(wr->buf.base);
                info.size = wr->buf.len;
                info.status = status;
                wr->callback(info);
            }
            delete [] wr->buf.base;
            delete wr;
        });
        if (0 != rst) {
            if (rst == -9) {
                NET_LOG_D("connection reset by peer (UV_ECONNRESET)");
            } else {
                NET_LOG_E("write data error:%d", rst);
            }
            if (nullptr != callback) {
                struct WriteInfo info = {rst, const_cast<char *>(buf), static_cast<unsigned long>(size)};
                callback(info);
            }
            delete req;
        }
    }
    else {
        NET_LOG_W("try write a disconnect connection.");
        rst = -1;
        if (nullptr != callback) {
            struct WriteInfo info = {WriteInfo::Disconnected, const_cast<char *>(buf),
                                     static_cast<unsigned long>(size)};
            callback(info);
        }
    }
    return rst==0?true:false;
}

bool TcpConImpl::write(const char *_buf, ssize_t _len, AfterWriteCallback callback){
    if(m_b_ssl){
        return m_ssl_session->uv_tls_write((uint8_t*)_buf, _len);
    }
    else {
        return do_write(_buf, _len, callback);
    }
}

void TcpConImpl::writeInLoop(const char* buf, ssize_t size, AfterWriteCallback callback)
{
    std::weak_ptr<TcpConImpl> conn = shared_from_this();
    loop_->runInThisLoop(
        [conn,buf,size, callback]()
    {
        std::shared_ptr<TcpConImpl> ptr = conn.lock();
        if (ptr != nullptr)
        {
            ptr->write(buf, size, callback);
        }
        else
        {
            struct WriteInfo info = { WriteInfo::Disconnected,const_cast<char*>(buf),static_cast<unsigned long>(size) };
            callback(info);
        }
    });
}


void TcpConImpl::setWrapper(ConnectionWrapperPtr wrapper)
{
    wrapper_ = wrapper;
}

std::shared_ptr<ConnectionWrapper> TcpConImpl::getWrapper()
{
    return wrapper_.lock();
}

void  TcpConImpl::onMesageReceive(uv_stream_t* client, ssize_t nread, const uv_buf_t* buf)
{
    auto connection = static_cast<TcpConImpl*>(client->data);
    if(connection->m_b_ssl){
        NET_LOG_T("session %s recv %d\n", connection->Name().c_str(), nread);
    }
    
    if (nread > 0)
    {
        connection->onMessage(buf->base, nread);
    }
    else if (nread < 0)
    {
        connection->setConnectStatus(false);

        if (nread != UV_EOF)
        {
            // peer reset / io error: expected on abnormal client disconnect
            NET_LOG_W("connection %s closed, %s", connection->Name().c_str(), uv_err_name((int)nread));
            connection->onSocketClose();
            return;
        }

        // normal close from peer, not an error
        NET_LOG_I("connection %s closed by peer (EOF)", connection->Name().c_str());
        uv_shutdown_t* sreq = new uv_shutdown_t;
        sreq->data = static_cast<void*>(connection);
        ::uv_shutdown(sreq, (uv_stream_t*)client,
            [](uv_shutdown_t* req, int status)
        {
            auto connection = static_cast<TcpConImpl*>(req->data);
            connection->onSocketClose();
            delete req;
        });
    }
    else
    {
        /* Everything OK, but nothing read. */
    }

}

void TcpConImpl::set_msg_cbk(OnMessageCallback callback) {
    onMessageCallback_ = callback;
}
void TcpConImpl::set_close_cbk(OnCloseCallback callback) {
    onConnectCloseCallback_ = callback;
}

namespace {
// Depth of TcpConImpl::CloseComplete chains executing on this thread.
thread_local int s_close_chain_depth = 0;
} // namespace

bool TcpConImpl::close_chain_in_flight() {
    return s_close_chain_depth > 0;
}

void TcpConImpl::detach() {
    // No pending uv callback may reach this object after detach returns.
    onMessageCallback_ = nullptr;
    onConnectCloseCallback_ = nullptr;
    closeCompleteCallback_ = nullptr;
    m_internal_close_cbk_ = nullptr;
    if (!handle_) {
        return;
    }
    if (::uv_is_active((uv_handle_t *)handle_)) {
        ::uv_read_stop((uv_stream_t *)handle_);
    }
    handle_->data = nullptr;
    // Touch-free close: the handle memory is owned by this object, but the
    // object may already be gone when the completion fires, so only the
    // handle itself is freed here.
    ::uv_close((uv_handle_t *)handle_, [](uv_handle_t *h) { delete h; });
    handle_ = nullptr;
}

void TcpConImpl::CloseComplete() {
    ++s_close_chain_depth;
    if (closeCompleteCallback_) {
        closeCompleteCallback_(name_);
    }
    // must be the very last touch of `this`: the internal callback releases
    // the last reference (connection map) and may destroy this object.
    if (m_internal_close_cbk_) {
        m_internal_close_cbk_();
    }
    --s_close_chain_depth;
}
void TcpConImpl::setConnectStatus(bool status) {
    connected_ = status;
}
bool TcpConImpl::isConnected() {
    return connected_;
}
const std::string &TcpConImpl::Name() {
    return name_;
}
char *TcpConImpl::resizeData(size_t size) {
    data_.resize(size);
    return const_cast<char *>(data_.c_str());
}
PacketBufferPtr TcpConImpl::getPacketBuffer() {
    return buffer_;
}
}
