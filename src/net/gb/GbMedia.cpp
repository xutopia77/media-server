
#include "GbMedia.h"
#include "Dvr.h"
#include "SocketAddr.hpp"
#include "net/tcp/TcpCli.hpp"
#include "TcpCon.hpp"
#include "net/tcp/TcpSrv.hpp"
#include "Udp.hpp"
#include "av.hpp"
#include "logger.hpp"
#include "MediaPkt.hpp"
#include "mpegts/PsMux.h"
#include "RtpPacket.hpp"
#include "sip/SipProxy.h"
#include "GbCli.h"
#include "utils.h"
#include "uuid.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <sstream>
#include <vector>
#include <string>
#include <map>


namespace nsMedia {

void GbMediaSender::handle_ps_Pkt(const char* _buf, size_t _len){

    Dvr::wr_by_rm_first(DVRF_gb_send_ps, _buf, _len);
    auto pkt = std::make_shared<MediaPkt>();
    pkt->codec_type_ = MEDIA_CODEC_PS;
    pkt->av_type_ = MEDIA_VIDEO_TYPE;
    pkt->fmt_type_ = MEDIA_FORMAT_RAW;
    pkt->append_data(_buf, _len);
    // LOG_I("handle ps mux pkt %s", pkt->dump().c_str() );
    if (pkt->av_type_ == MEDIA_VIDEO_TYPE) {
        m_rtp_sender_video->handle_media_pkt(pkt);
    }
    else if (pkt->av_type_ == MEDIA_AUDIO_TYPE) {
        m_rtp_sender_audio->handle_media_pkt(pkt);
    }
    else {
        LOG_W("unknown media type %d", pkt->av_type_);
    }
}

void GbMediaSender::handle_media_pkt(MediaPkt::Ptr _pkt) {
    LOG_T("handle media pkt %s\n", _pkt->dump().c_str() );
    // _pkt->pts_ *=90000;
    // _pkt->dts_ *=90000;
    if (_pkt->codec_type_ == MEDIA_CODEC_H264) {
        psmux->handle_pkt(_pkt);
    }
    else if (_pkt->codec_type_ == MEDIA_CODEC_AAC) {
        psmux->handle_pkt(_pkt);
    }
    else {
        LOG_W("unknown media type %d", _pkt->av_type_);
    }
}

void GbMediaSender::send_rtp_pkt(const std::string &publisher_id, RtpPkt *_pkt) {
#if 1
    // uint8_t tmp_buf[2] = {0};
    uint16_t pkt_len = _pkt->get_data_length();

    uint16_t tcp_pkt_len = _pkt->get_data_length()+2;
    char* tmp_buf = new char[tcp_pkt_len]();
    tmp_buf[0] = pkt_len >> 8;
    tmp_buf[1] = pkt_len;
    memcpy(tmp_buf+2, (char *)_pkt->get_data(), _pkt->get_data_length());
    // LOG_I("send rtp pkt=%s", _pkt->dump(true).c_str() );
    Dvr::wr_block_by_rm_first(DVRF_gb_send_rtp, _pkt->get_data_buf_tup(), false);
    Dvr::wr_block_by_rm_first(DVRF_gb_send_tcp_rtp, tmp_buf, tcp_pkt_len, false);
    auto buft = _pkt->get_payload_buf_tup();
    
    uint8_t tmpu8 = buft.ptr[0];
    tmpu8 = tmpu8 & 0x1f;
    Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME("gb_send_pase.ps"), buft);
    bool bRe = m_tcp->write((char *)tmp_buf, tcp_pkt_len, [](uv::WriteInfo &_info) {
        LOG_I("wr info:", _info.status);
    });
    if(!bRe){
        LOG_W("send rtp pkt err");
    }
    return;
#endif

    if(m_sdp->get_proto()  == nsSip::SipTransportType::Tcp){
        m_tcp->write((char *)_pkt->get_data(), _pkt->get_data_length(), [](uv::WriteInfo& _info){
            LOG_I("wr info:", _info.status);
        });
    }
    else if(m_sdp->get_proto()  == nsSip::SipTransportType::Udp) {
        if(!m_udp){
            LOG_W("udp null");
            return;
        }
        int iRe = m_udp->send(m_peer_addr, (char *)_pkt->get_data(), _pkt->get_data_length());
        if (iRe <= 0) {
            LOG_E("send rtp err addr=%s, len=%d,re=%d", m_peer_addr.toStr().c_str(), _pkt->get_data_length(), iRe);
        }
    }
}


inline uint32_t make_uuid_numu32(){
    std::chrono::steady_clock::duration d = std::chrono::steady_clock::now().time_since_epoch();
    auto mil = std::chrono::duration_cast<std::chrono::microseconds>(d);
    auto i = uint32_t(mil.count());
    return i;  
}


