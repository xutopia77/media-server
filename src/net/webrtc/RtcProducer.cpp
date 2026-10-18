#include "RtcProducer.hpp"
#include "RtcSessionPub.hpp"
#include "RtcBaseSession.hpp"
#include "PackHandleH264.hpp"
#include "PackHandleVp8.hpp"
#include "PackHandleAudio.hpp"
#include "format/AudioPub.hpp"
#include "net/rtprtcp/RtcpPspli.hpp"
#include "format/flv/flv_mux.hpp"
#include "format/flv/FlvPub.hpp"
#include "TimerInterf.hpp"
#include "utils/config.hpp"
#include "utils/timeex.hpp"
#include "utils/logger.hpp"
#include "utils/ByteStream.hpp"
#include "MediaPkt.hpp"
#include "StreamMgr.hpp"
#include <sstream>
#include <cstring>

#include "Dvr.h"

namespace nsMedia {
extern bool is_rtc_record_enable();

RtcProducer::RtcProducer(const std::string& roomId, const std::string& uid,
        RoomCbkI* room, RtcBaseSession* session, const MEDIA_RTC_INFO& media_info):TimerInterface(session->get_env(), 500)
        , m_roomId(roomId)
        , m_uid(uid)
        , room_(room)
        , m_session(session)
        , m_mediaInfo(media_info)
        , m_jb_handler(this, session->get_env()) {
    m_rtp_receiver = std::make_shared<RtpReceiver>();
    // Stable stream id instead of a random uuid: "app/stream", the exact
    // key the rtc2rtmp bridge registers in StreamMgr (see set_rtmp_info).
    // Every track of this publish session shares the id; tracks are told
    // apart by mid when the room routes packets to subscribers.
    m_pid = m_roomId;
    m_pid += "/";
    m_pid += m_uid;

    m_media_type_str = m_mediaInfo.media_type;
    if (m_media_type_str == "video") {
        m_media_type = MEDIA_VIDEO_TYPE;
    } else if (m_media_type_str == "audio") {
        m_media_type = MEDIA_AUDIO_TYPE;
    } else {
        m_media_type = MEDIA_UNKOWN_TYPE;
    }

    for (auto enc_item : m_mediaInfo.rtp_encodings) {
        LOG_I("rtc publisher encodec codec:%s",
                enc_item.codec.c_str());
        if (enc_item.codec == "H264") {
            m_codec_type_ = MEDIA_CODEC_H264;
            break;
        } else if (enc_item.codec == "VP8") {
            m_codec_type_ = MEDIA_CODEC_VP8;
            break;
        } else if (enc_item.codec == "opus") {
            std::string channel_str = m_mediaInfo.rtp_encodings[0].encoding;
            int ret = atoi(channel_str.c_str());
            if (ret > 0) {
                m_channel = ret;
            } else {
                m_channel = 2;
            }
            m_codec_type_ = MEDIA_CODEC_OPUS;
            break;
        } else {
            LOG_E("unkown codec:%s", enc_item.codec.c_str());
            MS_THROW_ERROR("unkown codec(%s) is unkown", enc_item.codec.c_str());
        }
    }

    m_clock_rate = m_mediaInfo.rtp_encodings[0].clock_rate;
    m_has_rtx = false;
    for (auto enc_item : m_mediaInfo.rtp_encodings) {
        if (enc_item.codec == "rtx") {
            m_has_rtx = true;
            m_rtx_payloadtype = (uint8_t)enc_item.payload;
        } else {
            m_payloadtype = (uint8_t)enc_item.payload;
        }
    }

    if (m_has_rtx && !m_mediaInfo.ssrc_groups.empty()) {
        SSRC_GROUPS group = m_mediaInfo.ssrc_groups[0];
        if (group.ssrcs.size() >= 2) {
            m_rtp_ssrc = group.ssrcs[0];
            m_rtx_ssrc = group.ssrcs[1];
        } else {
            m_rtp_ssrc = group.ssrcs[0];
            LOG_W("the rtc publisher has only rtp ssrc:%u, but has no rtx ssrc", m_rtp_ssrc);
        }
    } else if (!m_has_rtx && !m_mediaInfo.ssrc_groups.empty()) {
        SSRC_GROUPS group = m_mediaInfo.ssrc_groups.at(0);
        m_rtp_ssrc = group.ssrcs.at(0);
    } else {
        size_t index = 0;
        for (auto info : m_mediaInfo.ssrc_infos) {
            if (index == 0) {
                m_rtp_ssrc = info.ssrc;
            } else {
                m_rtx_ssrc = info.ssrc;
            }
        }
    }

    for (auto ext_item : m_mediaInfo.header_extentions) {
        if (ext_item.uri == "urn:ietf:params:rtp-hdrext:sdes:mid") {
            m_mid_extension_id = ext_item.value;
        } else if (ext_item.uri == "http://www.webrtc.org/experiments/rtp-hdrext/abs-send-time") {
            m_abs_time_extension_id = ext_item.value;
        }
    }
    if (m_media_type == MEDIA_VIDEO_TYPE) {
        if (m_codec_type_ == MEDIA_CODEC_H264) {
            m_pack_handle = new PackHandleH264(this, get_env());
        } else if (m_codec_type_ == MEDIA_CODEC_VP8) {
            m_pack_handle = new PackHandleVp8(this, get_env());
        }
    } else {
        m_pack_handle = new PackHandleAudio(this);
    }
    
    start_timer();
    LOG_I("RtcProducer construct media type:%s, rtp ssrc:%u, rtx ssrc:%u, clock rate:%d, channels:%d, \
payload:%d, has rtx:%d, rtx payload:%d, mid:%d, mid extension id:%d, abs_time_extension_id:%d, id:%s",
        this->get_media_type().c_str(), m_rtp_ssrc, m_rtx_ssrc, m_clock_rate, m_channel, m_payloadtype,
        m_has_rtx, m_rtx_payloadtype, get_mid(), m_mid_extension_id, m_abs_time_extension_id,
        m_pid.c_str());
}

RtcProducer::~RtcProducer() {
    LOG_I("RtcProducer destruct media type:%s, rtp ssrc:%u, rtx ssrc:%u, mid:%d",
        this->get_media_type().c_str(), m_rtp_ssrc, m_rtx_ssrc, get_mid());
    stop_timer();
    if (m_pack_handle) {
        delete m_pack_handle;
    }
}

std::string RtcProducer::get_media_type() {
    return m_media_type_str;
}

int RtcProducer::get_clockrate() {
    return m_clock_rate;
}

uint8_t RtcProducer::get_rtp_payloadtype() {
    return m_payloadtype;
}

uint8_t RtcProducer::get_rtx_payloadtype() {
    return m_rtx_payloadtype;
}

bool RtcProducer::has_rtx() {
    return m_has_rtx;
}

void RtcProducer::get_statics(json& json_data) {
    json_data["media"] = m_media_type_str;
    json_data["payload"] = m_payloadtype;
    json_data["rtx_payload"] = m_rtx_payloadtype;
    json_data["clockrate"] = m_clock_rate;
    json_data["codec"] =  codectype_tostring(m_codec_type_);
    json_data["stream"] = m_stream_type;
    json_data["ssrc"] = m_rtp_ssrc;
    json_data["rtx_ssrc"] = m_rtx_ssrc;
    #if _D_USE_RTP_RECV_
    json_data["rtt"] = m_rtp_receiver->get_rtt();
    #else
    json_data["rtt"] = m_rtt;
    #endif

    if (m_media_type == MEDIA_AUDIO_TYPE) {
        json_data["channel"] = m_channel;
    }

    if ( m_rtp_receiver->m_rtp_handler) {
        m_rtp_receiver->m_rtp_handler->get_statics(json_data);
    }
    

    return;
}

void RtcProducer::on_handle_rtppacket(RtpPkt* pkt) {
    //set mid
    pkt->set_mid_extension_id((uint8_t)m_mid_extension_id);
    pkt->set_abs_time_extension_id((uint8_t)m_abs_time_extension_id);

    if ((pkt->get_ssrc() == m_rtp_ssrc) && (pkt->get_payload_type() == m_payloadtype)) {
        if (!m_rtp_receiver->m_rtp_handler) {
            m_rtp_receiver->m_rtp_handler = new RtpRecvStream(this, get_env(), m_media_type_str, pkt->get_ssrc(), m_payloadtype, false, m_clock_rate);
            if (has_rtx()) {
                m_rtp_receiver->m_rtp_handler->set_rtx_ssrc(m_rtx_ssrc);
                m_rtp_receiver->m_rtp_handler->set_rtx_payloadtype(m_rtx_payloadtype);
            }
        }
        // 1，流的网络统计等
        m_rtp_receiver->m_rtp_handler->on_handle_rtp(pkt);
    } else if (has_rtx() && (pkt->get_ssrc() == m_rtx_ssrc) && (pkt->get_payload_type() == m_rtx_payloadtype)) {
        if (m_rtp_receiver->m_rtp_handler) {
            m_rtp_receiver->m_rtp_handler->on_handle_rtx_packet(pkt);
        } else {
            LOG_W("rtp(%s) handler is not ready for rtx, rtx_ssrc:%u, rtx_payload_type:%d",
                m_media_type_str.c_str(), m_rtx_ssrc, m_rtx_payloadtype);
        }
    } else {
        LOG_E("unkown packet payload:%d, packet ssrc:%u, media type:%s, has rtx:%d, rtp ssrc:%u, rtx ssrc:%u",
            pkt->get_payload(), pkt->get_ssrc(), m_media_type_str.c_str(), m_has_rtx, m_rtp_ssrc, m_rtx_ssrc);
        return;
    }
    
    // 2，转发到rtmp，在这里会解析rtp包并且转换成为媒体包
    // P2-B1 entry normalization: the RTP->frame bridge into StreamMgr is
    // always on for rtc sources, so every publish gains gop cache and
    // rtmp/httpflv/ws-flv outputs. The legacy rtc2rtmp conf switch is read
    // but no longer consulted. Video bridges for H264 only, audio for opus
    // (transcoded to aac downstream); the rtmp module switch still guards
    // the frame-domain backbone.
    if ( g_cfg->rtmp.rtmp_enable
        && ( ((m_media_type == MEDIA_VIDEO_TYPE)
        && (m_codec_type_ == MEDIA_CODEC_H264))
        || (m_media_type == MEDIA_AUDIO_TYPE)) ) {
        m_jb_handler.input_rtp_packet(m_roomId, m_uid, m_media_type_str, m_stream_type, m_clock_rate, pkt);
    }
    
    // 3，用户心跳
    room_->on_update_alive(m_roomId, m_uid, pkt->get_local_ms());
    // 4，P2-B2: direct room fan-out removed - WHEP subscribers consume the
    // stream through their RtcSinkWriter attached to the MediaStream.
}

void RtcProducer::on_handle_rtcp_sr(RtcpSrPacket* sr_pkt) {
    if (m_rtp_receiver->m_rtp_handler) {
        m_rtp_receiver->m_rtp_handler->on_handle_rtcp_sr(sr_pkt);
    }
}

void RtcProducer::stream_send_rtcp(uint8_t* data, size_t len) {
    m_session->send_rtcp_data_in_dtls(data, len);
}

void RtcProducer::stream_send_rtp(uint8_t* data, size_t len) {

}

void RtcProducer::request_keyframe(uint32_t media_ssrc) {
    if (m_rtp_ssrc != media_ssrc) {
        LOG_E("the request keyframe media ssrc(%u) is error, the publisher rtp ssrc:%u",
            media_ssrc, m_rtp_ssrc);
        return;
    }
    RtcpPspli* pspli_pkt = new RtcpPspli();

    pspli_pkt->set_sender_ssrc(1);
    pspli_pkt->set_media_ssrc(media_ssrc);
    
    m_session->send_rtcp_data_in_dtls(pspli_pkt->get_data(), pspli_pkt->get_data_len());

    delete pspli_pkt;
}

void RtcProducer::get_xr_rrt(XrRrt& rrt, int64_t now_ms) {
    NTP_TIMESTAMP ntp_now = millisec_to_ntp(now_ms);
    rrt.set_ssrc(m_rtp_ssrc);
    rrt.set_ntp(ntp_now.ntp_sec, ntp_now.ntp_frac);

    m_last_rrt = now_ms;    
}

void RtcProducer::handle_xr_dlrr(XrDlrrData* dlrr_block) {
    uint32_t dlrr  = _x_ntohl(dlrr_block->dlrr);
    uint32_t lrr   = _x_ntohl(dlrr_block->lrr);

    #if _D_USE_RTP_RECV_
    m_rtp_receiver->handle_xr_dlrr(dlrr, lrr);
    #else 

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

    m_rtt += (rtt_float - m_rtt)/5;

    if (m_rtp_receiver->m_rtp_handler) {
        int64_t new_rtt = (m_rtt > 100.0) ? 100 : (int64_t)m_rtt;
        new_rtt = (m_rtt < 5) ? 5 : m_rtt;
        m_rtp_receiver->m_rtp_handler->update_rtt(new_rtt);
    }
    #endif
}

void RtcProducer::on_timer() {
    const int64_t KEY_INTERVAL = 4000;

    int64_t now_ms = (int64_t)now_millisec();
    if (m_rtp_receiver->m_rtp_handler) {
        m_rtp_receiver->m_rtp_handler->on_timer(now_ms);
    }
    
    if (m_last_keyrequest_ts == 0) {
        m_last_keyrequest_ts = now_ms;
    } else {
        if (((now_ms - m_last_keyrequest_ts) >= KEY_INTERVAL) && (m_media_type == MEDIA_VIDEO_TYPE)) {
            m_last_keyrequest_ts = now_ms;
            request_keyframe(m_rtp_ssrc);
        }
    }

}

void RtcProducer::rtp_packet_reset(std::shared_ptr<RtpPktInfo> pkt_ptr) {
    if (!pkt_ptr) {
        return;
    }
    if (m_media_type != MEDIA_VIDEO_TYPE) {
        return;
    }
    uint32_t media_ssrc = pkt_ptr->pkt->get_ssrc();

    LOG_W("jitter buffer lost and request keyframe, ssrc:%u", media_ssrc);
    request_keyframe(media_ssrc);
    return;
}

void RtcProducer::rtp_packet_output(std::shared_ptr<RtpPktInfo> pkt_ptr) {
    LOG_T("Jitterbuffer output roomid:%s uid:%s mediatype:%s, stream_type:%s ssrc:%u, seq:%d, ext_seq:%d, mark:%d, length:%lu\n",
        pkt_ptr->m_roomId.c_str(), pkt_ptr->m_uid.c_str(), pkt_ptr->m_media_type.c_str(), pkt_ptr->m_stream_type.c_str(),
        pkt_ptr->pkt->get_ssrc(), pkt_ptr->pkt->get_seq(), pkt_ptr->m_extend_seq, pkt_ptr->pkt->get_marker(),
        pkt_ptr->pkt->get_data_length());
    
    if (m_pack_handle) {
        m_pack_handle->handle_rtp_pkt(pkt_ptr);
    }
}

void RtcProducer::handle_rtp_pkt_reset(std::shared_ptr<RtpPktInfo> pkt_ptr) {
    if (!pkt_ptr) {
        return;
    }
    uint32_t media_ssrc = pkt_ptr->pkt->get_ssrc();
    LOG_W("pack handle lost and request keyframe, ssrc:%u", media_ssrc);
    request_keyframe(media_ssrc);
    return;
}

void RtcProducer::handle_media_pkt(MediaPkt::Ptr pkt_ptr) {
    LOG_T("packet get packet dts:%ld, data len:%lu, av type:%d, codec type:%d, fmt type:%d\n",
            pkt_ptr->dts_, pkt_ptr->buffer_ptr_->data_len(),
            pkt_ptr->av_type_, pkt_ptr->codec_type_, pkt_ptr->fmt_type_);
    
    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        if (pkt_ptr->codec_type_ == MEDIA_CODEC_H264) {
            uint8_t nalu_len_data[4];
            if (pkt_ptr->is_key_frame_ && (m_pps_data.data_len() > 0) && (m_sps_data.data_len() > 0)) {
                uint8_t extra_data[2048];
                int extra_len = 0;

                get_video_extradata((uint8_t*)m_pps_data.data(), m_pps_data.data_len(), 
                                    (uint8_t*)m_sps_data.data(), m_sps_data.data_len(), 
                                    extra_data, extra_len);
                if (extra_len > 0) {
                    auto seq_pkt_ptr = std::make_shared<MediaPkt>();
                    seq_pkt_ptr->buffer_ptr_->append_data((char*)extra_data, (size_t)extra_len);
                    seq_pkt_ptr->copy_properties(pkt_ptr);
                    seq_pkt_ptr->is_key_frame_ = false;
                    seq_pkt_ptr->dts_ = seq_pkt_ptr->pts_ = pkt_ptr->dts_ - 5;
                    seq_pkt_ptr->is_seq_hdr_   = true;
                    set_rtmp_info(seq_pkt_ptr);
                    seq_pkt_ptr->fmt_type_ = MEDIA_FORMAT_FLV;
                    room_->on_rtmp_callback(m_roomId, m_uid, m_stream_type, seq_pkt_ptr);
                }
            } else if (pkt_ptr->is_seq_hdr_) {
                uint8_t* p = (uint8_t*)pkt_ptr->buffer_ptr_->data();
                uint8_t nalu_type = p[4] & 0x1f;
                if (nalu_type == (uint8_t)kAvcNaluTypeSPS) {
                    m_sps_data.reset();
                    m_sps_data.append_data(pkt_ptr->buffer_ptr_->data() + 4, pkt_ptr->buffer_ptr_->data_len() - 4);
                } else if (nalu_type == (uint8_t)kAvcNaluTypePPS) {
                    m_pps_data.reset();
                    m_pps_data.append_data(pkt_ptr->buffer_ptr_->data() + 4, pkt_ptr->buffer_ptr_->data_len() - 4);
                } else {
                    LOG_E("the video nalu type:0x%02x", nalu_type);
                }
                return;
            }
            write_4bytes(nalu_len_data, (uint32_t)pkt_ptr->buffer_ptr_->data_len() - 4);
            uint8_t* p = (uint8_t*)pkt_ptr->buffer_ptr_->data();
            memcpy(p, nalu_len_data, sizeof(nalu_len_data));
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_VP8) {

        }
    } else {
        uint8_t audio_flv_header[2];

        if (m_first_flv_audio) {
            uint8_t opus_seq_data[128];
            size_t header_len    = 0;
            uint16_t seq_data    = 0;
            int samplerate_index = 0;

            m_first_flv_audio = false;

            header_len = make_opus_header(opus_seq_data, m_clock_rate, m_channel);

            for (samplerate_index = 0; samplerate_index < 16; samplerate_index++) {
                if (m_clock_rate == mpeg4audio_sample_rates[samplerate_index])
                    break;
            }
            seq_data |= 2 << 11;//profile aac lc
            seq_data |= samplerate_index << 7;
            seq_data |= m_channel << 3;
            write_2bytes(audio_flv_header, seq_data);

            auto seq_pkt_ptr = std::make_shared<MediaPkt>();
            //seq_pkt_ptr->buffer_ptr_->append_data((char*)audio_flv_header, sizeof(audio_flv_header));
            seq_pkt_ptr->buffer_ptr_->append_data((char*)opus_seq_data, header_len);
            seq_pkt_ptr->copy_properties(pkt_ptr);
            seq_pkt_ptr->is_key_frame_ = false;
            seq_pkt_ptr->is_seq_hdr_   = true;
            set_rtmp_info(seq_pkt_ptr);
            seq_pkt_ptr->fmt_type_ = MEDIA_FORMAT_FLV;

            room_->on_rtmp_callback(m_roomId, m_uid, m_stream_type, seq_pkt_ptr);
        }
        set_rtmp_info(pkt_ptr);
        pkt_ptr->fmt_type_ = MEDIA_FORMAT_FLV;

        room_->on_rtmp_callback(m_roomId, m_uid, m_stream_type, pkt_ptr);
        return;
    }

