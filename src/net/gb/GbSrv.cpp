
#include "GbSrv.h"
#include "Dvr.h"
#include "Timer.hpp"
#include "av.hpp"
#include "flv_mux.hpp"
#include "gb/GbMedia.h"
#include "logger.hpp"
#include "MediaPkt.hpp"
#include "StreamMgr.hpp"
#include "mpegts/PsMux.h"
#include "sdptransform.hpp"
#include "sip/HTTPDigest.h"
#include "sip/SipProxy.h"
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include "sip/SipPub.h"
#include "timeex.hpp"
#include "tinyxml2.h"
#include "utils.h"
#include "uuid.hpp"
#ifndef WIN32
#include <strings.h>
#endif
namespace nsMedia {

class GbSrvProcMedia {
private:
    std::shared_ptr<PsMux> m_ps_mux;
    FlvMuxer::Ptr m_flv_muxer;
    void handle_ps_data(const char* _buf, size_t _len ){
        Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME("gb_srv_recv.ps"), _buf, _len);
    }
    void handle_flv_pkt(MediaPkt::Ptr _pkt){
        Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME("gb_srv_recv.flv"), _pkt->data(), _pkt->data_len());
    }
public:
    GbSrvProcMedia(){
        m_ps_mux = PsMux::New();
        m_ps_mux->m_pkt_cbk = std::bind(&GbSrvProcMedia::handle_ps_data, this, std::placeholders::_1, std::placeholders::_2);
        m_flv_muxer = std::make_shared<FlvMuxer>(true, true);
        // m_flv_muxer->m_media_cbk = std::bind(&GbSrvProcMedia::handle_flv_pkt, this, std::placeholders::_1);

    }
    ~GbSrvProcMedia(){
        m_ps_mux = nullptr;
        m_flv_muxer = nullptr;
    }
    void handle_media_pkt(MediaPkt::Ptr _pkt){
        m_ps_mux->handle_pkt(_pkt);
        m_flv_muxer->input_packet(_pkt);
    }
};

GbSrvProcMedia sg_gbProc;

void GbSrv::handle_media_pkt(MediaPkt::Ptr _pkt){
    LOG_T("gb srv handle pkt %s\n", _pkt->dump().c_str() );
    if(_pkt->codec_type_ == MEDIA_CODEC_H264 ){
        Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME("gb_srv_recv.h264"), _pkt->data(), _pkt->data_len() );
    }
    else if(_pkt->codec_type_ == MEDIA_CODEC_AAC ){
        Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME("gb_srv_recv.aac"), _pkt->data(), _pkt->data_len() );
    }
    else {
        LOG_W("unknown media pkt %s", _pkt->dump().c_str() );
    }
    StreamMgr::writer_media_packet(_pkt);
    sg_gbProc.handle_media_pkt(_pkt);
}

// "2024-10-28T00:00:00"
uint32_t convert_time_str_to_timetemp(std::string timeStr) {
    // std::string timeStr = "2024-10-28T00:00:00";
    std::tm timeInfo = {};

    std::istringstream ss(timeStr);
    ss >> std::get_time(&timeInfo, "%Y-%m-%dT%H:%M:%S");

    auto timePoint = std::chrono::system_clock::from_time_t(std::mktime(&timeInfo));
    auto timestamp = std::chrono::duration_cast<std::chrono::seconds>(timePoint.time_since_epoch()).count();
    std::cout << "Timestamp: " << timestamp << std::endl;
    return timestamp;
}

// 这个是play back
void GbSrv::do_invite1_tmp(std::shared_ptr<nsSip::SipUser> _user){
    // [todo] SDP string information that needs to come true according to the sipsdp
    nsSip::SipSdp::Ptr sipsdp = std::make_shared<nsSip::SipSdp>();
    nsSip::SipSdp::Rtp rtp;
    rtp.codec = "PS";
    rtp.payload = 96;
    rtp.rate = 90000;
    nsSip::SipSdp::Media media;
    media.type = "video";
    media.rtp.push_back(rtp);
    
    char sdp[1024] = {0};
        snprintf(sdp, sizeof(sdp),
                 "v=0\r\n"
                 "o=%s 0 0 IN IP4 %s\r\n"
                 "s=Playback\r\n"
                 "u=%s:255\r\n"
                 "c=IN IP4 %s\r\n"
                 "t=1730099588 1730099730\r\n"
                 "m=video %d RTP/AVP 96\r\n"
                 "a=rtpmap:96 PS/90000\r\n"
                 "a=recvonly\r\n"
                 "y=0100000001\r\n",
                 _user->m_id.c_str(),  m_sipproxy->m_info.ip.c_str(), _user->m_id.c_str(), m_sipproxy->m_info.ip.c_str(),
                 m_media_receiver->m_media_cfg.rtp_port);
    

    auto sipreq = nsSip::SipReq::New();
    sipreq->m_peer_ip = _user->m_ip;
    sipreq->m_peer_port = _user->m_port;
    sipreq->m_method = nsSip::SipMethod::Invite;
    sipreq->m_body = sdp;
    sipreq->m_content_type = "application/sdp";
    sipreq->m_sip_id = _user->m_id;

    char tmp_buf[256]={0};
    snprintf(tmp_buf, sizeof(tmp_buf), "%s:%d", _user->m_ip.c_str(), _user->m_port);
    sipreq->m_sip_realm = tmp_buf;

    m_sipproxy->send_req(sipreq);
    m_media_receiver->set_codec(media.rtp[0]);
}

