#ifndef JITTER_BUFFER_HPP
#define JITTER_BUFFER_HPP

#include "RtpPacket.hpp"
#include "JitterbufferPub.hpp"
#include "TimerInterf.hpp"
#include <string>
#include <stdint.h>
#include <stddef.h>
#include <map>
#include <memory>
namespace nsMedia {
class Jitterbuffer : public TimerInterface
{
public:
    Jitterbuffer(JitterbufferCbi* cb, EnvironmentBase* _env);
    ~Jitterbuffer();

public:
    void input_rtp_packet(const std::string& roomId, const std::string& uid,
            const std::string& media_type, const std::string& stream_type,
            int clock_rate, RtpPkt* input_pkt);

public:
    virtual void on_timer() override;

private:
    void init_seq(RtpPkt* input_pkt);
    bool update_seq(RtpPkt* input_pkt, int64_t& extend_seq, bool& reset);
    void output_packet(std::shared_ptr<RtpPktInfo>);
    void check_timeout();
    void report_lost(std::shared_ptr<RtpPktInfo> pkt_ptr);

private:
    JitterbufferCbi* m_cb = nullptr;
    bool m_initFlag = false;
    uint16_t m_base_seq = 0;
    uint16_t m_max_seq  = 0;
    uint32_t bad_seq_  = RTP_SEQ_MOD + 1;   /* so seq == bad_seq is false */
    uint32_t m_cycles   = 0;
    std::map<int64_t, std::shared_ptr<RtpPktInfo>> m_rtp_packets_map;//key: extend_seq, value: rtp packet info

private:
    int64_t m_output_seq = 0;
    int64_t m_report_lost_ts = -1;
};
}
#endif