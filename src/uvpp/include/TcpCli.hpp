
#ifndef _TCP_CLI_HPP
#define _TCP_CLI_HPP

#include <functional>
#include <map>
#include <memory>
#include <string>

#include "TcpCon.hpp"
#include "SocketAddr.hpp"

namespace uv {
using NewMessageCallback = std::function<void(const char *, ssize_t)>;

class TcpCliImpl;

enum class TcpConStatus{
    Unknown,
    Success,
    Error,
    Close,
};

inline std::string tcp_con_get_status_str(TcpConStatus code){
    static std::map<TcpConStatus, std::string> con_status_map = {
        {TcpConStatus::Unknown, "unknown"},
        {TcpConStatus::Success, "success"},
        {TcpConStatus::Error, "error"},
        {TcpConStatus::Close, "close"}
    };
    if(con_status_map.find(code) == con_status_map.end() ){
        return con_status_map[TcpConStatus::Unknown];
    }
    return con_status_map[code];
}


class TcpCli : public std::enable_shared_from_this<TcpCli> {
protected:
    friend class TcpCliImpl;
    std::shared_ptr<TcpCliImpl> m_impl;

public:
    // enum ConnectStatus {
    //     OnConnectSuccess,
    //     OnConnectFail,
    //     OnConnectClose,
    // };
    using ConnectStatusCallback = std::function<void(TcpConStatus)>;

public:
    TcpCli(EventLoop *loop, bool tcpNoDelay = true);
    virtual ~TcpCli(){};

    virtual bool isTcpNoDelay();
    virtual void setTcpNoDelay(bool isNoDelay);
    EventLoop *Loop();
    PacketBufferPtr getCurrentBuf();
    virtual void writeInLoop(const char *buf, unsigned int size, AfterWriteCallback callback);
public:
    virtual void set_status_cbk(ConnectStatusCallback callback);
    virtual void set_msg_cbk(std::function<void(const char *_buf, ssize_t _len)> callback);
    virtual void connect(SocketAddr &addr);
    virtual void connect(SocketAddr &local_addr,SocketAddr &srv_addr);
    virtual void close(std::function<void(uv::TcpCli *)> callback);
    virtual bool write(const char *buf, unsigned int size, AfterWriteCallback callback = nullptr);
    // Tear down all uv activity synchronously and drop every callback so the
    // owner may be freed immediately, even from inside a uv callback. The
    // TcpCli itself must stay alive until this call returns; it is not
    // usable afterwards. Intended for owner destructors replacing close().
    virtual void silent_destroy();

protected:
    void onMessage(TcpConnectionPtr connection, const char *buf, ssize_t size);
};

using TcpClientPtr = std::shared_ptr<uv::TcpCli>;


class SslTcpCli : public TcpCli{
    private:

    public:
        SslTcpCli(EventLoop *loop, bool tcpNoDelay = true );
        virtual void connect(SocketAddr &addr);
};


} // namespace uv
#endif