void GbSrv::do_get_record_info(std::shared_ptr<nsSip::SipUser> _user, const GbGetRecordReq& _req){
    _user->record = nsSip::GbRecordInfo();
    char tmp_buf[256]={0};
    std::stringstream ss;
    ss << "<?xml version=\"1.0\"?>\r\n";
    ss << "<Query>\r\n";
        ss << "<CmdType>RecordInfo</CmdType>\r\n";
        ss << "<SN>2</SN>\r\n";
        snprintf(tmp_buf, sizeof(tmp_buf), "<DeviceID>%s</DeviceID>\r\n", _req.device_id.c_str());
        ss << tmp_buf;
        snprintf(tmp_buf, sizeof(tmp_buf), "<StartTime>%s</StartTime>\r\n", _req.start_time.c_str());
        ss << tmp_buf;
        snprintf(tmp_buf, sizeof(tmp_buf), "<EndTime>%s</EndTime>\r\n", _req.end_time.c_str());
        ss << tmp_buf;
    ss << "<Type>all</Type>\r\n";
    ss << "</Query>\r\n";
    LOG_D("gb do get record info[%s]", ss.str().c_str() );
    auto sipreq = nsSip::SipReq::New();
    sipreq->m_peer_ip = _user->m_ip;
    sipreq->m_peer_port = _user->m_port;
    sipreq->m_sip_id = _user->m_id;
    snprintf(tmp_buf, sizeof(tmp_buf), "%s:%d", _user->m_ip.c_str(), _user->m_port);
    sipreq->m_sip_realm = tmp_buf;
    sipreq->m_method = nsSip::SipMethod::Message;
    sipreq->m_content_type = "Application/MANSCDP+xml";
    sipreq->m_body = ss.str();

    m_sipproxy->send_req(sipreq);
}

bool GbSrv::get_catalog(const GbGetCatalogReq& _req){
    auto u = get_user(_req.user_id);
    if(!u){
        LOG_E("not find user %s", _req.user_id.c_str() );
        return false;
    }
    u->catalog = nsSip::GbCatalog();

    // [todo] SDP string information that needs to come true according to the sipsdp
    nsSip::SipSdp::Ptr sipsdp = std::make_shared<nsSip::SipSdp>();
    nsSip::SipSdp::Rtp rtp;
    rtp.codec = "PS";
    rtp.payload = 96;
    rtp.rate = 90000;
    nsSip::SipSdp::Media media;
    media.type = "video";
    media.rtp.push_back(rtp);

    char tmp_buf[256] = {0};
    std::stringstream ss;
    ss << "<?xml version=\"1.0\"?>\r\n";
    ss << "<Query>\r\n";
    ss << "<CmdType>Catalog</CmdType>\r\n";
    ss << "<SN>2</SN>\r\n";
    snprintf(tmp_buf, sizeof(tmp_buf), "<DeviceID>%s</DeviceID>\r\n", u->m_id.c_str());
    ss << tmp_buf;
    ss << "</Query>\r\n";

    auto sipreq = nsSip::SipReq::New();
    sipreq->m_peer_ip = u->m_ip;
    sipreq->m_peer_port = u->m_port;
    sipreq->m_sip_id = u->m_id;
    snprintf(tmp_buf, sizeof(tmp_buf), "%s:%d", u->m_ip.c_str(), u->m_port);
    sipreq->m_sip_realm = tmp_buf;
    sipreq->m_method = nsSip::SipMethod::Message;
    sipreq->m_content_type = "Application/MANSCDP+xml";
    sipreq->m_body = ss.str();
    m_sipproxy->send_req(sipreq);
    return true;
}

bool GbSrv::get_record(const GbGetRecordReq& _req){
    auto user = this->get_user(_req.user_id);
    if(!user){
        LOG_E("not find user %s", _req.user_id.c_str() );
        return false;
    }
    do_get_record_info(user, _req);
    return true;
}

