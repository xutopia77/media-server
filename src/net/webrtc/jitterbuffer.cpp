#include "jitterbuffer.hpp"
#include "timeex.hpp"
namespace nsMedia {
Jitterbuffer::Jitterbuffer(JitterbufferCbi* cb, EnvironmentBase* _env):TimerInterface(_env, 100)
                    , m_cb(cb) {

}

Jitterbuffer::~Jitterbuffer() {

}

void Jitterbuffer::input_rtp_packet(const std::string& roomId, const std::string& uid,
                            const std::string& media_type, const std::string& stream_type,
                            int clock_rate, RtpPkt* input_pkt) {
    int64_t extend_seq = 0;
    bool reset = false;
    bool first_pkt = false;

    if (!m_initFlag) {
        m_initFlag = true;
        init_seq(input_pkt);
        
        reset = true;
        first_pkt = true;
        extend_seq = input_pkt->get_seq();
    } else {
        bool bad_pkt = update_seq(input_pkt, extend_seq, reset);
        if (!bad_pkt) {
            return;
        }
        if (reset) {
            m_initFlag = false;
        }
    }

    std::shared_ptr<RtpPktInfo> pkt_info_ptr = std::make_shared<RtpPktInfo>(roomId,
                                                                                uid,
                                                                                media_type,
                                                                                stream_type,
                                                                                clock_rate,
                                                                                input_pkt,
                                                                                extend_seq);
    if (reset) {
        //if the rtc client is reset, call the reset callback which send pli
        report_lost(pkt_info_ptr);
    }

    //if it's the first packet, output the packet
    if (first_pkt || reset) {
        output_packet(pkt_info_ptr);
        return;
    }

    //if the seq is continued, output the packet
    if ((m_output_seq + 1) == extend_seq) {
        output_packet(pkt_info_ptr);

        //check the packet in map
        for (auto iter = m_rtp_packets_map.begin();
            iter != m_rtp_packets_map.end();
            ) {
            int64_t pkt_extend_seq = iter->first;
            if ((m_output_seq + 1) == pkt_extend_seq) {
                if (iter->second->m_media_type == "video") {
                    LOG_D("jitter buffer media type:%s, output seq(%d) in buffer queue",
                        iter->second->m_media_type.c_str(), pkt_extend_seq);
                }
                output_packet(iter->second);
                iter = m_rtp_packets_map.erase(iter);
                continue;
            }
            break;
        }
        return;
    } else if (extend_seq <= m_output_seq) {
        LOG_I("receive old seq:%d media type:%s", extend_seq, pkt_info_ptr->m_media_type.c_str());
        return;
    }
    m_rtp_packets_map[extend_seq] = pkt_info_ptr;
    if (pkt_info_ptr->m_media_type == "video") {
        LOG_D("Jitterbuffer media type:%s, packets queue len:%lu, pkt seq:%d, last output seq:%d",
            pkt_info_ptr->m_media_type.c_str(), m_rtp_packets_map.size(), pkt_info_ptr->m_extend_seq, m_output_seq);
    }

    check_timeout();

    return;
}

void Jitterbuffer::on_timer() {
    check_timeout();
}

void Jitterbuffer::check_timeout() {
    if (m_rtp_packets_map.empty()) {
        return;
    }
    int64_t now_ms = now_millisec();
    for(auto iter = m_rtp_packets_map.begin();
        iter != m_rtp_packets_map.end();) {
        std::shared_ptr<RtpPktInfo> pkt_info_ptr = iter->second;
        int64_t diff_t = now_ms - pkt_info_ptr->pkt->get_local_ms();

        if (diff_t > JITTER_BUFFER_TIMEOUT) {
            if (pkt_info_ptr->m_media_type == "video") {
                LOG_I("timeout output type:%s, seq:%d",
                    pkt_info_ptr->m_media_type.c_str(), pkt_info_ptr->m_extend_seq);
            }

            output_packet(pkt_info_ptr);
            iter = m_rtp_packets_map.erase(iter);
            report_lost(pkt_info_ptr);
            continue;
        }
        if ((m_output_seq + 1) == pkt_info_ptr->m_extend_seq) {
            output_packet(iter->second);
            iter = m_rtp_packets_map.erase(iter);
            continue;
        }
        iter++;
    }

    return;
}

void Jitterbuffer::report_lost(std::shared_ptr<RtpPktInfo> pkt_ptr) {
    int64_t now_ms = now_millisec();

    if (now_ms - m_report_lost_ts > 500) {
        m_report_lost_ts = now_ms;
        m_cb->rtp_packet_reset(pkt_ptr);
    }
    
}

void Jitterbuffer::output_packet(std::shared_ptr<RtpPktInfo> pkt_ptr) {
    m_output_seq = pkt_ptr->m_extend_seq;
    m_cb->rtp_packet_output(pkt_ptr);
    return;
}

void Jitterbuffer::init_seq(RtpPkt* input_pkt) {
    m_base_seq = input_pkt->get_seq();
    m_max_seq  = input_pkt->get_seq();
    bad_seq_  = RTP_SEQ_MOD + 1;   /* so seq == bad_seq is false */
    m_cycles   = 0;
}

bool Jitterbuffer::update_seq(RtpPkt* input_pkt, int64_t& extend_seq, bool& reset) {
    const int MAX_DROPOUT    = 3000;
    const int MAX_MISORDER   = 100;
    uint16_t seq = input_pkt->get_seq();
    //const int MIN_SEQUENTIAL = 2;

    uint16_t udelta = seq - m_max_seq;

    reset = false;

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
                init_seq(input_pkt);
                reset = true;
                extend_seq = m_cycles + seq;
                return true;
            } else {
                bad_seq_= (seq + 1) & (RTP_SEQ_MOD-1);
                return false;
            }
    } else {
        /* duplicate or reordered packet */
    }
    extend_seq = m_cycles + seq;
    return true;
}
}