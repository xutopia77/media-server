#include "RtcConsumer.hpp"
#include "RtcBaseSession.hpp"
#include "net/rtprtcp/RtpPacket.hpp"
#include "utils/ByteCrypto.hpp"
#include "logger.hpp"
namespace nsMedia {
RtcConsumer::RtcConsumer(const std::string& roomId, const std::string& uid, const std::string& remote_uid, const std::string& pid
    , RtcBaseSession* session, const MEDIA_RTC_INFO& media_info, RoomCbkI* room_cb):TimerInterface(session->get_env(), 50)
            , m_roomId(roomId)
            , m_uid(uid)
            , m_remote_uid(remote_uid)
            , m_pid(pid)
            , m_session(session)
            , m_room_cb(room_cb)
{
    m_sid = make_uuid();

    m_mediaInfo = media_info;
    m_media_type = m_mediaInfo.media_type;
    m_mid        = m_mediaInfo.mid;
    m_src_mid    = m_mediaInfo.src_mid;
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
            m_rtx_ssrc = 0;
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
    
    m_stream_ptr = std::make_shared<RtpSendStream>(m_media_type, (m_rtx_ssrc != 0), this);
    m_stream_ptr->set_rtp_payload_type(m_payloadtype);
    m_stream_ptr->set_rtx_payload_type(m_rtx_payloadtype);
    m_stream_ptr->set_clock(m_clock_rate);
    m_stream_ptr->set_rtp_ssrc(m_rtp_ssrc);
    m_stream_ptr->set_rtx_ssrc(m_rtx_ssrc);

    start_timer();

    LOG_I("RtcConsumer construct media type:%s, rtp ssrc:%u, rtx ssrc:%u, clock rate:%d, \
        payload:%d, has rtx:%d, rtx payload:%d, mid:%d, id:%s",
        m_media_type.c_str(), m_rtp_ssrc, m_rtx_ssrc, m_clock_rate, m_payloadtype,
        m_has_rtx, m_rtx_payloadtype, m_mid, m_sid.c_str());
}

RtcConsumer::~RtcConsumer() {
    stop_timer();

    m_stream_ptr = nullptr;
    LOG_I("RtcConsumer destruct media type:%s, rtp ssrc:%u, rtx ssrc:%u, clock rate:%d, \
        payload:%d, has rtx:%d, rtx payload:%d, mid:%d, id:%s",
        m_media_type.c_str(), m_rtp_ssrc, m_rtx_ssrc, m_clock_rate, m_payloadtype,
        m_has_rtx, m_rtx_payloadtype, m_mid, m_sid.c_str());
}

void RtcConsumer::get_statics(json& json_data) {
    json_data["uid"] = m_uid;
    json_data["remote_uid"] = m_remote_uid;
    json_data["stream"] = (m_stream_type == RTC_STREAM_TYPE) ? "rtc" : "live";
    json_data["media"] = m_media_type;
    json_data["mid"] = m_mid;
    json_data["src_mid"] = m_src_mid;
    json_data["ssrc"] = m_rtp_ssrc;
    json_data["rtx_ssrc"] = m_rtx_ssrc;
    json_data["clockrate"] = m_clock_rate;
    json_data["payload"] = m_payloadtype;
    json_data["rtx_payload"] = m_rtx_payloadtype;

    if (!m_stream_ptr) {
        return;
    }
    m_stream_ptr->get_statics(json_data);
    
    return;
}

std::string RtcConsumer::get_session_ip(){ 
    if( m_session->get_remote_info() == nullptr ){
        return "ip is null";
    }
    return m_session->get_remote_info()->toStr(); 
}

void RtcConsumer::send_rtp_packet(const std::string& roomId,
                    const std::string& publish_id, RtpPkt* pkt) {
    if (pkt->has_extension()) {
        pkt->update_mid(this->get_mid());
    }

    uint32_t origin_ssrc   = pkt->get_ssrc();
    uint8_t origin_payload_type = pkt->get_payload_type();

    pkt->set_ssrc(m_rtp_ssrc);
    pkt->set_payload_type(m_payloadtype);

    // All packets arrive from the session sink's RtpSender packer, which
    // stamps millisecond dts timestamps for every source type; convert
    // ms -> clock rate unconditionally.
    double rtp_ts = pkt->get_timestamp();
    rtp_ts = rtp_ts * m_clock_rate / 1000.0;
    pkt->set_timestamp((uint32_t)rtp_ts);
    //update payload&ssrc in subscriber
    m_stream_ptr->on_send_rtp_packet(pkt);
    m_session->send_rtp_data_in_dtls(pkt->get_data(), pkt->get_data_length());
    // if( m_session->get_remote_info().to_string() != "::0" ){
    //     LOG_I("send subip:%s", m_session->get_remote_info().to_string().c_str() )
    // }
    pkt->set_ssrc(origin_ssrc);
    pkt->set_payload_type(origin_payload_type);
    return;
}

void RtcConsumer::handle_fb_rtp_nack(RtcpFbNack* nack_pkt) {
    m_stream_ptr->handle_fb_rtp_nack(nack_pkt);
}

void RtcConsumer::handle_rtcp_rr(RtcpRrPacket* rr_pkt) {
    m_stream_ptr->handle_rtcp_rr(rr_pkt);
}

void RtcConsumer::on_timer() {
    int64_t now_ms = (int64_t)now_millisec();
    m_stream_ptr->on_timer(now_ms);
}

void RtcConsumer::stream_send_rtcp(uint8_t* data, size_t len) {
    m_session->send_rtcp_data_in_dtls(data, len);
}

void RtcConsumer::stream_send_rtp(uint8_t* data, size_t len) {
    //TODO: need to replace mid by this->src_mid;
    m_session->send_rtp_data_in_dtls(data, len);
}

void RtcConsumer::request_keyframe() {
    m_room_cb->on_request_keyframe(m_pid, m_sid, m_rtp_ssrc);
}

void RtcConsumer::update_alive(int64_t now_ms) {
    m_room_cb->on_update_alive(m_roomId, m_uid, now_ms);
}

void RtcConsumer::set_remb_bitrate(int64_t bitrate) {
    m_remb_bitrate = bitrate;
}

bool RtcConsumerMgr::clear_trackrs(std::function<void(const std::string &pid, const std::string &sid)> _cbk) {
    for (auto item : m_mid2subscribers) {
        if (_cbk) {
            _cbk(item.second->get_publisher_id(), item.second->get_subscirber_id());
        }
    }

    m_mid2subscribers.clear();
    m_ssrc2subscribers.clear();
    m_pid2subscribers.clear();

    return true;
}

std::shared_ptr<RtcConsumer> RtcConsumerMgr::create_tracker(RtcConsumerCreateReq& _req){
    
    auto& media_info = _req.media_info;
    auto& m_roomId = _req.roomid;
    auto& m_uid = _req.uid;
    auto& remote_uid = _req.remote_uid;
    auto& pid = _req.pid;
    auto& room_cb = _req.room;

    std::shared_ptr<RtcConsumer> subscriber_ptr;
    auto mid_iter = m_mid2subscribers.find(media_info.mid);
    if (mid_iter != m_mid2subscribers.end()) {
        MS_THROW_ERROR("find subscriber mid:%d, the subscriber has existed.", media_info.mid);
    }

    subscriber_ptr = std::make_shared<RtcConsumer>(m_roomId, m_uid, remote_uid, pid, _req.session, media_info, room_cb);
    m_mid2subscribers.insert(std::make_pair(media_info.mid, subscriber_ptr));
    m_pid2subscribers.insert(std::make_pair(media_info.publisher_id, subscriber_ptr));
    m_ssrc2subscribers.insert(std::make_pair(subscriber_ptr->get_rtp_ssrc(), subscriber_ptr));
    return subscriber_ptr;
  
}


std::shared_ptr<RtcConsumer> RtcConsumerMgr::get_consumer(uint32_t ssrc){
    std::shared_ptr<RtcConsumer> subscriber_ptr;
    auto sub_iter = m_ssrc2subscribers.find(ssrc);
    if (sub_iter == m_ssrc2subscribers.end()) {
        return subscriber_ptr;
    }
    return sub_iter->second;
}
}