
#ifndef GBMEDIA_H
#define GBMEDIA_H
#include "EnvironmentBase.h"
#include "RtpReceiver.h"
#include "RtpSender.h"
#include "SocketAddr.hpp"
#include "net/tcp/TcpCli.hpp"
#include "net/tcp/TcpSrv.hpp"
#include "Udp.hpp"
#include "av.hpp"
#include "logger.hpp"
#include "MediaPkt.hpp"
#include "mpegts/PsMux.h"
#include "sip/SipProxy.h"
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace nsMedia {
/*
v=0
o=34020000001320000001 0 0 IN IP4 192.168.3.82
s=Play
c=IN IP4 192.168.3.82
t=0 0
m=video 9000 TCP/RTP/AVP 96
a=recvonly
a=rtpmap:96 PS/90000
y=0200007585
*/

class GbCli;

class GbMediaSender {
private:
    EnvironmentBase *m_env = nullptr;
    std::shared_ptr<uv::Udp> m_udp = nullptr;
    std::shared_ptr<uv::TcpCli> m_tcp;
    std::shared_ptr<RtpSender> m_rtp_sender_video = nullptr;
    std::shared_ptr<RtpSender> m_rtp_sender_audio = nullptr;
    std::shared_ptr<nsSip::SipSdp> m_sdp;
    std::string m_rtp_ssrc;
    void send_rtp_pkt(const std::string &publisher_id, RtpPkt *_pkt);
    std::list<MediaPkt::Ptr> m_ps_pkt_lst;
    void handle_ps_Pkt(const char* _buf, size_t _len);
    PsMux::Ptr psmux;
private:
    uv::SocketAddr m_peer_addr;
    std::string m_invite_type = "";
    uint16_t m_rtp_type = 0;

public:
    GbCli* m_gb_cli = nullptr;
    std::string m_filename;
    GbMediaSender(EnvironmentBase *_env);
    void handle_media_pkt(MediaPkt::Ptr _pkt);
    void handle_invite(const nsSip::SipInviteReq &_req, nsSip::SipInviteResp &_resp);
};

class GbMediaReceiver {
private:
    EnvironmentBase *m_env;
    std::shared_ptr<uv::Udp> m_udp;
    std::shared_ptr<uv::TcpSrv> m_tcp_srv;
    // std::shared_ptr<GbRtpReceiver> m_rtp_receiver;
    void handle_tcp_con(std::weak_ptr<uv::TcpCon> _con);
    void handle_udp_pkt(uv::SocketAddr &_addr, const char *_buf, size_t _len);
    void handle_tcp_pkt(uv::SocketAddr &_addr, const char *_buf, size_t _len);
    void handle_media_pkt(MediaPkt::Ptr _pkt);
    std::map<std::string, std::string> m_ssrc_devid_map; //ssrc, devid
    std::map<std::string, GbRtpReceiver::Ptr> m_rtp_recv;//ip:port, rtp recv
public:
    nsSip::SipMediaSrvCfg m_media_cfg;
    std::function<void(MediaPkt::Ptr _pkt)> m_on_media_cbk;
    bool set_codec(const nsSip::SipSdp::Rtp& _sdprtp);
    void set_ssrc_devid( std::string ssrc, std::string devid ){
        m_ssrc_devid_map[ssrc] = devid;
    }
    GbMediaReceiver(EnvironmentBase *_env);
    bool start();
    bool stop();
};
}
#endif // GBMEDIA_H_
