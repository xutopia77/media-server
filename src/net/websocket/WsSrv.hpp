#ifndef WS_SRV_HPP
#define WS_SRV_HPP
#include "TimerInterf.hpp"
#include "WsFlvWriter.hpp"
#include "WsPub.hpp"
#include "WsSession.hpp"
#include "net/tcp/TcpSrv.hpp"

#include <memory>
#include <stdint.h>
#include <string>
#include <unordered_map>

namespace nsMedia {

// ws-flv pull server: standalone tcp + own websocket upgrade handshake,
// flv bytes tunnelled as binary frames, sessions cleaned up by ping/pong
class WsSrv : public TimerInterface, public WsSessionCallbackI
{
public:
    using Ptr = std::shared_ptr<WsSrv>;

    WsSrv(EnvironmentBase* env, uint16_t port);
    virtual ~WsSrv();

public:
    bool stop();

protected:
    virtual void on_timer() override;
    virtual void on_ws_request(WsSession* session_ptr, const std::string& uri) override;

private:
    void on_accept(std::weak_ptr<uv::TcpCon> conn_ptr);
    void on_conn_close(std::weak_ptr<uv::TcpCon> conn_ptr);
    void on_check_alive();
    void on_wr_close(std::string writer_id);
    // accepted uri forms (aligned with the httpflv paths):
    //   /flv_real/<app>/<stream>  live pull, same as http-flv /flv_real
    //   /<app>/<stream>           e.g. /live/<name>
    // the stream part may carry a trailing ".flv"
    bool parse_flv_uri(const std::string& uri, std::string& app, std::string& stream);

private:
    EnvironmentBase* m_env = nullptr;
    std::shared_ptr<TcpSrv> m_tcp_srv;
    std::unordered_map<std::string, WsSession::Ptr> m_session_map;
    std::unordered_map<std::string, WsFlvWriter::Ptr> m_wr_map;
};
}
#endif