    set_rtmp_info(pkt_ptr);
    room_->on_rtmp_callback(m_roomId, m_uid, m_stream_type, pkt_ptr);
    
    return;
}


void RtcProducer::set_rtmp_info(MediaPkt::Ptr pkt_ptr) {
    pkt_ptr->app_ = m_roomId;
    pkt_ptr->streamname_ = m_uid;
    pkt_ptr->key_ = m_roomId;
    pkt_ptr->key_ += "/";
    pkt_ptr->key_ += m_uid;

    pkt_ptr->dts_ = pkt_ptr->dts_ * 1000 / m_clock_rate;
    pkt_ptr->pts_ = pkt_ptr->pts_ * 1000 / m_clock_rate;

    FlvMuxer::add_flv_media_header(pkt_ptr);
}

RtcProducerMgr::~RtcProducerMgr(){
}

bool RtcProducerMgr::create_tracker(PublisherCreateTrackerReq& _req){
    auto& media_info = _req.media_info;
    auto& m_roomId = _req.roomid;
    auto& m_uid = _req.uid;
    auto& room_ = _req.room;

    auto mid_iter = m_mid2publishers.find(media_info.mid);
    if (mid_iter != m_mid2publishers.end()) {
        return false;
    }
    bool found = false;
    for (auto info_item : media_info.ssrc_infos) {
        auto ssrc_iter = m_ssrc2publishers.find(info_item.ssrc);
        if (ssrc_iter != m_ssrc2publishers.end()) {
            found = true;
            break;
        }
    }
    if (found) {
        LOG_I("publisher exist");
        return false;
    }
    std::shared_ptr<RtcProducer> publisher_ptr = std::make_shared<RtcProducer>(m_roomId, m_uid, room_, _req.rtc_session, media_info);
    if (media_info.mid >= 0) {
        m_mid2publishers[media_info.mid] = publisher_ptr;
    }
    for (auto info_item : media_info.ssrc_infos) {
        m_ssrc2publishers[info_item.ssrc] = publisher_ptr;
    }
    return true;
}