bool GbSrv::stop_play(const GbPlayReq& _req){
    auto user = get_user(_req.device_id);
    if(!user){
        user = get_user_by_dev_id(_req.device_id);
    }
    if(!user){
        LOG_E("get user err %s", _req.device_id.c_str() );
        return false;
    }
    char tmp_buf[256] = {0};
    auto sipreq = nsSip::SipReq::New();
    sipreq->m_peer_ip = user->m_ip;
    sipreq->m_peer_port = user->m_port;
    sipreq->m_sip_id = user->m_id;
    snprintf(tmp_buf, sizeof(tmp_buf), "%s:%d", user->m_ip.c_str(), user->m_port);
    sipreq->m_sip_realm = tmp_buf;
    sipreq->m_method = nsSip::SipMethod::Bye;
    sipreq->m_from.tag = user->m_call_from_tag;
    sipreq->m_call_id = user->m_call_id;
    m_sipproxy->send_req(sipreq);
    return true;
}

std::string GbSrv::make_sdp(const SdpGenReq& _req){
    /*
        正常的，tcp active play
        v=0
        o=34017101011320000003 0 0 IN IP4 10.11.99.28
        s=Play
        c=IN IP4 10.11.99.28
        t=0 0
        m=video 10002 TCP/RTP/AVP 96 97 98
        a=rtpmap:96 PS/90000
        a=rtpmap:97 MPEG4/90000
        a=rtpmap:98 H264/90000
        a=recvonly
        a=setup:active
        a=connection:new
        y=0999999999

        响应

        v=0
        o=34020000001110000001 0 0 IN IP4 10.11.99.162
        s=Embedded Terminal Server
        c=IN IP4 10.11.99.162
        t=0 0
        m=video 20000 TCP/RTP/AVP 96
        a=sendonly
        a=rtpmap:96 PS/90000
        a=username:34020000001110000001
        a=password:12345678
        a=setup:passive
        a=connection:new
        y=0999999999
        f=

    */

    /*
        正常的，tcp passive play
        v=0
        o=34017101011320000003 0 0 IN IP4 10.11.99.28
        s=Play
        c=IN IP4 10.11.99.28
        t=0 0
        m=video 10004 TCP/RTP/AVP 96 97 98
        a=rtpmap:96 PS/90000
        a=rtpmap:97 MPEG4/90000
        a=rtpmap:98 H264/90000
        a=recvonly
        a=setup:passive
        a=connection:new
        y=0999999999

        响应
        v=0
        o=34020000001110000001 0 0 IN IP4 10.11.99.162
        s=Embedded Terminal Server
        c=IN IP4 10.11.99.162
        t=0 0
        m=video 20000 TCP/RTP/AVP 96
        a=sendonly
        a=rtpmap:96 PS/90000
        a=username:34020000001110000001
        a=password:12345678
        a=setup:active
        a=connection:new
        y=0999999999
        f=

    */


    auto start_timestamp = _req.start_timestamp;
    auto end_timestamp = _req.end_timestamp;

    std::string rtp_trans="";
    std::string sdp_setup="";
    if(m_media_receiver->m_media_cfg.transport_type == nsSip::SipTransportType::Tcp ){
        rtp_trans="TCP/";
    }

    std::string play_type = _req.type == SdpGenReq::Type::Playback ? "Playback" : "Play";
    std::string active_type = m_media_receiver->m_media_cfg.tcp == nsSip::SipMediaSrvCfg::Tcp::Active ? "active" : "passive";

    char tmp_buf[512]={0};
    std::stringstream ss;
    ss << "v=0\r\n";
    snprintf(tmp_buf, sizeof(tmp_buf), "o=%s 0 0 IN IP4 %s\r\n", _req.m_id.c_str(), m_sipproxy->m_info.ip.c_str());
    ss << tmp_buf;
    snprintf(tmp_buf, sizeof(tmp_buf), "s=%s\r\n", play_type.c_str());
    ss << tmp_buf;
    if(_req.type==SdpGenReq::Type::Playback){
        snprintf(tmp_buf, sizeof(tmp_buf), "u=%s:255\r\n", _req.m_id.c_str());
        ss << tmp_buf;
    }
    snprintf(tmp_buf, sizeof(tmp_buf), "c=IN IP4 %s\r\n", m_sipproxy->m_info.ip.c_str() );
    ss << tmp_buf;
    snprintf(tmp_buf, sizeof(tmp_buf), "t=%d %d\r\n", start_timestamp, end_timestamp );
    ss << tmp_buf;
    snprintf(tmp_buf, sizeof(tmp_buf), "m=video %d %sRTP/AVP 96\r\n", m_media_receiver->m_media_cfg.rtp_port, rtp_trans.c_str() );
    ss << tmp_buf;
    ss <<  "a=rtpmap:96 PS/90000\r\n";
    ss << "a=recvonly\r\n";
    if(!rtp_trans.empty()){
        snprintf(tmp_buf, sizeof(tmp_buf), "a=setup:%s\r\n", active_type.c_str() );
        ss << tmp_buf;
        ss << "a=connection:new\r\n";
    }
    ss << "y=0100000001\r\n";
    return ss.str();
}

