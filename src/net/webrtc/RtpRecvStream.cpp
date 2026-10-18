#include "RtpRecvStream.hpp"
#include "timeex.hpp"
#include "net/rtprtcp/RtcpRr.hpp"
#include "net/rtprtcp/RtcpFbNack.hpp"
#include "utils/ByteCrypto.hpp"
#include "json.hpp"
#include <sstream>
namespace nsMedia {
using json = nlohmann::json;

RtpRecvStream::RtpRecvStream(RtcStreamCallback* cb, EnvironmentBase* _env, std::string media_type, uint32_t ssrc, uint8_t payloadtype,
                    bool is_rtx, int clock_rate):m_cb(cb)
        , m_media_type(media_type)
        , m_ssrc(ssrc)
        , m_clock_rate(clock_rate)
        , m_payloadtype(payloadtype)
        , m_has_rtx(is_rtx)
{
    memset(&m_ntp, 0, sizeof(NTP_TIMESTAMP));
    if (media_type == "video") {
        m_nack_handle = new NackGenerator(this, _env);
    } else {
        m_nack_handle = nullptr;
    }
    
    LOG_I("rtp stream construct media type:%s, ssrc:%u, payload type:%d, is rtx:%d, clock rate:%d",
        media_type.c_str(), ssrc, payloadtype, is_rtx, clock_rate);
}

RtpRecvStream::~RtpRecvStream()
{
    if (m_nack_handle) {
        delete m_nack_handle;
        m_nack_handle = nullptr;
    }
    LOG_I("rtp stream destruct media type:%s, ssrc:%u, payload type:%d, is rtx:%d, clock rate:%d",
        m_media_type.c_str(), m_ssrc, m_payloadtype, m_has_rtx, m_clock_rate);
}

//rfc3550: A.1 RTP Data Header Validity Checks
void RtpRecvStream::init_seq(uint16_t seq) {
    m_base_seq = seq;
    m_max_seq  = seq;
    bad_seq_  = RTP_SEQ_MOD + 1;   /* so seq == bad_seq is false */
    m_cycles   = 0;
}

//rfc3550: A.1 RTP Data Header Validity Checks
void RtpRecvStream::update_seq(uint16_t seq) {
    const int MAX_DROPOUT    = 3000;
    const int MAX_MISORDER   = 100;
    //const int MIN_SEQUENTIAL = 2;

    uint16_t udelta = seq - m_max_seq;

    if (udelta < MAX_DROPOUT) {
        /* in order, with permissible gap */
        if (seq < m_max_seq) {
            /*
             * Sequence number wrapped - count another 64K cycle.
             */
            m_cycles += RTP_SEQ_MOD;
        }
        m_max_seq = seq;
    } else if (udelta <= RTP_SEQ_MOD - MAX_MISORDER) {
           /* the sequence number made a very large jump */
           if (seq == bad_seq_) {
               /*
                * Two sequential packets -- assume that the other side
                * restarted without telling us so just re-sync
                * (i.e., pretend this was the first packet).
                */
               init_seq(seq);
           }
           else {
               bad_seq_= (seq + 1) & (RTP_SEQ_MOD-1);
               m_discard_count++;
               return;
           }
    } else {
        /* duplicate or reordered packet */
    }
}

int64_t RtpRecvStream::get_expected_packets() {
    return m_cycles + m_max_seq - bad_seq_ + 1;
}

void RtpRecvStream::on_timer(int64_t now_ms) {
    const int64_t STATICS_TIMEOUT    = 2500;
    const int64_t VIDEO_RTCP_TIMEOUT = 400;
    const int64_t AUDIO_RTCP_TIMEOUT = 2000;

    if (m_last_statics_ts == 0) {
        m_last_statics_ts = now_ms;
    } else {
        if ((now_ms - m_last_statics_ts) > STATICS_TIMEOUT) {
            size_t fps;
            size_t speed = m_recv_statics.bytes_per_second((int64_t)now_millisec(), fps);

            m_last_statics_ts = now_ms;
        
            LOG_D("rtc receive mediatype:%s, ssrc:%u, payloadtype:%d, is_rtx:%d, speed(bytes/s):%lu, fps:%lu",
                m_media_type.c_str(), m_ssrc, m_payloadtype, m_has_rtx, speed, fps);
        }
    }

    if (m_last_rtcp_send_ts == 0) {
        m_last_rtcp_send_ts = now_ms;
    } else {
        bool rtcp_flag = false;
        uint32_t rand_number = ByteCrypto::get_random_uint(5, 15);
        float ratio = rand_number / 10.0;

        if (m_media_type == "video") {
            rtcp_flag = ((now_ms - m_last_rtcp_send_ts) * ratio > VIDEO_RTCP_TIMEOUT);
        } else {
            rtcp_flag = ((now_ms - m_last_rtcp_send_ts) * ratio > AUDIO_RTCP_TIMEOUT);
        }
        if (rtcp_flag) {
            m_last_rtcp_send_ts = now_ms;
            send_rtcp_rr();
        }
    }
}

void RtpRecvStream::on_handle_rtcp_sr(RtcpSrPacket* sr_pkt) {
    int64_t now_ms = now_millisec();

    m_sr_ssrc       = sr_pkt->get_ssrc();
    m_ntp.ntp_sec   = sr_pkt->get_ntp_sec();
    m_ntp.ntp_frac  = sr_pkt->get_ntp_frac();
    m_rtp_timestamp = (int64_t)sr_pkt->get_rtp_timestamp();
    m_sr_local_ms   = now_ms;
    m_pkt_count     = sr_pkt->get_pkt_count();
    m_bytes_count   = sr_pkt->get_bytes_count();

    m_last_sr_ms = now_ms;
    m_lsr = ((m_ntp.ntp_sec & 0xffff) << 16) | (m_ntp.ntp_frac & 0xffff);
}

void RtpRecvStream::send_rtcp_rr() {
    RtcpRrPacket* rr = new RtcpRrPacket();
    uint32_t highest_seq = (uint32_t)(m_max_seq + m_cycles);
    uint32_t dlsr = 0;
    size_t data_len = 0;

    if (m_last_sr_ms > 0) {
        double diff_t = (double)(now_millisec() - m_last_sr_ms);
        double dlsr_float = diff_t / 1000 * 65535;

        dlsr = (uint32_t)dlsr_float;
        //LOG_I("send_rtcp_rr ssrc:%u, diff_t:%f, dlsr_float:%f, dlsr:%u",
        //    m_ssrc, diff_t, dlsr_float, dlsr);
    }
    
    (void)get_packet_lost();

    rr->set_reporter_ssrc(1);
    rr->set_reportee_ssrc(m_ssrc);
    rr->set_fraclost(m_frac_lost);
    rr->set_cumulative_lost(m_total_lost);
    rr->set_highest_seq(highest_seq);
    rr->set_jitter(m_jitter);
    rr->set_lsr(m_lsr);
    rr->set_dlsr(dlsr);

    uint8_t* data = rr->get_data(data_len);

    //LOG_I("send media type(%s) %s", m_media_type.c_str(), rr->dump().c_str());

    m_cb->stream_send_rtcp(data, data_len);

    delete rr;
}

int64_t RtpRecvStream::get_packet_lost() {
    int64_t expected = get_expected_packets();
    int64_t recv_count = (int64_t)m_recv_statics.get_count();

    int64_t expected_interval = expected - m_expect_recv;
    m_expect_recv = expected;

    int64_t recv_interval = recv_count - m_last_recv;
    if (m_last_recv <= 0) {
        m_last_recv = recv_count;
        return 0;
    }
    m_last_recv = recv_count;

    if ((expected_interval <= 0) || (recv_interval <= 0)) {
        m_frac_lost = 0;
    } else {
        //LOG_I("expected_interval:%ld, recv_interval:%ld, ssrc:%u, media:%s",
        //    expected_interval, recv_interval, m_ssrc, m_media_type.c_str());
        m_total_lost += expected_interval - recv_interval;
        m_frac_lost = std::round((double)((expected_interval - recv_interval) * 256) / expected_interval);
        m_lost_percent = (expected_interval - recv_interval) / expected_interval;
    }

    return m_total_lost;
}

void RtpRecvStream::generate_jitter(uint32_t rtp_timestamp, int64_t recv_pkt_ms) {
    if (m_clock_rate <= 0) {
        MS_THROW_ERROR("clock rate(%d) is invalid", m_clock_rate);
    }
    if ((m_last_pkt_ms == 0) || (m_last_rtp_ts == 0)) {
        return;
    }
    int64_t receive_diff_ms = recv_pkt_ms - m_last_pkt_ms;
    uint32_t receive_diff_rtp = static_cast<uint32_t>((receive_diff_ms * m_clock_rate) / 1000);
    int32_t time_diff_samples = receive_diff_rtp - (rtp_timestamp - m_last_rtp_ts);
    time_diff_samples = std::abs(time_diff_samples);

    // lib_jingle sometimes deliver crazy jumps in TS for the same stream.
    // If this happens, don't update jitter value. Use 5 secs video frequency
    // as the threshold.
    if (time_diff_samples < 450000) {
        // Note we calculate in Q4 to avoid using float.
        int32_t jitter_diff_q4 = (time_diff_samples << 4) - m_jitter_q4;
        m_jitter_q4 += ((jitter_diff_q4 + 8) >> 4);
        m_jitter = m_jitter_q4 >> 4;
    }
    return;
}

void RtpRecvStream::on_handle_rtp(RtpPkt* pkt) {
    m_recv_statics.update(pkt->get_data_length(), pkt->get_local_ms());

    if (m_first_pkt) {
        init_seq(pkt->get_seq());
        m_first_pkt = false;
    } else {
        update_seq(pkt->get_seq());
    }

    generate_jitter(pkt->get_timestamp(), pkt->get_local_ms());
    m_last_pkt_ms = pkt->get_local_ms();
    m_last_rtp_ts = pkt->get_timestamp();

    if (m_media_type == "video" && m_nack_handle) {
        LOG_T("receive video pkt ssrc:%u, seq:%d\n", pkt->get_ssrc(), pkt->get_seq());
        m_nack_handle->update_nacklist(pkt);
    }
    return;
}

void RtpRecvStream::on_handle_rtx_packet(RtpPkt* pkt) {
    m_recv_statics.update(pkt->get_data_length(), pkt->get_local_ms());
    pkt->rtx_demux(m_ssrc, m_payloadtype);

    //update sequence after rtx demux
    update_seq(pkt->get_seq());

    if (m_media_type == "video" && m_nack_handle) {
        LOG_D("++++ receive video rtx pkt ssrc:%u, seq:%d", pkt->get_ssrc(), pkt->get_seq());
        m_nack_handle->update_nacklist(pkt);
    }
    return;
}

void RtpRecvStream::update_rtt(int64_t rtt) {
    m_rtt = rtt;
    if (m_nack_handle) {
        m_nack_handle->update_rtt(rtt);
    }
}

void RtpRecvStream::generate_nacklist(const std::vector<uint16_t>& seq_vec) {
    RtcpFbNack* nack_pkt = new RtcpFbNack(0, m_ssrc);
    nack_pkt->insert_seq_list(seq_vec);

    m_cb->stream_send_rtcp(nack_pkt->get_data(), nack_pkt->get_len());

    delete nack_pkt;
}

void RtpRecvStream::get_statics(json& json_data) {
    size_t fps;
    size_t speed = m_recv_statics.bytes_per_second((int64_t)now_millisec(), fps);

    json_data["bps"]       = speed * 8;
    json_data["fps"]       = fps;
    json_data["count"]     = m_recv_statics.get_count();
    json_data["bytes"]     = m_recv_statics.get_bytes();
    json_data["jitter"]    = m_jitter;
    json_data["lostper"]   = m_lost_percent;
    json_data["losttotal"] = m_total_lost;
    return;
}
}