bool RtcProducerMgr::remove_tracker(const MEDIA_RTC_INFO& media_info){
    std::shared_ptr<RtcProducer> publisher_ptr;
    auto mid_iter = m_mid2publishers.find(media_info.mid);
    if (mid_iter != m_mid2publishers.end()) {
        publisher_ptr = mid_iter->second;
        m_mid2publishers.erase(mid_iter);
        LOG_I("remove publisher by mid:%d", media_info.mid);
    }

    for (auto info_item : media_info.ssrc_infos) {
        auto ssrc_iter = m_ssrc2publishers.find(info_item.ssrc);
        if (ssrc_iter != m_ssrc2publishers.end()) {
            m_ssrc2publishers.erase(ssrc_iter);
            LOG_I("remove publisher by ssrc:%u", info_item.ssrc);
        }
    }

    if (!publisher_ptr) {
        return false;
    }

    return true;
}

bool RtcProducerMgr::remove_producer(int mid, const std::string& media_type){
    auto mid_iter = m_mid2publishers.find(mid);
    if (mid_iter == m_mid2publishers.end()) {
        LOG_E("the session has not mid:%d", mid);
        return false;
    }
    std::shared_ptr<RtcProducer> publisher_ptr = mid_iter->second;
    if (publisher_ptr->get_media_type() != media_type) {
        LOG_E("the session mediatype(%s) is not match %s, mid:%d",
            publisher_ptr->get_media_type().c_str(), media_type.c_str(), mid);
        return false;
    }
    uint32_t ssrc     = publisher_ptr->get_rtp_ssrc();
    uint32_t rtx_ssrc = publisher_ptr->get_rtx_ssrc();
    m_mid2publishers.erase(mid_iter);
    LOG_I("remove rtc publisher from mid2publishs, mid:%d, mediatype:%s, size:%lu",
        mid, publisher_ptr->get_media_type().c_str(), m_mid2publishers.size());

    auto ssrc_iter = m_ssrc2publishers.find(ssrc);
    if (ssrc_iter != m_ssrc2publishers.end()) {
        m_ssrc2publishers.erase(ssrc_iter);
        LOG_I("remove rtc publisher from ssrc2publisers, mid:%d, rtp ssrc:%u, mediatype:%s, size:%lu",
            mid, ssrc, publisher_ptr->get_media_type().c_str(), m_ssrc2publishers.size());
    }

    if (publisher_ptr->has_rtx()) {
        LOG_I("remove rtc publisher from ssrc2publisers, mid:%d, rtx ssrc:%u, mediatype:%s, size:%lu",
            mid, rtx_ssrc, publisher_ptr->get_media_type().c_str(), m_ssrc2publishers.size());
        ssrc_iter = m_ssrc2publishers.find(rtx_ssrc);
        if (ssrc_iter != m_ssrc2publishers.end()) {
            m_ssrc2publishers.erase(ssrc_iter);
        }
    }
    return true;
}