bool GbSrv::play(const GbPlayReq& _req){

    auto user = get_user_by_dev_id(_req.device_id);
    if(!user){
        LOG_E("not find user by dev id %s", _req.device_id.c_str() );
        return false;
    }

    // [todo] SDP string information that needs to come true according to the sipsdp
    nsSip::SipSdp::Ptr sipsdp = std::make_shared<nsSip::SipSdp>();
    nsSip::SipSdp::Rtp rtp;
    rtp.codec = "PS";
    rtp.payload = 96;
    rtp.rate = 90000;
    nsSip::SipSdp::Media media;
    media.type = "video";
    media.rtp.push_back(rtp);
    
    if (0) {
        char sdp[2048] = {0};
        snprintf(sdp, sizeof(sdp),
                 "v=0\r\n"
                 "o=%s 0 0 IN IP4 %s\r\n"
                 "s=Play\r\n"
                 "c=IN IP4 %s\r\n"
                 "t=0 0\r\n"
                 "m=video %d TCP/RTP/AVP 96 98 97\r\n"
                 "a=recvonly\r\n"
                 "a=rtpmap:96 PS/90000\r\n"
                 "a=rtpmap:98 H264/90000\r\n"
                 "a=rtpmap:97 MPEG4/90000\r\n"
                 "a=setup:passive\r\n"
                 "a=connection:new\r\n"
                 "y=0100000001\r\n"
                 "f=\r\n",
                 m_sipproxy->m_info.sipId.c_str(), m_sipproxy->m_info.ip.c_str(), m_sipproxy->m_info.ip.c_str(),
                 m_media_receiver->m_media_cfg.rtp_port);
    }
    else {
        SdpGenReq sdpReq;
        sdpReq.type = SdpGenReq::Type::Play;
        std::string sdp = make_sdp(sdpReq);

        auto sipreq = nsSip::SipReq::New();
        sipreq->m_peer_ip = user->m_ip;
        sipreq->m_peer_port = user->m_port;
        sipreq->m_method = nsSip::SipMethod::Invite;
        sipreq->m_body =  sdp;
        sipreq->m_content_type = "application/sdp";
        sipreq->m_sip_id = _req.device_id;
        char tmp_buf[256]={0};
        snprintf(tmp_buf, sizeof(tmp_buf), "%s:%d", user->m_ip.c_str(), user->m_port);
        sipreq->m_sip_realm = tmp_buf;
        m_sipproxy->send_req(sipreq);
        m_media_receiver->set_codec(media.rtp[0]);
    }
    return true;
}

bool GbSrv::play_back(const GbPlayBackReq& _req){
    auto user = get_user(_req.user_id);
    if(!user){
        LOG_E("not find user %s", _req.user_id.c_str() );
        return false;
    }
    auto start_timestamp = convert_time_str_to_timetemp(_req.start_time);
    auto end_timestamp = convert_time_str_to_timetemp(_req.end_time);

    {
        nsSip::SipSdp::Ptr sipsdp = std::make_shared<nsSip::SipSdp>();
        nsSip::SipSdp::Rtp rtp;
        rtp.codec = "PS";
        rtp.payload = 96;
        rtp.rate = 90000;
        nsSip::SipSdp::Media media;
        media.type = "video";
        media.rtp.push_back(rtp);

        SdpGenReq sdpReq;
        sdpReq.end_timestamp = end_timestamp;
        sdpReq.start_timestamp = start_timestamp;
        sdpReq.type = SdpGenReq::Type::Playback;
        std::string sdp = make_sdp(sdpReq);

        auto u = *user;
        u.m_id = _req.device_id;

        auto sipreq = nsSip::SipReq::New();
        sipreq->m_peer_ip = u.m_ip;
        sipreq->m_peer_port = u.m_port;
        sipreq->m_method = nsSip::SipMethod::Invite;
        sipreq->m_body =  sdp;
        sipreq->m_content_type = "application/sdp";
        sipreq->m_sip_id = u.m_id;
        char tmp_buf[256]={0};
        snprintf(tmp_buf, sizeof(tmp_buf), "%s:%d", u.m_ip.c_str(), u.m_port);
        sipreq->m_sip_realm = tmp_buf;
        m_sipproxy->send_req(sipreq);
        m_media_receiver->set_codec(media.rtp[0]);
    }

    return true;
}