void GbMediaSender::handle_invite(const nsSip::SipInviteReq &_req, nsSip::SipInviteResp &_resp) {
    LOG_I("gb sender handle invite");
    m_sdp->parse(_req.sdp);
    if (m_sdp->m_media.size() > 0) {
        auto port = m_sdp->m_media[0]->peer_port;
        auto ip = m_sdp->m_peer_ip;
        m_peer_addr = uv::SocketAddr(ip, port);
    }
    auto local_ip = g_machine_addr->get_lan_ip();
    /*
    v=0
    o=34020000001320000001 1941 1941 IN IP4 192.168.3.99
    s=Play
    c=IN IP4 192.168.3.99
    t=0 0
    m=video 15060 TCP/RTP/AVP 96
    a=setup:active
    a=sendonly
    a=rtpmap:96 PS/90000
    a=filesize:0
    y=0200007585
    */
    std::stringstream sssdp;
    char tmp_buf[256] = {0};
    const std::string sdplinestr = "\n";
    sssdp << "v=0" << sdplinestr;
    snprintf(tmp_buf, sizeof(tmp_buf), "o=%s 1941 1941 IN IP4 %s", _req.m_sip_id.c_str(), local_ip.c_str());
    sssdp << tmp_buf << sdplinestr;
    sssdp << "s=Play" << sdplinestr;
    snprintf(tmp_buf, sizeof(tmp_buf), "c=IN IP4 %s", local_ip.c_str() );
    sssdp << tmp_buf << sdplinestr;
    sssdp << "t=0 0" << sdplinestr;
    sssdp << "m=video 15060 UDP/RTP/AVP 96" << sdplinestr;
    sssdp << "a=setup:active" << sdplinestr;
    sssdp << "a=sendonly" << sdplinestr;
    sssdp << "a=rtpmap:96 PS/90000" << sdplinestr;
    sssdp << "a=filesize:0" << sdplinestr;
    snprintf(tmp_buf, sizeof(tmp_buf), "y=%s", m_rtp_ssrc.c_str());
    sssdp << tmp_buf << sdplinestr;

    _resp.sdp = sssdp.str();
    _resp.status = nsSip::SipStatus::Ok;
    LOG_I("handle invite re=%d", static_cast<int>(_resp.status));
    auto trans_type = m_sdp->get_proto();
    if(trans_type == nsSip::SipTransportType::Tcp ){
        m_tcp = std::make_shared<uv::TcpCli>(m_env->getCtx());
        
        std::function<void(uv::TcpConStatus)> status_cbk = [&](uv::TcpConStatus _status){
            LOG_I("tcp cli con %s status %d", m_peer_addr.to_string().c_str(), _status);
            if( _status == uv::TcpConStatus::Success ){
                m_gb_cli->m_media_source->start(m_filename);
            }
            else {
                FATAL("con err\n");
            }
        };
        m_tcp->set_status_cbk(status_cbk);
        m_tcp->connect(m_peer_addr);
    }
    else if (trans_type == nsSip::SipTransportType::Udp) {
        m_udp = std::make_shared<uv::Udp>(m_env->getCtx());
    }
    else {
        LOG_W("unknown trans");
    }
}

GbMediaSender::GbMediaSender(EnvironmentBase *_env) {
    uint32_t tmp_i = make_uuid_numu32();
    m_rtp_ssrc = std::to_string(tmp_i);
    psmux = PsMux::New();
    psmux->m_pkt_cbk = [&](const char* _buf, size_t _len){
        this->handle_ps_Pkt(_buf, _len);
    };
    m_env = _env;
    m_sdp = std::make_shared<nsSip::SipSdp>();
    m_rtp_sender_video = std::make_shared<RtpSender>(MEDIA_VIDEO_TYPE);
    m_rtp_sender_video->m_video_payload_type = 96;
    m_rtp_sender_video->m_video_ssrc = tmp_i;
    m_rtp_sender_video->m_send_pkt_cbk = [&](const std::string &publisher_id,
                                             const RtpPkt *_pkt) {
        return this->send_rtp_pkt(publisher_id, (RtpPkt*)_pkt);
    };

    m_rtp_sender_audio = std::make_shared<RtpSender>(MEDIA_AUDIO_TYPE);
    m_rtp_sender_audio->m_audio_payload_type = 110;
    m_rtp_sender_audio->m_audio_ssrc = tmp_i;
    m_rtp_sender_audio->m_b_trans = false;
    m_rtp_sender_audio->m_send_pkt_cbk = [&](const std::string &publisher_id,
                                             const RtpPkt *_pkt) {
        return this->send_rtp_pkt(publisher_id, (RtpPkt*)_pkt);
    };
}

void GbMediaReceiver::handle_udp_pkt(uv::SocketAddr &_addr, const char *_buf, size_t _len) {
    auto addr_name = _addr.to_string();
    auto it = m_rtp_recv.find(addr_name);
    if (it == m_rtp_recv.end()) {
        // udp media transport: lazily create the rtp receiver for each new
        // peer address (mirrors handle_tcp_con for the tcp transport)
        auto rtp_recv = std::make_shared<GbRtpReceiver>(m_env);
        // [todo] should be set according to the sdp result
        rtp_recv->set_codec(96, MEDIA_CODEC_PS);
        rtp_recv->set_media_out_cbk(std::bind(&GbMediaReceiver::handle_media_pkt, this, std::placeholders::_1));
        it = m_rtp_recv.emplace(addr_name, rtp_recv).first;
    }
    Dvr::wr_block_by_rm_first(DVRF_gb_recv_udp_rtp, (uint8_t*)_buf, _len);
    it->second->handle_data((uint8_t *)_buf, _len, _addr);
}

