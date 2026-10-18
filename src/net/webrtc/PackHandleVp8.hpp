#ifndef VP8_PACK_HANDLE_HPP
#define VP8_PACK_HANDLE_HPP
#include "JitterbufferPub.hpp"
#include "PackHandlePub.hpp"
#include "RtpPacket.hpp"
#include "TimerInterf.hpp"
#include "MediaPkt.hpp"
#include <queue>
namespace nsMedia {
class PackHandleVp8 : public RtpHandlerI, public TimerInterface
{
public:
    PackHandleVp8(RtpCbkI* cb, EnvironmentBase* _env);
    virtual ~PackHandleVp8();

public:
    virtual void handle_rtp_pkt(RtpPktInfo::Ptr _pkt) override;

public:
    virtual void on_timer() override;

private:
    void clear_packet_buffer();
    void output_packet();

private:
    RtpCbkI* m_cb = nullptr;
    MediaPkt::Ptr m_buffer_pkt_ptr;
    bool m_init = false;
    int64_t m_last_seq = 0;
};
}
#endif