bool GbSrv::verify_register_auth(nsSip::SipReq::Ptr req) {
    std::map<std::string, std::string> params;
    nsSip::sip_parse_auth_params(req->m_auth, params);
    auto user_it = params.find("username");
    auto realm_it = params.find("realm");
    auto nonce_it = params.find("nonce");
    auto uri_it = params.find("uri");
    auto resp_it = params.find("response");
    if (user_it == params.end() || realm_it == params.end() || nonce_it == params.end() ||
        uri_it == params.end() || resp_it == params.end() || resp_it->second.empty()) {
        LOG_W("register auth missing digest params");
        return false;
    }
    if (user_it->second != req->m_sip_id) {
        LOG_W("register auth username[%s] mismatch device[%s]", user_it->second.c_str(), req->m_sip_id.c_str());
        return false;
    }
    // the nonce must be one this server issued, and not too old
    auto it = m_nonce_map.find(req->m_sip_id);
    if (it == m_nonce_map.end() || it->second.nonce != nonce_it->second ||
        (now_millisec() - it->second.gen_ms) > 60 * 1000) {
        LOG_W("register auth nonce invalid or expired for %s", req->m_sip_id.c_str());
        return false;
    }
    nsSip::HASHHEX ha1 = {0};
    nsSip::HASHHEX expect = {0};
    nsSip::DigestCalcHA1("MD5", user_it->second.c_str(), realm_it->second.c_str(), m_sip_info.sipPass.c_str(),
                         nonce_it->second.c_str(), "", ha1);
    nsSip::DigestCalcResponse(ha1, nonce_it->second.c_str(), "", "", "", 0, "REGISTER", uri_it->second.c_str(), "",
                              expect);
    if (strcasecmp(expect, resp_it->second.c_str()) != 0) {
        LOG_W("register auth response mismatch for %s", user_it->second.c_str());
        return false;
    }
    return true;
}

void GbSrv::handle_req(nsSip::SipReq::Ptr req) {
    if(req->m_method == nsSip::SipMethod::Register ){
        // REGISTER digest auth (GB28181): when a password is configured the
        // first REGISTER is answered with a 401 challenge and the retry must
        // carry a valid Authorization header.
        if (!m_sip_info.sipPass.empty() && req->m_auth.empty()) {
            auto nonce = make_uuid16();
            SipNonce& entry = m_nonce_map[req->m_sip_id];
            entry.nonce = nonce;
            entry.gen_ms = now_millisec();
            std::string www = "Digest realm=\"" + m_sip_info.sipRealm + "\", nonce=\"" + nonce + "\"";
            m_sipproxy->resp_req_with_auth(req, www);
            return;
        }
        if (!m_sip_info.sipPass.empty() && !verify_register_auth(req)) {
            m_sipproxy->resp_req(req, 403, "Forbidden");
            return;
        }
        auto user = std::make_shared<nsSip::SipUser>(req->m_peer_ip.c_str(), req->m_peer_port, req->m_sip_id.c_str());
        // the heartbeat grace window follows the registered expiry; the old
        // fixed 10s window raced against devices whose keepalive interval
        // equals 10s and dropped them right at the boundary
        user->set_alive_window_ms(req->m_expires > 0 ? (int64_t)req->m_expires * 1000 : 60 * 1000);
        LOG_I("handle user[%s] register~~~~~~~~~~~~", user->m_id.c_str() );
        user->alive();
        m_cli_map.insert(std::make_pair(user->m_id.c_str(), user));
        NET_LOG_D("cli register success %s", user->dump().c_str());
        m_sipproxy->resp_req(req);
        return;
    }
    if( req->m_method == nsSip::SipMethod::Message ){
        nsSip::SipMsg _req;
        SipMsgResp _resp;
        _req.body = req->m_body;
        handle_msg(_req, _resp);
        if(!_resp.b_resp){
            return;
        }
        if(_resp.code != nsSip::SipStatus::Ok){
            m_sipproxy->resp_req(req, 500);
            return;
        }
        m_sipproxy->resp_req(req);
        return;
    }
    if(req->m_method == nsSip::SipMethod::Ack){
        auto& user_id = req->m_sip_id;
        auto user = get_user(user_id);
        if(!user){
            user = get_user_by_dev_id(user_id);
        }
        if(!user){
            FATAL("not find invite user id %s\n", user_id.c_str() );
        }
        user->m_call_id = req->m_call_id;
    }

}

void GbSrv::handle_resp(nsSip::SipResp::Ptr resp){
    if(resp->m_method == nsSip::SipMethod::Invite ){
        if(resp->m_code != 200 ){
            return;
        }
        // auto& user_id = resp->m_sip_id;
        auto& user_id = resp->m_from.user;
        auto user = get_user(user_id);
        if(!user){
            user = get_user_by_dev_id(user_id);
        }
        // RFC 3261 responses copy the request From header (the platform id);
        // fall back to the To header, which carries the device id
        if(!user && !resp->m_to.user.empty()){
            user = get_user(resp->m_to.user);
        }
        if(!user){
            FATAL("not find invite user id %s\n", user_id.c_str() );
        }
        // LOG_I("================:[%s][%s]", resp->m_body.c_str(), resp->m_from.user.c_str());
        std::string ssrc="";
        {
            std::istringstream stream(resp->m_body);
            std::string line;
            std::vector<std::string> lines;
            while (std::getline(stream, line)) {
                lines.push_back(line);
            }

            // 遍历每一行，查找包含 "y=" 的行
            for (const auto &l : lines) {
                if ((l.substr(0, 2) == "y=")) {
                    ssrc = l.substr(2);
                    // with "\r\n" bodies getline keeps the trailing '\r', and
                    // the rtp ssrc is matched numerically: trim and normalize
                    // leading zeros so the key equals to_string(rtp ssrc)
                    while (!ssrc.empty() &&
                           (ssrc.back() == '\r' || ssrc.back() == '\n' || ssrc.back() == ' ')) {
                        ssrc.pop_back();
                    }
                    size_t nz = ssrc.find_first_not_of('0');
                    ssrc = (nz == std::string::npos) ? "0" : ssrc.substr(nz);
                    break;
                }
            }
        }
        m_media_receiver->set_ssrc_devid(ssrc, user->m_id);
        resp->m_peer_ip = user->m_ip;
        resp->m_peer_port = user->m_port;
        user->m_call_id = resp->m_call_id;
        user->m_call_from_tag = resp->m_from.tag;
        m_sipproxy->ack(resp);
    }
}

