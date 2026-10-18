
#include "RtpReceiver.h"
#include "Dvr.h"
#include "av.hpp"
#include "JitterbufferPub.hpp"
#include "logger.hpp"
#include "MediaPkt.hpp"
#include "PackHandleAudio.hpp"
#include "PackHandleH264.hpp"
#include "PackHandleVp8.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
namespace nsMedia {

void RtpTcpPkt::handle_data(const uint8_t *_buf, size_t _len){
    m_buf.insert(m_buf.end(), _buf, _buf + _len);
}
RtpPkt *RtpTcpPkt::get_pkt() {
    RtpPkt *rtp_pkt = nullptr;
    uint8_t *buf = m_buf.data();
    size_t buf_len = m_buf.size();
    uint16_t rtp_len = 0;
    rtp_len = (uint8_t)buf[0] << 8;
    rtp_len = rtp_len | (uint8_t)buf[1];
    if (buf_len < rtp_len + 2) {
        return nullptr;
    }
    buf+=2;
    try {
        std::copy(buf, buf+buf_len-2, m_cur_rtp_buf);
        rtp_pkt = RtpPkt::parse((uint8_t *)m_cur_rtp_buf, rtp_len);
    } catch (const std::exception &e) {
        LOG_E("rtp packet parse error:%s", e.what());
    }
    if (!rtp_pkt) {
        return rtp_pkt;
    }
    // LOG_HEX_D(rtp_pkt->get_payload(), rtp_pkt->get_payload_length(), "===========;;");
    m_buf.erase(m_buf.begin(), m_buf.begin() + rtp_len + 2);
    // LOG_I("get pkt len=%d,size=%d,%p", rtp_len, m_buf.size(), rtp_pkt);
    return rtp_pkt;
}

void RtpReceiver::handle_data(const uint8_t *_buf, size_t _len, const uv::SocketAddr &_addr) {}

void RtpReceiver::handle_xr_dlrr(uint32_t dlrr, uint32_t lrr) {
    int64_t now_ms = now_millisec();
    NTP_TIMESTAMP ntp = millisec_to_ntp(now_ms);
    uint32_t compound_now = 0;

    compound_now |= (ntp.ntp_sec & 0xffff) << 16;
    compound_now |= (ntp.ntp_frac & 0xffff0000) >> 16;

    if (compound_now < (dlrr + lrr)) {
        return;
    }
    uint32_t rtt = compound_now - dlrr - lrr;
    float rtt_float = ((rtt & 0xffff0000) >> 16) * 1000.0;
    rtt_float += ((rtt & 0xffff) / 65536.0) * 1000.0;

    if (m_rtt == 0) {
        m_rtt = rtt_float;
        return;
    }

    m_rtt += (rtt_float - m_rtt) / 5;

    if (m_rtp_handler) {
        int64_t new_rtt = (m_rtt > 100.0) ? 100 : (int64_t)m_rtt;
        new_rtt = (m_rtt < 5) ? 5 : m_rtt;
        m_rtp_handler->update_rtt(new_rtt);
    }
}

void RtpHandlerPs::handle_rtp_pkt(RtpPktInfo::Ptr _pkt){
    auto& pkt =  _pkt->pkt;
    int64_t extend_seq = _pkt->pkt->get_seq();
    int clock_rate = 0;
    std::string stream_type = "";
    std::string media_type = "";
    std::string roomId = "";
    std::string uid = "";
    RtpPktInfo::Ptr pkt_info_ptr = std::make_shared<RtpPktInfo>(roomId,
                                                                                uid,
                                                                                media_type,
                                                                                stream_type,
                                                                                clock_rate,
                                                                                pkt,
                                                                                extend_seq);
    m_ps_demux->handle_data((char*)pkt->get_payload(), pkt->get_payload_length());
    // LOG_I("rtp handler ps %s", pkt->dump(true).c_str() );
    auto medialst = m_ps_demux->get_pkt();
    if(medialst.empty()){
        return;
    }
    for (auto& x : medialst) {
        x->streamid_ = _pkt->pkt->get_ssrc();
        if(m_cbk){
            m_cbk->handle_media_pkt(x);
        }
        else {
            LOG_I("no cbk %s", x->dump().c_str() );
        }
    }
}

void GbRtpReceiver::handle_rtp_pkt_reset(std::shared_ptr<RtpPktInfo> pkt_ptr){
    LOG_I("handle pack handle reset");
}

void GbRtpReceiver::handle_media_pkt(MediaPkt::Ptr _pkt){
    LOG_T("handle media packet %s\n", _pkt->dump().c_str());
    if(m_media_out_cbk){
        m_media_out_cbk(_pkt);
    }
}

void GbRtpReceiver::process_rtp(RtpPkt* pkt){
    if (m_type_code_map.find(pkt->get_payload_type()) == m_type_code_map.end()) {
        LOG_W("unknown rtp type %d", pkt->get_payload_type() );
        return;
    }
    auto codec = m_type_code_map[pkt->get_payload_type()];
    if(m_codec_handler_map.find(codec) == m_codec_handler_map.end()){
        LOG_W("unknown support codec %d, pkt=%s", codec, pkt->dump().c_str() ); 
        return;
    }

    // LOG_I("recv rtp=%s", pkt->dump(true).c_str() );
    Dvr::wr_by_rm_first(DVRF_gb_recv_rtp, pkt->get_data_buf_tup());
    Dvr::wr_by_rm_first(DVRF_GB_SRV_RECV_RTP_PY, pkt->get_payload_buf_tup());

    int64_t extend_seq = pkt->get_seq();
    int clock_rate = 0;
    std::string stream_type = "";
    std::string media_type = "";
    std::string roomId = "";
    std::string uid = "";
    std::shared_ptr<RtpPktInfo> pkt_info_ptr = std::make_shared<RtpPktInfo>(roomId,
                                                                                uid,
                                                                                media_type,
                                                                                stream_type,
                                                                                clock_rate,
                                                                                pkt,
                                                                                extend_seq);
    m_codec_handler_map[codec]->handle_rtp_pkt(pkt_info_ptr);
}

void GbRtpReceiver::handle_tcp_data(const uint8_t *_buf, size_t _len, const uv::SocketAddr &_addr) {
    m_rtptcp_pkt->handle_data(_buf, _len);
    RtpPkt *pkt = nullptr;
    while ((pkt = m_rtptcp_pkt->get_pkt())) {
        process_rtp(pkt);
    }
}

void GbRtpReceiver::handle_data(const uint8_t *_buf, size_t _len, const uv::SocketAddr &_addr) {
    // LOG_I("handle pkt from %s", _addr.to_string().c_str());
    RtpPkt *pkt = nullptr;
    try {
        pkt = RtpPkt::parse((uint8_t *)_buf, _len);
    } catch (const std::exception &e) {
        LOG_E("rtp packet parse error:%s", e.what());
        return;
    }
    auto addr = _addr;
    LOG_D("handle pkt from %s len=%d,rtp:%s", addr.to_string().c_str(), _len, pkt->dumpLine().c_str());
    process_rtp(pkt);
}

bool GbRtpReceiver::set_codec(uint32_t payload_type, MEDIA_CODEC_TYPE _codec){
    if(m_type_code_map.find(payload_type) != m_type_code_map.end()){
        return false;
    }
    m_type_code_map[payload_type] = _codec;
    switch (_codec) {
        case MEDIA_CODEC_H264:{
            m_codec_handler_map[_codec] = std::make_shared<PackHandleH264>(this, m_env);
        }
        break;
        case MEDIA_CODEC_AAC:{
            std::shared_ptr<PackHandleAac> aac_handler = std::make_shared<PackHandleAac>(this);
            // [todo]根据实际情况设置
            aac_handler->m_aac_type = 2;
            aac_handler->m_sample_rate = 44100;
            aac_handler->m_channel = 2;
            m_codec_handler_map[_codec] = aac_handler;
        }
        break;
        case MEDIA_CODEC_PS:{
            m_codec_handler_map[_codec] = std::make_shared<RtpHandlerPs>(this);
        }
        break;
        case MEDIA_CODEC_VP8:{
            m_codec_handler_map[_codec] = std::make_shared<PackHandleVp8>(this, m_env);
        }
        break;
        default:
        LOG_W("un support codec %d", _codec );
        return false;
        break;
    }
    return true;
}

GbRtpReceiver::GbRtpReceiver(EnvironmentBase* _env){
    m_rtptcp_pkt = std::make_shared<RtpTcpPkt>();
    m_env = _env;
    // m_type_code_map[96] = MEDIA_CODEC_H264;
    // m_type_code_map[110] = MEDIA_CODEC_AAC;

    // std::shared_ptr<PackHandleAac> aac_handler = std::make_shared<PackHandleAac>(this);
    // // [todo]根据实际情况设置
    // aac_handler->m_aac_type = 2;
    // aac_handler->m_sample_rate = 44100;
    // aac_handler->m_channel = 2;

    // m_codec_handler_map[MEDIA_CODEC_H264] = std::make_shared<PackHandleH264>(this, m_env);
    // m_codec_handler_map[MEDIA_CODEC_VP8] = std::make_shared<PackHandleVp8>(this, m_env);
    // m_codec_handler_map[MEDIA_CODEC_AAC] = aac_handler;

}
}