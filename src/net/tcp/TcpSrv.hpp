#ifndef TCP_SERVER_HPP
#define TCP_SERVER_HPP
#include "EnvironmentBase.h"
#include "net/tcp/TcpSrv.hpp"
#include "logger.hpp"
#include <memory>
#include <string>
#include <stdint.h>
#include <cstdlib>
#include <functional>
namespace nsMedia {
class TcpSession;

using TcpServerAcceptCallback = std::function<void(std::weak_ptr<uv::TcpCon>)>;
using TcpServerCloseCallback = std::function<void(std::weak_ptr<uv::TcpCon>)>;

class TcpSrvCallbackI
{
public:
    virtual ~TcpSrvCallbackI() = default;
    virtual void on_accept(std::weak_ptr<uv::TcpCon>) = 0;
};

class TcpSrv : public std::enable_shared_from_this<TcpSrv>
{
public:
    TcpSrv(EnvironmentBase* _env,
        uint16_t local_port,
        TcpSrvCallbackI* callback):m_env(_env)
    {
        init_callbacks_from_interface(callback);
        init_tcp_srv(local_port);
    }

    TcpSrv(EnvironmentBase* _env,
        uint16_t local_port,
        TcpServerAcceptCallback accept_cb):m_env(_env)
        , accept_cb_(std::move(accept_cb))
    {
        init_tcp_srv(local_port);
    }

    void set_accept_callback(TcpServerAcceptCallback cb) {
        accept_cb_ = std::move(cb);
    }

    void set_close_callback(TcpServerCloseCallback cb) {
        close_cb_ = std::move(cb);
    }

    virtual ~TcpSrv()
    {
    }
    bool stop(){
        m_tcp_srv->close([](){
            LOG_I("tcp srv on close\n");
        });
        return true;
    }

private:
    void init_tcp_srv(uint16_t local_port) {
        uv::SocketAddr addr("0.0.0.0", local_port, uv::SocketAddr::Ipv4);
        m_tcp_srv = uv::TcpSrv::New(m_env->getCtx());
        m_tcp_srv->set_msg_cbk(std::bind(&TcpSrv::msgCbk, this, std::placeholders::_1,std::placeholders::_2, std::placeholders::_3));
        m_tcp_srv->set_new_con_cbk(std::bind(&TcpSrv::newCbk, this, std::placeholders::_1));
        m_tcp_srv->set_close_cbk(std::bind(&TcpSrv::closeCbk, this, std::placeholders::_1));
        m_tcp_srv->bindAndListen(addr);
    }

    void init_callbacks_from_interface(TcpSrvCallbackI* callback) {
        accept_cb_ = [callback](std::weak_ptr<uv::TcpCon> conn) {
            callback->on_accept(conn);
        };
    }

    void msgCbk(uv::TcpConnectionPtr,const char*,ssize_t){
        // server-level msg callback unused: messages are consumed per-connection
    }
    void newCbk(std::weak_ptr<uv::TcpCon> _conn){
        if (accept_cb_) {
            accept_cb_(_conn);
        }
    }
    void closeCbk(std::weak_ptr<uv::TcpCon> _conn){
        if (close_cb_) {
            close_cb_(_conn);
        }
    }

private:
    std::string get_password() const
    {
       return "test";
    }
private:
    EnvironmentBase* m_env = nullptr;
    std::shared_ptr<uv::TcpSrv> m_tcp_srv = nullptr;
    TcpServerAcceptCallback accept_cb_;
    TcpServerCloseCallback close_cb_;
};
}
#endif
