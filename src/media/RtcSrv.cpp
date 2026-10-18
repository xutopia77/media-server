#include "RtcSrv.h"
#include "Udp.hpp"
#include "StunPkt.hpp"
#include "RtcSession.hpp"
#include "webrtc_session_manager.hpp"
namespace nsMedia {
    using namespace nsMedia_stun;

void RtcSrv::on_write(size_t sent_size, uv::SocketAddr& address) {
}

void RtcSrv::on_read(uv::SocketAddr& _addr, const char* _buf, size_t _len) {
    auto& address = _addr;
    auto& data = _buf;
    auto& data_size = _len;

    std::string peerid = address.toStr();
    auto session = m_sessionMgr.get_by_peer(peerid);
    if (session) {
        session->on_recv_packet((const uint8_t*)data, data_size, address);
        return;
    }

    if(StunPkt::is_stun((const uint8_t*)data, data_size)) {
        StunPkt* packet = nullptr;
        LOG_I("receive first stun packet...");
        try{
            packet = StunPkt::parse((const uint8_t*)data, data_size);

            std::string username = packet->user_name;
            size_t pos = username.find(":");
            if (pos != username.npos) {
                username = username.substr(0, pos);
            }
            session = m_sessionMgr.get_by_ufrag(username);
            if (!session) {
                LOG_E("fail to find session by username(%s)", username.c_str());
                SAFE_DELETE(packet);
                return;
            }
            LOG_I("bind session, username:%s, remote address:%s",
                    username.c_str(), peerid.c_str());
            // Registers the peer routing entry (and retires a stale one on
            // address drift) so subsequent packets skip the ufrag lookup.
            session->bind_peer_address(peerid);

            // First packet goes through the unified entry as well.
            session->on_recv_packet((const uint8_t*)data, data_size, address);
        }
        catch(const std::exception& e) {
            LOG_E("handle stun exception:%s", e.what());
        }
        SAFE_DELETE(packet);
        return;
    }
    LOG_W("fail to find session to handle packet, data len:%lu, remote address:%s",
        data_size, address.toStr().c_str());
}

bool RtcSrv::stop(){
    m_udp->close([](){
        LOG_I("stream srv on stoped");
    });
    return true;
}
RtcSrv::RtcSrv(EnvironmentBase* _env,
    const std::string& candidate_ip, uint16_t port){
    if (!m_udp) {
        m_sessionMgr.set_candidate(candidate_ip, port);
        LOG_I("rtc stream srv candidate_ip:%s, port:%d", candidate_ip.c_str(), port);
        m_udp = std::make_shared<uv::Udp>(_env->getCtx());
        uv::SocketAddr addr4(candidate_ip, port);
        m_udp->bindAndRead(addr4);
        m_udp->set_msg_cbk(std::bind(&RtcSrv::on_read, this, std::placeholders::_1, std::placeholders::_2,
                                     std::placeholders::_3));
    }

}
}
