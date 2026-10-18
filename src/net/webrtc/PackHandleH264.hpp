#ifndef H264_PACK_HANDLE_HPP
#define H264_PACK_HANDLE_HPP
#include "PackHandlePub.hpp"
#include "RtpPacket.hpp"
#include "TimerInterf.hpp"
#include <queue>
namespace nsMedia {
class PackHandleH264 : public RtpHandlerI, public TimerInterface
{
public:
    PackHandleH264(RtpCbkI* cb, EnvironmentBase* _env);
    virtual ~PackHandleH264();

public:
    virtual void handle_rtp_pkt(std::shared_ptr<RtpPktInfo> pkt_ptr) override;

public:
    virtual void on_timer() override;
    
private:
    void get_startend_bit(RtpPkt* pkt, bool& start, bool& end);
    void reset_rtp_fua();
    bool demux_fua(MediaPkt::Ptr h264_pkt_ptr, int64_t& timestamp);
    bool demux_stapA(std::shared_ptr<RtpPktInfo>);
    bool parse_stapA_offsets(const uint8_t* data, size_t data_len, std::vector<size_t> &offsets);
    void check_fua_timeout();
    void report_lost(std::shared_ptr<RtpPktInfo> pkt_ptr);
    
private:
    bool m_initFlag  = false;
    bool m_startFlag = false;
    bool m_end_flag   = false;
    int64_t m_last_extend_seq = 0;
    std::deque<std::shared_ptr<RtpPktInfo>> m_packets_queue;
    RtpCbkI* m_cb = nullptr;
    int64_t m_report_lost_ts = -1;
};
}
#endif