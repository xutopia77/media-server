#ifndef RTCP_RR_HPP
#define RTCP_RR_HPP
#include "RtprtcpPub.hpp"
#include "logger.hpp"
#include "ByteStream.hpp"
#include "stringex.hpp"
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <cstring>
#include <arpa/inet.h>
#include <sstream>
namespace nsMedia {
/*
        0                   1                   2                   3
        0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
header |V=2|P|    RC   |   PT=RR=201   |             length            |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |                 SSRC_1 (reporter ssrc)                        |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
report |                 SSRC_2 (reportee ssrc)                        |
block  +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
  1    | fraction lost |       cumulative number of packets lost       |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |           extended highest sequence number received           |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |                      interarrival jitter                      |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |                         last SR (LSR)                         |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |                   delay since last SR (DLSR)                  |
       +=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+
*/

typedef struct rtcp_rr_header_s {
    uint32_t reporter_ssrc;
    uint32_t reportee_ssrc;
    uint32_t loss_fraction : 8;
    uint32_t cumulative_lost : 24;
    uint32_t highest_seq;
    uint32_t jitter;
    uint32_t lsr;//Last sender report timestamp
    uint32_t dlsr;//delay since last sender report
} RtcpRrHeader;

class RtcpRrPacket
{
public:
    RtcpRrPacket() {
        memset(this->data, 0, sizeof(this->data));
        this->m_rtcp_header = (RtcpCommonHeader*)(this->data);
        this->m_header      = (RtcpRrHeader*)(this->m_rtcp_header + 1);
    }

    RtcpRrPacket(RtcpCommonHeader* rtcp_header) {
        memcpy(this->data, (uint8_t*)rtcp_header, sizeof(RtcpCommonHeader) + sizeof(RtcpRrHeader));
        this->m_rtcp_header = (RtcpCommonHeader*)this->data;
        this->m_header      = (RtcpRrHeader*)(this->m_rtcp_header + 1);
    }

    ~RtcpRrPacket() {

    }

public:
    static RtcpRrPacket* parse(uint8_t* data, size_t len) {
        if (len != (sizeof(RtcpCommonHeader) + sizeof(RtcpRrHeader))) {
            MS_THROW_ERROR("rtcp sr len(%lu) error", len);
        }
        RtcpCommonHeader* rtcp_header = (RtcpCommonHeader*)data;

        return new RtcpRrPacket(rtcp_header);
    }

public:
    uint32_t get_reporter_ssrc() {
        return _x_ntohl(m_header->reporter_ssrc);
    }

    void set_reporter_ssrc(uint32_t ssrc) {
        m_header->reporter_ssrc = (uint32_t)_x_htonl(ssrc);
    }

    uint32_t get_reportee_ssrc() {
        return _x_ntohl(m_header->reportee_ssrc);
    }

    void set_reportee_ssrc(uint32_t ssrc) {
        m_header->reportee_ssrc = (uint32_t)_x_htonl(ssrc);
    }

    uint32_t get_highest_seq() {
        return _x_ntohl(m_header->highest_seq);
    }

    void set_highest_seq(uint32_t highest_seq) {
        m_header->highest_seq = (uint32_t)_x_htonl(highest_seq);
    }

    uint8_t get_fraclost() {
        uint8_t* p = (uint8_t*)m_header;
        p += 4 + 4;
        return *p;
    }

    void set_fraclost(uint8_t fraclost) {
        uint8_t* p = (uint8_t*)m_header;
        p += 4 + 4;
        *p = fraclost;
    }

    uint32_t get_cumulative_lost() {
        uint8_t* p = (uint8_t*)m_header;
        p += 4 + 4 + 1;
        return read_3bytes(p);
    }

    void set_cumulative_lost(uint32_t cumulative_lost) {
        uint8_t* p = (uint8_t*)m_header;
        p += 4 + 4 + 1;

        write_3bytes(p, cumulative_lost);
    }

    uint32_t get_jitter() {
        return (uint32_t)_x_ntohl(m_header->jitter);
    }

    void set_jitter(uint32_t jitter) {
        m_header->jitter = (uint32_t)_x_htonl(jitter);
    }

    uint32_t get_lsr() {
        return (uint32_t)_x_ntohl(m_header->lsr);
    }

    void set_lsr(uint32_t lsr) {
        m_header->lsr = (uint32_t)_x_htonl(lsr);
    }

    uint32_t get_dlsr() {
        return (uint32_t)_x_ntohl(m_header->dlsr);
    }

    void set_dlsr(uint32_t dlsr) {
        m_header->dlsr = (uint32_t)_x_htonl(dlsr);
    }

    uint8_t* get_data(size_t& data_len) {
        data_len = sizeof(RtcpCommonHeader) + sizeof(RtcpRrHeader);
        RtcpCommonHeader* rtcp_header = (RtcpCommonHeader*)this->data;
        rtcp_header->version     = 2;
        rtcp_header->padding     = 0;
        // One report block is always appended after the reporter ssrc.
        rtcp_header->count       = 1;
        rtcp_header->packet_type = RTCP_RR;
        // The length field counts 32-bit words minus one. The byte swap
        // must cover the final value; subtracting after htons() corrupts
        // the field and breaks the remote compound-packet parser.
        rtcp_header->length      = _x_htons(data_len/4 - 1);
        
        return (uint8_t*)this->data;
    }

    std::string dump() {
        std::stringstream ss;

        ss << "rtcp receive reporter ssrc:" << this->get_reporter_ssrc()
           << ", reportee ssrc:" << this->get_reportee_ssrc()
           << ", frac lost:" << (int)this->get_fraclost()
           << "(" << (float)this->get_fraclost()/256.0 << ")"
           << ", cumulative lost:" << (int)this->get_cumulative_lost() << ", highest sequence:" << this->get_highest_seq()
           << ", jitter:" << this->get_jitter() << ", lsr:" << this->get_lsr() << ", dlsr:" << this->get_dlsr() << "\r\n";

        std::string data_str = data_to_string(this->data, sizeof(RtcpCommonHeader) + sizeof(RtcpRrHeader));
        ss << "data bytes:" << "\r\n";
        ss << data_str << "\r\n";

        return ss.str();
    }

private:
    RtcpCommonHeader* m_rtcp_header = nullptr;
    RtcpRrHeader* m_header          = nullptr;
    uint8_t data[1500];
};
}
#endif