void GbMediaReceiver::handle_tcp_pkt(uv::SocketAddr &_addr, const char *_buf, size_t _len) {
    if(m_rtp_recv.find(_addr.to_string()) == m_rtp_recv.end() ){
        LOG_W("unknown rtp addr=%s", _addr.to_string().c_str());
    }
    auto rtp_rev = m_rtp_recv[_addr.to_string()];
    Dvr::wr_block_by_rm_first(DVRF_gb_recv_tcp_rtp_bin, (uint8_t*)_buf, _len, false);
    rtp_rev->handle_tcp_data((uint8_t *)_buf, _len, _addr);
}

bool GbMediaReceiver::set_codec(const nsSip::SipSdp::Rtp& _sdprtp){
    // if (_sdprtp.codec == "PS") {
    //     return m_rtp_receiver->set_codec(_sdprtp.payload, MEDIA_CODEC_PS);
    // }
    // return false;
    // [todo] 暂时在创建rtp recv的时候写死
    return true;
}

void GbMediaReceiver::handle_media_pkt(MediaPkt::Ptr _pkt){
    auto tmp_str = std::to_string(_pkt->streamid_);
    if(m_ssrc_devid_map.find(tmp_str) == m_ssrc_devid_map.end() ){
        FATAL("unknown ssrc %s\n", tmp_str.c_str() );
    }
    auto dev_id = m_ssrc_devid_map[tmp_str];
    _pkt->key_ = "2001/"+dev_id;
    _pkt->streamname_ = dev_id;
    _pkt->app_ = "2001";
    if(m_on_media_cbk){
        m_on_media_cbk(_pkt);
    }
}

void GbMediaReceiver::handle_tcp_con(std::weak_ptr<uv::TcpCon> _con){
    auto addr = _con.lock()->get_peer_addr();
    auto addr_name = addr.to_string();
    if(m_rtp_recv.find(addr_name)!= m_rtp_recv.end() ){
        FATAL("already has rtp recv\n");
    }
    auto rtp_recv = std::make_shared<GbRtpReceiver>(m_env);
    // [todo] 这里应该是根据sdp的结果来设置
    rtp_recv->set_codec(96, MEDIA_CODEC_PS);
    rtp_recv->set_media_out_cbk(std::bind(&GbMediaReceiver::handle_media_pkt, this, std::placeholders::_1 ));
    m_rtp_recv[addr_name] = rtp_recv;
}

bool GbMediaReceiver::stop() {
    if(m_tcp_srv){
        m_tcp_srv->close([](){
            LOG_I("gb media srv tcp on stoped");
        });
    }
    if(m_udp){
        m_udp->close([](){
            LOG_I("gb media srv udp on stoped");
        });
    }
    return true;
}

bool GbMediaReceiver::start() {
    uv::SocketAddr addr("0.0.0.0", m_media_cfg.rtp_port);
    // [todo] ip设置
    if (m_media_cfg.transport_type == nsSip::SipTransportType::Tcp) {
        if(m_media_cfg.tcp == nsSip::SipMediaSrvCfg::Tcp::Active ){
            FATAL("gb srv not support tcp active\n");
        }
        else {
            m_tcp_srv = uv::TcpSrv::New(m_env->getCtx());
            std::function<void(uv::TcpConnectionPtr _con, const char * _buf, ssize_t _len)> func = [&](uv::TcpConnectionPtr _con, const char * _buf, ssize_t _len){
                auto addr = _con->get_peer_addr();
                handle_tcp_pkt(addr, _buf, _len);
            };
            m_tcp_srv->set_msg_cbk(func);
            m_tcp_srv->set_new_con_cbk(std::bind(&GbMediaReceiver::handle_tcp_con, this, std::placeholders::_1 ) );
            bool bRe = m_tcp_srv->bindAndListen(addr);
            LOG_I("gb media listen %s %s", addr.to_string().c_str(), bRe?"success":"failed"); 
        }
    }
    else if (m_media_cfg.transport_type == nsSip::SipTransportType::Udp) {
        m_udp = std::make_shared<uv::Udp>(m_env->getCtx());
        m_udp->bindAndRead(addr);
        m_udp->set_msg_cbk(std::bind(&GbMediaReceiver::handle_udp_pkt, this, std::placeholders::_1,
                                     std::placeholders::_2, std::placeholders::_3));
    }
    else {
        LOG_W("unknown transport");
    }
    return true;
}

GbMediaReceiver::GbMediaReceiver(EnvironmentBase *_env) {
    m_env = _env;
}



} // namespace nsMedia
