#ifndef RTC_SRV_H
#define RTC_SRV_H

#include "EnvironmentBase.h"
#include "webrtc_session_manager.hpp"
#include <map>
#include <memory>
namespace nsMedia {

// UDP transport for the webrtc media plane: one shared socket that parses
// STUN from unknown peers, binds the peer to its session in the session
// manager and dispatches every packet to that session. Room state lives in
// RoomSrv; the send path and the session registry are handed over at
// assembly time, keeping the two sides decoupled.
class RtcSrv {
public:
    using Ptr = std::shared_ptr<RtcSrv>;
    RtcSrv(EnvironmentBase *_env, const std::string &candidate_ip, uint16_t port);
    ~RtcSrv(){};
    // Registry of live rtc sessions; sessions look up and register here.
    RtcSessionMgr& sessions() { return m_sessionMgr; }
    std::shared_ptr<uv::Udp> m_udp;
    virtual void on_write(size_t sent_size, uv::SocketAddr &address);
    virtual void on_read(uv::SocketAddr &_addr, const char *_buf, size_t _len);
    bool stop();

private:
    RtcSessionMgr m_sessionMgr;
};
}
#endif
