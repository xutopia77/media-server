#ifndef RTP_STREAM_HPP
#define RTP_STREAM_HPP
#include "utils/StreamStatics.hpp"
#include "utils/timeex.hpp"
#include "net/rtprtcp/RtpPacket.hpp"
#include "net/rtprtcp/RtcpSr.hpp"
#include "NackGenerator.hpp"
#include "RtcStreamPub.hpp"
#include "json.hpp"

#include <stdint.h>
#include <stddef.h>
#include <string>
namespace nsMedia {
using json = nlohmann::json;

class RtpRecvStream : public NackGeneratorCallbackInterface
{
public:
    RtpRecvStream(RtcStreamCallback* cb, EnvironmentBase* _env, std::string media_type,
        uint32_t ssrc, uint8_t payloadtype, bool is_rtx, int clock_rate);
    virtual ~RtpRecvStream();

public:
    void on_handle_rtp(RtpPkt* pkt);
    void on_handle_rtx_packet(RtpPkt* pkt);
    void on_handle_rtcp_sr(RtcpSrPacket* sr_pkt);

public:
    virtual void generate_nacklist(const std::vector<uint16_t>& seq_vec) override;
    
public:
    void on_timer(int64_t now_ms);
    void set_rtx_ssrc(uint32_t ssrc) {m_rtx_ssrc = ssrc;}
    void set_rtx_payloadtype(uint8_t type) {m_rtx_payloadtype = type;}
    int64_t get_expected_packets();
    int64_t get_packet_lost();
    void update_rtt(int64_t rtt);
    void get_statics(json& json_data);

private:
    void init_seq(uint16_t seq);
    void update_seq(uint16_t seq);
    void generate_jitter(uint32_t rtp_timestamp, int64_t recv_pkt_ms);

private:
    void send_rtcp_rr();

private:
    RtcStreamCallback* m_cb = nullptr;
    std::string m_media_type;
    uint32_t m_ssrc           = 0;
    uint32_t m_rtx_ssrc       = 0;
    int m_clock_rate          = 0;
    uint8_t m_payloadtype     = 0;
    uint8_t m_rtx_payloadtype = 0;
    bool m_has_rtx            = false;

private:
    StreamStatics m_recv_statics;
    uint32_t m_jitter_q4    = 0;
    uint32_t m_jitter       = 0;
    uint32_t m_lsr          = 0;
    int64_t m_last_sr_ms    = 0;
    int64_t m_discard_count = 0;
    int64_t m_total_lost    = 0;
    int64_t m_expect_recv   = 0;
    int64_t m_last_recv     = 0;
    uint8_t m_frac_lost     = 0;
    double m_lost_percent   = 0.0;

private:
    int64_t m_rtt = 0;

private:
    bool m_first_pkt      = true;
    uint16_t m_base_seq   = 0;
    uint16_t m_max_seq    = 0;
    uint32_t bad_seq_    = RTP_SEQ_MOD + 1;   /* so seq == bad_seq is false */
    uint32_t m_cycles     = 0;
    int64_t m_last_pkt_ms = 0;
    int64_t m_last_rtp_ts = 0;

private://for rtcp sr
    NTP_TIMESTAMP m_ntp;//from rtcp sr
    uint32_t m_sr_ssrc      = 0;
    int64_t m_rtp_timestamp = 0;
    int64_t m_sr_local_ms   = 0;
    uint32_t m_pkt_count    = 0;
    uint32_t m_bytes_count  = 0;

private:
    NackGenerator* m_nack_handle = nullptr;

private:
    int64_t m_last_statics_ts   = 0;
    int64_t m_last_rtcp_send_ts = 0;
};
}
#endif
