#ifndef JITTER_BUFFER_PUB_HPP
#define JITTER_BUFFER_PUB_HPP

#include "RtpPacket.hpp"
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <memory>
namespace nsMedia {
#define JITTER_BUFFER_TIMEOUT 600 //ms

class RtpPktInfo
{
public:
    using Ptr = std::shared_ptr<RtpPktInfo>;
    RtpPktInfo(const std::string& roomId, const std::string& uid,
            const std::string& media_type, const std::string& stream_type,
            int clock_rate, RtpPkt* input_pkt, int64_t extend_seq):m_roomId(roomId)
                                , m_uid(uid)
                                , m_media_type(media_type)
                                , m_stream_type(stream_type)
                                , m_extend_seq(extend_seq)
                                , m_clock_rate(clock_rate)
    {
        this->pkt = input_pkt->clone();
    }

    ~RtpPktInfo()
    {
        delete this->pkt;
        this->pkt = nullptr;
    }

public:
    std::string m_roomId;
    std::string m_uid;
    std::string m_media_type;//"video" or "audio"
    std::string m_stream_type;//"camera" or "screen"
    RtpPkt* pkt = nullptr;
    int64_t m_extend_seq = 0;
    int m_clock_rate     = 0;
};

class JitterbufferCbi
{
public:
    virtual void rtp_packet_reset(std::shared_ptr<RtpPktInfo> pkt_ptr) = 0;
    virtual void rtp_packet_output(std::shared_ptr<RtpPktInfo> pkt_ptr) = 0;
};
}
#endif