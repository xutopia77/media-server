#include "RtpSendStream.hpp"
#include "RtcStreamPub.hpp"
#include "utils/StreamStatics.hpp"
#include "utils/timeex.hpp"
#include "utils/ByteCrypto.hpp"
#include <stddef.h>
#include "json.hpp"
#include <sstream>
#include <Dvr.h>
namespace nsMedia {

using json = nlohmann::json;

static const size_t RTP_VIDEO_BUFFER_MAX = 800;
static const size_t RTP_AUDIO_BUFFER_MAX = 100;

RtpSendStream::RtpSendStream(const std::string& media_type, bool nack_enable,
                        RtcStreamCallback* cb):m_media_type(media_type)
                                                , m_nack_enable(nack_enable)
                                                , m_cb(cb)
{
}

RtpSendStream::~RtpSendStream() {
    clear_buffer();
}

void RtpSendStream::get_statics(json& json_data) {
    size_t fps;
    size_t speed = m_send_statics.bytes_per_second((int64_t)now_millisec(), fps);

    json_data["bps"] = speed * 8;
    json_data["fps"] = fps;
    json_data["count"] = m_send_statics.get_count();
    json_data["bytes"] = m_send_statics.get_bytes();

    json_data["rtt"] = m_avg_rtt;
    json_data["lostrate"] = m_lost_rate;
    json_data["losttotal"] = m_lost_total;
    json_data["jitter"] = m_jitter;

    return;
}

void RtpSendStream::save_buffer(RtpPkt* input_pkt) {
    uint16_t seq = input_pkt->get_seq();
    size_t buffer_max = (m_media_type == "video") ? RTP_VIDEO_BUFFER_MAX : RTP_AUDIO_BUFFER_MAX;
    NACK_PACKET nack_pkt;

    RtpPkt* pkt = input_pkt->clone();

    nack_pkt.last_sent_timestamp = 0;
    nack_pkt.sent_count          = 0;
    nack_pkt.packet              = pkt;

    auto iter = m_rtp_buffer_map.find(seq);
    if (iter != m_rtp_buffer_map.end()) {
        delete iter->second.packet;
        m_rtp_buffer_map.erase(iter);
    }

    if (m_rtp_buffer_map.empty()) {
        m_first_seq = seq;
    }
    m_rtp_buffer_map[seq] = nack_pkt;

    while(m_rtp_buffer_map.size() > buffer_max) {
        auto iter = m_rtp_buffer_map.find(m_first_seq);
        delete iter->second.packet;
        auto next_iter = m_rtp_buffer_map.erase(iter);
        if (next_iter == m_rtp_buffer_map.end()) {
            next_iter = m_rtp_buffer_map.begin();
        }
        m_first_seq = next_iter->first;
    }
}

void RtpSendStream::on_send_rtp_packet(RtpPkt* pkt) {
    m_send_statics.update(pkt->get_data_length(),  pkt->get_local_ms());

    pkt->set_payload_type(m_rtp_payload_type);
    pkt->set_ssrc(m_rtp_ssrc);

    if (m_nack_enable) {
        save_buffer(pkt);
    }

    std::string filename = "rtp_ssrc/rtc.send_ssrc_" + std::to_string(pkt->get_ssrc()) + ".rtp"; 
    Dvr::wr_block_by_rm_first(DVR_MAKE_FILE_NAME(filename), pkt->get_data(), pkt->get_data_length() );

    return;
}

void RtpSendStream::clear_buffer() {
    while (!m_rtp_buffer_map.empty())
    {
        auto iter = m_rtp_buffer_map.begin();
        delete iter->second.packet;
        m_rtp_buffer_map.erase(iter);
    }
}

void RtpSendStream::handle_fb_rtp_nack(RtcpFbNack* nack_pkt) {
    if (m_rtp_buffer_map.size() == 0) {
        return;
    }

    std::vector<uint16_t> lost_seqs = nack_pkt->get_lost_seqs();
    int64_t now_ms = now_millisec();
    auto first_iter = m_rtp_buffer_map.begin();
    auto last_iter = m_rtp_buffer_map.rbegin();

    std::stringstream ss;

    ss << "[";
    for (auto seq : lost_seqs) {
        ss << " " << seq;
    }
    ss << " ]";
    LOG_I("media ssrc:%u, nack lost seqs:%s, avg rtt:%.02f",
        nack_pkt->get_media_ssrc(), ss.str().c_str(), m_avg_rtt);
    for (auto seq : lost_seqs) {
        auto pkt_iter = m_rtp_buffer_map.find(seq);
        if (pkt_iter == m_rtp_buffer_map.end()) {
            LOG_E("the lost sequence(%d) is missed, first seq:%d, last seq:%d, size:%lu, hearder seq:%d, avg rtt:%.02f",
                seq, first_iter->first, last_iter->first, m_rtp_buffer_map.size(), m_first_seq, m_avg_rtt);
            continue;
        }
        if (pkt_iter->second.last_sent_timestamp == 0) {
            pkt_iter->second.last_sent_timestamp = now_ms;
            pkt_iter->second.sent_count = 1;
        } else {
            int64_t diff_t = now_ms - pkt_iter->second.last_sent_timestamp;
            if ((diff_t < m_avg_rtt) && (m_avg_rtt <= 150)) {
                LOG_W("resend is too often, seq:%d, diff:%ld",
                    pkt_iter->second.packet->get_seq(), diff_t);
                continue;
            }
            
            pkt_iter->second.sent_count++;
            if (pkt_iter->second.sent_count > RETRANSMIT_MAX_COUNT) {
                LOG_E("the lost sequence(%d) has been retransmited over times(%d), avg rtt:%.02f",
                        seq, pkt_iter->second.sent_count, m_avg_rtt);
                continue;
            }
            pkt_iter->second.last_sent_timestamp = now_ms;
        }
        m_cb->stream_send_rtp(pkt_iter->second.packet->get_data(),
                            pkt_iter->second.packet->get_data_length());
    }
}

RtcpSrPacket* RtpSendStream::get_rtcp_sr(int64_t now_ms) {
    RtcpSrPacket* sr_pkt = new RtcpSrPacket();

    m_last_sr_ntp_ts = millisec_to_ntp(now_ms);
    m_last_sr_rtp_ts = (uint32_t)(now_ms / 1000 * m_clock);

    sr_pkt->set_ssrc(m_rtp_ssrc);
    sr_pkt->set_ntp(m_last_sr_ntp_ts.ntp_sec, m_last_sr_ntp_ts.ntp_frac);
    sr_pkt->set_rtp_timestamp(m_last_sr_rtp_ts);
    sr_pkt->set_pkt_count(m_send_statics.get_count());
    sr_pkt->set_bytes_count(m_send_statics.get_bytes());

    return sr_pkt;
}

void RtpSendStream::handle_rtcp_rr(RtcpRrPacket* rr_pkt) {
    m_lost_total = rr_pkt->get_cumulative_lost();
    uint8_t frac_lost = rr_pkt->get_fraclost();
    m_lost_rate = (float)(frac_lost/256.0);
    m_jitter = rr_pkt->get_jitter();

    //RTT= RTP发送方本地时间 - RR中LSR - RR中DLSR
    uint32_t lsr = rr_pkt->get_lsr();
    uint32_t dlsr = rr_pkt->get_dlsr();

    if (lsr == 0) {
        m_rtt = RTT_DEFAULT;
        return;
    }
    int64_t now_ms = (int64_t)now_millisec();

    NTP_TIMESTAMP now_ntp = millisec_to_ntp(now_ms);
    uint32_t compact_ntp = (now_ntp.ntp_sec & 0x0000FFFF) << 16;

    compact_ntp |= (now_ntp.ntp_frac & 0xFFFF0000) >> 16;

    uint32_t rtt = 0;

    // If no Sender Report was received by the remote endpoint yet, ignore lastSr
    // and dlsr values in the Receiver Report.
    if (lsr && dlsr && (compact_ntp > dlsr + lsr)){
        rtt = compact_ntp - dlsr - lsr;
    }
    m_rtt = static_cast<float>(rtt >> 16) * 1000;
    m_rtt += (static_cast<float>(rtt & 0x0000FFFF) / 65536) * 1000;

    if (m_avg_rtt == 0.0) {
        m_avg_rtt = m_rtt;
    } else {
        m_avg_rtt += (m_rtt - m_avg_rtt) / 4.0;
    }
    LOG_D("handle rtcp rr media(%s), ssrc:%u, lost total:%u, lost rate:%.03f, jitter:%u, m_rtt:%.02f, avg rtt:%.02f",
        m_media_type.c_str(), m_rtp_ssrc, m_lost_total, m_lost_rate, m_jitter, m_rtt, m_avg_rtt);
}

void RtpSendStream::on_timer(int64_t now_ms) {
    const int64_t STATICS_TIMEOUT    = 2500;
    const int64_t VIDEO_RTCP_TIMEOUT = 800;
    const int64_t AUDIO_RTCP_TIMEOUT = 4000;

    if (m_last_statics_ms == 0) {
        m_last_statics_ms = now_ms;
    } else {
        if ((now_ms - m_last_statics_ms) > STATICS_TIMEOUT) {
            size_t fps;
            size_t speed = m_send_statics.bytes_per_second(now_ms, fps);

            m_last_statics_ms = now_ms;
        
            LOG_D("rtc send mediatype:%s, ssrc:%u, payloadtype:%d, speed(bytes/s):%lu, fps:%lu",
                m_media_type.c_str(), m_rtp_ssrc, m_rtp_payload_type, speed, fps);
        }
    }

    if (m_last_send_rtcp_ts == 0) {
        m_last_send_rtcp_ts = now_ms;
    } else {
        bool send_sr_flag = false;
        uint32_t rand_number = ByteCrypto::get_random_uint(5, 15);
        float ratio = rand_number / 10.0;

        if (m_media_type == "video") {
            send_sr_flag = ((now_ms - m_last_send_rtcp_ts) * ratio > VIDEO_RTCP_TIMEOUT);
        } else {
            send_sr_flag = ((now_ms - m_last_send_rtcp_ts) * ratio > AUDIO_RTCP_TIMEOUT);
        }
        if (send_sr_flag) {
            m_last_send_rtcp_ts = now_ms;

            RtcpSrPacket* sr_pkt = get_rtcp_sr(now_ms);
    
            LOG_T("rtcp sr ssrc:%u, ntp sec:%u, ntp frac:%u, rtp ts:%u\n",
                sr_pkt->get_ssrc(), sr_pkt->get_ntp_sec(), sr_pkt->get_ntp_frac(),
                sr_pkt->get_rtp_timestamp());
            m_cb->stream_send_rtcp(sr_pkt->get_data(), sr_pkt->get_data_len());
            delete sr_pkt;
        }
    }

}
}