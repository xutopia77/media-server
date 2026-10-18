
#ifndef UV_TCP_SERVER_HPP
#define UV_TCP_SERVER_HPP

#include <functional>
#include <memory>
#include <set>
#include <map>
#include "TcpAcceptor.hpp"
#include "SslCtx.hpp"
#include "TcpCon.hpp"

namespace uv {

using OnConnectionStatusCallback = std::function<void(std::weak_ptr<TcpCon>)>;


//no thread safe.
class TcpSrv {
private:
    // TcpSrv(EventLoop *loop, bool tcpNoDelay = true);
protected:
    TcpSrv(){}
public:
    virtual void set_close_cbk(OnConnectionStatusCallback callback) =0 ;
    virtual void set_msg_cbk(std::function<void(TcpConnectionPtr _con, const char * _buf, ssize_t _len)> callback) =0;
    virtual void set_new_con_cbk(OnConnectionStatusCallback callback) =0 ;
    virtual bool bindAndListen(SocketAddr &addr) =0;
    virtual void write(TcpConnectionPtr connection, const char *buf, unsigned int size,
               AfterWriteCallback callback = nullptr) =0;
    virtual void close_con(const std::string &name) =0;
    virtual void close(std::function<void()> callback) =0;
public:
    virtual ~TcpSrv(){};
    static std::shared_ptr<TcpSrv> New(EventLoop *loop, bool tcpNoDelay = true);
    static std::shared_ptr<TcpSrv> New(std::string _crt_file, std::string _key_file, EventLoop *loop, bool tcpNoDelay = true);
    static void SetBufferMode(uv::GlobalConfig::BufferMode mode){
        GlobalConfig::BufferModeStatus = mode;
    }
    virtual TcpConnectionPtr getConnection(const std::string &name) =0;
    virtual void setTimeout(unsigned int seconds) =0;
    virtual void write(std::string &name, const char *buf, unsigned int size, AfterWriteCallback callback = nullptr) =0;
    virtual void writeInLoop(TcpConnectionPtr connection, const char *buf, unsigned int size, AfterWriteCallback callback) =0;
    virtual void writeInLoop(std::string &name, const char *buf, unsigned int size, AfterWriteCallback callback) =0;
};

// class SslTcpServer : public TcpSrv {
// private:
//     std::string m_crt_file;
//     std::string m_key_file;

// public:
//     SslTcpServer(std::string _crt_file, std::string _key_file, EventLoop *loop, bool tcpNoDelay = true);
//     virtual ~SslTcpServer(){};
//     static void SetBufferMode(uv::GlobalConfig::BufferMode mode);
//     virtual bool bindAndListen(SocketAddr &addr);
// };

} // namespace uv
#endif