void GbSrv::handle_msg_catalog(const nsSip::SipMsg &_req, SipMsgResp &_resp){
    /*
    <?xml version="1.0" encoding="GB2312"?>
    <Response>
        <CmdType>Catalog</CmdType>
        <SN>2</SN>
        <DeviceID>34020000001110000001</DeviceID>
        <SumNum>3</SumNum>
        <DeviceList Num="2">
            <Item>
                <DeviceID>34017101011320000003</DeviceID>
                <Name>Simulator Channel</Name>
                <Manufacturer>Manufacturer</Manufacturer>
                <Model>Camera</Model>
                <Owner>Owner</Owner>
                <CivilCode>CivilCode</CivilCode>
                <Address>Address</Address>
                <Parental>0</Parental>
                <SafetyWay>0</SafetyWay>
                <RegisterWay>1</RegisterWay>
                <Secrecy>0</Secrecy>
                <Status>ON</Status>
            </Item>
            <Item>
                <DeviceID>34017101011370000003</DeviceID>
                <Name>Simulator Channel</Name>
                <Manufacturer>Manufacturer</Manufacturer>
                <Model>Camera</Model>
                <Owner>Owner</Owner>
                <CivilCode>CivilCode</CivilCode>
                <Address>Address</Address>
                <Parental>0</Parental>
                <ParentID>34020000001110000001</ParentID>
                <SafetyWay>0</SafetyWay>
                <RegisterWay>1</RegisterWay>
                <Secrecy>0</Secrecy>
                <Status>ON</Status>
            </Item>
        </DeviceList>
    </Response>

    */

    auto& str_msg_body = _req.body;
    LOG_D("handle catalog=%s", str_msg_body.c_str() );

	tinyxml2::XMLDocument doc;
	doc.Parse( str_msg_body.c_str() );
    tinyxml2::XMLElement* DeviceID = doc.FirstChildElement( "Response" )->FirstChildElement( "DeviceID" );
	std::string device_id = DeviceID->GetText();
    auto user = get_user(device_id);
    if(!user){
        LOG_W("not find user %s", device_id.c_str() );
        LOG_W("user dump %s", dump_clis().c_str() );
        _resp.code = nsSip::SipStatus::NotUser;
        _resp.status = "not find user " + device_id;
        return;
    }    
    nsSip::GbCatalog& gbcatalog = user->catalog;

    tinyxml2::XMLElement* SumNum = doc.FirstChildElement( "Response" )->FirstChildElement( "SumNum" );
    std::string tmp_str = SumNum->GetText();
    gbcatalog.sum_num = std::stoi(tmp_str.c_str());
    
    if(gbcatalog.sum_num <= gbcatalog.devices.size()){
        LOG_W("not find user %s", device_id.c_str() );
        _resp.code = nsSip::SipStatus::Error;
        _resp.status = "sum not match num";
        return ;
    }

    tinyxml2::XMLElement* DeviceList = doc.FirstChildElement( "Response" )->FirstChildElement( "DeviceList" );
    tinyxml2::XMLElement* Item = DeviceList->FirstChildElement( "Item" );
    
    while (Item) {
        nsSip::GbDevice gbdevice;
        gbdevice.device_id = Item->FirstChildElement("DeviceID")->GetText();
        // gbdevice.name = Item->FirstChildElement("Name")->GetText();
        gbdevice.manufacturer = Item->FirstChildElement("Manufacturer")->GetText();
        gbdevice.model = Item->FirstChildElement("Model")->GetText();
        gbcatalog.devices.push_back(gbdevice);

        Item = Item->NextSiblingElement("Item");
    }
    LOG_I("parse catalog:%s", gbcatalog.dump().c_str() );
    _resp.code = nsSip::SipStatus::Ok;
}