std::shared_ptr<RtcProducer> RtcProducerMgr::get_tracker(int mid){
    std::shared_ptr<RtcProducer> publisher_ptr;
    auto iter = m_mid2publishers.find(mid);
    if (iter == m_mid2publishers.end()) {
        return publisher_ptr;
    }

    publisher_ptr = iter->second;

    return publisher_ptr;
}

std::shared_ptr<RtcProducer> RtcProducerMgr::get_tracker(uint32_t ssrc){
    std::shared_ptr<RtcProducer> publisher_ptr;
    auto iter = m_ssrc2publishers.find(ssrc);
    if (iter == m_ssrc2publishers.end()) {
        return publisher_ptr;
    }
    publisher_ptr = iter->second;
    return publisher_ptr;
}

std::vector<PublisherInfo> RtcProducerMgr::get_publishs_information(){
    std::vector<PublisherInfo> infos;
    for (auto item : m_ssrc2publishers) {
        PublisherInfo info;
        info.ssrc = item.first;
        std::shared_ptr<RtcProducer> publisher_ptr = item.second;
        if (publisher_ptr->get_rtp_ssrc() != info.ssrc) {
            //skip rtx ssrc
            continue;
        }
        info.media_type = publisher_ptr->get_media_type();
        info.mid        = publisher_ptr->get_mid();
        info.pid        = publisher_ptr->get_publisher_id();
        
        infos.push_back(info);
    }
    return infos;
}


void RtcProducerMgr::clear_trackers(std::function<void(const std::string &pid)> _cbk){
    for (auto item : m_mid2publishers) {
        if(_cbk){
            _cbk(item.second->get_publisher_id());
        }
    }

    m_ssrc2publishers.clear();
    m_mid2publishers.clear();
}

size_t RtcProducerMgr::get_producer_count(){
    return m_mid2publishers.size();;
}
std::map<uint32_t, std::shared_ptr<RtcProducer>>& RtcProducerMgr::get_ssrc2producers(){
    return m_ssrc2publishers;
}
}