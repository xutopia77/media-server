#ifndef RTP_SEND_STREAM_HPP
#define RTP_SEND_STREAM_HPP

#include "net/rtprtcp/RtpPacket.hpp"
#include "net/rtprtcp/RtcpSr.hpp"
#include "net/rtprtcp/RtcpFbNack.hpp"
#include "net/rtprtcp/RtcpRr.hpp"
#include "utils/StreamStatics.hpp"
#include "utils/timeex.hpp"
#include "RtcStreamPub.hpp"
#include "json.hpp"
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <map>
namespace nsMedia {

using json = nlohmann::json;

typedef struct NACK_PACKET_S {
    uint32_t last_sent_timestamp;
    int sent_count;
    RtpPkt* packet;
} NACK_PACKET;

class RtpSendStream
{
public:
    RtpSendStream(const std::string& media_type, bool nack_enable, RtcStreamCallback* cb);
    ~RtpSendStream();

public:
    void set_rtp_payload_type(uint8_t payload_type) {m_rtp_payload_type = payload_type;}
    uint8_t get_rtp_payload_type() { return m_rtp_payload_type; }

    void set_rtx_payload_type(uint8_t payload_type) {m_rtx_payload_type = payload_type;}
    uint8_t get_rtx_payload_type() { return m_rtx_payload_type; }
    
    void set_clock(int clock) { m_clock = clock; }
    int get_clock() { return m_clock; }

    void set_rtp_ssrc(uint32_t ssrc) { m_rtp_ssrc = ssrc; }
    uint32_t get_rtp_ssrc() { return m_rtp_ssrc; }

    void set_rtx_ssrc(uint32_t ssrc) { m_rtx_ssrc = ssrc; }
    uint32_t get_rtx_ssrc() { return m_rtx_ssrc; }

    void get_statics(json& json_data);

public:
    void on_timer(int64_t now_ms);

public:
    void on_send_rtp_packet(RtpPkt* pkt);
    void handle_fb_rtp_nack(RtcpFbNack* nack_pkt);
    void handle_rtcp_rr(RtcpRrPacket* rr_pkt);

    RtcpSrPacket* get_rtcp_sr(int64_t now_ms);

private:
    void save_buffer(RtpPkt* pkt);
    void clear_buffer();

private:
    std::string m_media_type;
    uint32_t m_rtp_ssrc        = 0;
    uint32_t m_rtx_ssrc        = 0;
    uint8_t m_rtp_payload_type = 0;
    uint8_t m_rtx_payload_type = 0;
    int m_clock                = 0;
    bool m_nack_enable         = false;
    RtcStreamCallback* m_cb  = nullptr;

private:
    std::map<uint16_t, NACK_PACKET> m_rtp_buffer_map;
    uint16_t m_first_seq = 0;

private:
    StreamStatics m_send_statics;
    int64_t m_last_statics_ms = 0;

private:
    uint32_t m_last_sr_rtp_ts = 0;
    NTP_TIMESTAMP m_last_sr_ntp_ts;
    float m_rtt     = RTT_DEFAULT * 1.0;
    float m_avg_rtt = 0;

private://for rtcp rr
    float m_lost_rate     = 0.0;
    uint32_t m_lost_total = 0;
    uint32_t m_jitter     = 0;

private:
    int64_t m_last_send_rtcp_ts = 0;
};
}
#endif