void GbSrv::handle_msg_record(const nsSip::SipMsg &_req, SipMsgResp &_resp){
    /*
    <?xml version="1.0" encoding="GB2312"?>
    <Response>
        <CmdType>RecordInfo</CmdType>
        <SN>2</SN>
        <DeviceID>34017101011320000003</DeviceID>
        <Name>Simulator Channel</Name>
        <SumNum>50</SumNum>
        <RecordList Num="2">
            <Item>
                <DeviceID>34017101011320000003</DeviceID>
                <Name>Simulator Channel</Name>
                <FilePath>1730083315_1730084451</FilePath>
                <Address>Address 1</Address>
                <StartTime>2024-10-28T10:41:55</StartTime>
                <EndTime>2024-10-28T11:00:51</EndTime>
                <Secrecy>0</Secrecy>
                <Type>time</Type>
            </Item>
            <Item>
                <DeviceID>34017101011320000003</DeviceID>
                <Name>Simulator Channel</Name>
                <FilePath>1730084544_1730085681</FilePath>
                <Address>Address 1</Address>
                <StartTime>2024-10-28T11:02:24</StartTime>
                <EndTime>2024-10-28T11:21:21</EndTime>
                <Secrecy>0</Secrecy>
                <Type>time</Type>
            </Item>
        </RecordList>
    </Response>
    */

    auto& str_msg_body = _req.body;
	tinyxml2::XMLDocument doc;
	doc.Parse( str_msg_body.c_str() );
    tinyxml2::XMLElement* DeviceID = doc.FirstChildElement( "Response" )->FirstChildElement( "DeviceID" );
    if(!DeviceID){
        LOG_W("dev id null");
        return;
    }
    std::string dev_id = DeviceID->GetText();
    auto user = this->get_user_by_dev_id(dev_id);
    if(!user){
        LOG_W("unknown dev %s", dev_id.c_str() );
        return;
    }

    tinyxml2::XMLElement* SumNum = doc.FirstChildElement( "Response" )->FirstChildElement( "SumNum" );
    std::string tmp_str = SumNum->GetText();
    nsSip::GbRecordInfo& recordInfo = user->record;
    recordInfo.sum_num = std::stoi(tmp_str);
    if(recordInfo.sum_num == 0 ){
        LOG_I("dvr no record");
        return;
    }
    if(recordInfo.sum_num <= recordInfo.item.size()){
        LOG_W("sum num not matcg item size");
        return;
    }

    tinyxml2::XMLElement* DeviceList = doc.FirstChildElement( "Response" )->FirstChildElement( "RecordList" );
    tinyxml2::XMLElement* Item = DeviceList->FirstChildElement( "Item" );
    while (Item) {
        nsSip::GbRecordItem record;
        // record.name = Item->FirstChildElement("Name")->GetText();
        record.type = Item->FirstChildElement("Type")->GetText();
        record.start_time = Item->FirstChildElement("StartTime")->GetText();
        record.end_time = Item->FirstChildElement("EndTime")->GetText();
        record.filepath = Item->FirstChildElement("FilePath")->GetText();
        recordInfo.item.push_back(record);
        Item = Item->NextSiblingElement("Item");
    }
}

void GbSrv::handle_msg(const nsSip::SipMsg &_req, SipMsgResp &_resp){
    tinyxml2::XMLDocument doc;
    auto func_try_parse_keep_alive = [&]() -> bool {
        tinyxml2::XMLElement* Notify = doc.FirstChildElement( "Notify" );
        if(!Notify){
            return false;
        }
        tinyxml2::XMLElement* CmdType = Notify->FirstChildElement("CmdType");
        if(!CmdType){
            return false;
        }
        std::string cmd_type = CmdType->GetText();
        if(cmd_type == "Keepalive"){
            tinyxml2::XMLElement* DeviceID = Notify->FirstChildElement("DeviceID");
            auto devid = DeviceID->GetText();
            
            auto user = get_user(devid);
            if(user==nullptr){
                _resp.b_resp = false;
                LOG_W("not find user %s", devid);
                return true;
            }
            LOG_I("handle user keep alive %s, %d", devid, user->m_b_dis_alive);
            if(!user->m_b_dis_alive){
                user->alive();
            }
            else {
                _resp.b_resp = false;
            }
            return true;
        }
        return false;
    };
    auto& str_msg_body = _req.body;
	doc.Parse( str_msg_body.c_str() );
    tinyxml2::XMLElement* Response = doc.FirstChildElement( "Response" );
    if(!Response){
        if(func_try_parse_keep_alive()){
            return;
        }
        LOG_W("gb srv handle unknown msg[%s]",  _req.body.c_str());
        return;
    }
    LOG_I("gb srv handle msg[%s]:%s", _req.cmd.c_str(), _req.body.c_str());
    tinyxml2::XMLElement* CmdType = doc.FirstChildElement( "Response" )->FirstChildElement( "CmdType" );
    if(!CmdType){
        LOG_W("unknown cmd[%s]", str_msg_body.c_str() );
        return;
    }
    std::string cmd_type = CmdType->GetText();
    if(cmd_type == "Catalog"){
        return handle_msg_catalog(_req, _resp);
    }
    else if(cmd_type == "RecordInfo"){
        return handle_msg_record(_req, _resp);
    }
    else {
        LOG_W("unknown cmd[%s]", str_msg_body.c_str() );
        return;
    }
}

