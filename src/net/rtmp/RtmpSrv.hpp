#ifndef RTMP_SERVER_HPP
#define RTMP_SERVER_HPP
#include "RtmpServerSession.hpp"
#include "RtmpPub.hpp"
#include "net/tcp/TcpSrv.hpp"
#include "logger.hpp"
#include "TimerInterf.hpp"
#include <unordered_map>
#include <ctime>
#include <chrono>
#include <functional>
#include "EnvironmentBase.h"
namespace nsMedia {
namespace nsRtmp {

using RtmpServerAcceptCallback = std::function<void(std::weak_ptr<uv::TcpCon>)>;

class RtmpSrv : public RtmpServerCallbackI, public TimerInterface {
public:
    bool stop();
    RtmpSrv(EnvironmentBase *_env, uint16_t port);
    RtmpSrv(EnvironmentBase *_env, uint16_t port, RtmpServerAcceptCallback accept_cb);
    virtual ~RtmpSrv();

public:
    virtual void on_timer() override;

protected:
    virtual void on_close(std::string session_key) override;

private:
    void on_accept(std::weak_ptr<uv::TcpCon> conn);
    void on_conn_close(std::weak_ptr<uv::TcpCon> conn);

private:
    void on_check_alive();

private:
    std::shared_ptr<TcpSrv> server_;
    std::unordered_map<std::string, std::shared_ptr<RtmpServerSession>> session_ptr_map_;
};
}}
#endif //RTMP_SERVER_HPP