bool GbSrv::dis_alive_user(std::string user_id){
    auto user = get_user(user_id);
    if(!user){
        LOG_E("not find user %s", user_id.c_str() );
        return false;
    }
    user->m_b_dis_alive = true;
    return true;
}

bool GbSrv::get_status(json& jdata){
    decltype(m_cli_map) cli_map = m_cli_map;

    jdata["users"] = json::array();
    for (auto& x : cli_map) {
        auto& cli = x.second;
        json user_json = json::object();
        user_json["id"] = cli->m_id;
        user_json["ip"] = cli->m_ip;
        user_json["port"] = cli->m_port;
        user_json["devices"] = json::array();
        for(auto& dev : cli->catalog.devices ){
            json jdev = json::object();
            jdev["id"] = dev.device_id;
            jdev["model"] = dev.model;
            user_json["devices"].emplace_back(jdev);
        }
        user_json["records"] = json::object();
        user_json["records"]["record"] = json::object();
        user_json["records"]["record"]["device_id"] = cli->record.device_id;
        user_json["records"]["record"]["sum_num"] = cli->record.sum_num;
        user_json["records"]["record"]["items"] = json::array();
        for(auto& item : cli->record.item){
            json jitem = json::object();
            jitem["name"] = item.name;
            jitem["filepath"] = item.filepath;
            jitem["start_time"] = item.start_time;
            jitem["end_time"] = item.end_time;
            jitem["type"] = item.type;
            user_json["record_info"]["record"]["items"].emplace_back(jitem);
        }
        jdata["users"].emplace_back(user_json);
    }
    return true;
}

std::shared_ptr<nsSip::SipUser> GbSrv::getClientByDevice(const char *device) {
    auto it = m_cli_map.find(device);
    if (it == m_cli_map.end()) {
        return nullptr;
    }
    return it->second;
}

void GbSrv::clearClientMap() {
    for (auto iter = m_cli_map.begin(); iter != m_cli_map.end(); iter++) {
        iter->second = nullptr;
    }
    m_cli_map.clear();
}
void GbSrv::heart_beat(){
    auto curt = now_millisec();
    RE_FIND_NOT_ALIVE:
    for (auto u : m_cli_map ) {
        auto& user = u.second;
        if(!user->is_alive(curt)){
            LOG_I("user %s not alive", user->m_id.c_str() );
            m_cli_map.erase(u.first);
            goto RE_FIND_NOT_ALIVE;
        }
    }
}

std::string GbSrv::dump_clis(){
    std::stringstream ss;
    for(auto& cli : m_cli_map){
        ss << "{";
        ss << cli.second->dump();
        ss << "},";
    }
    return ss.str();
}

nsSip::SipUser::Ptr GbSrv::get_user(const std::string& _id){
    if(m_cli_map.find(_id) == m_cli_map.end() ){
        return nullptr;
    }
    return m_cli_map[_id];
}

nsSip::SipUser::Ptr GbSrv::get_user_by_dev_id(std::string _dev_id){
    for(auto& user : m_cli_map){
        for(auto& dev : user.second->catalog.devices ){
            if(dev.device_id == _dev_id ){
                return user.second;
            }
        }
    }
    return nullptr;
}

bool GbSrv::stop() {
    if(m_media_receiver){
        m_media_receiver->stop();
    }
    if(m_sipproxy){
        m_sipproxy->stop();
    }
    return true;
}

bool GbSrv::start() {
    m_media_receiver->m_on_media_cbk = (std::bind(&GbSrv::handle_media_pkt, this, std::placeholders::_1));
    m_media_receiver->start();
    m_sipproxy = nsSip::SipSrv::New(m_sip_info);
    m_sipproxy->m_info.m_gateway = (g_machine_addr->get_lan_gateway());
    m_sipproxy->m_on_req_cbk = std::bind(&GbSrv::handle_req, this, std::placeholders::_1);
    m_sipproxy->m_on_resp_cbk = std::bind(&GbSrv::handle_resp, this, std::placeholders::_1);
    m_sipproxy->start();

    m_hb_timer = new uv::Timer(m_env->getCtx(), 500, 1000, [&](uv::Timer*){
        heart_beat();
    });
    m_hb_timer->start();
    return true;
}

GbSrv::GbSrv(EnvironmentBase *_env, nsSip::SipProxyInfo _info) {
    m_env = _env;
    m_sip_info = _info;
    m_media_receiver = std::make_shared<GbMediaReceiver>(_env);
}
}
