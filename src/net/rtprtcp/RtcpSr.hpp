#ifndef RTCP_SR_HPP
#define RTCP_SR_HPP
#include "logger.hpp"
#include "RtprtcpPub.hpp"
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
header |V=2|P|    RC   |   PT=SR=200   |             length            |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |                         SSRC of sender                        |
       +=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+
sender |              NTP timestamp, most significant word             |
info   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |             NTP timestamp, least significant word             |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |                         RTP timestamp                         |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |                     sender's packet count                     |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |                      sender's octet count                     |
       +=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+
*/

typedef struct rtcp_sr_header_s {
    uint32_t ssrc;
    uint32_t ntp_sec;
    uint32_t ntp_frac;
    uint32_t rtp_timestamp;
    uint32_t pkt_count;
    uint32_t bytes_count;
} RtcpSrHeader;

class RtcpSrPacket
{
public:
    RtcpSrPacket(RtcpCommonHeader* rtcp_header) {
        memcpy(this->data, (uint8_t*)rtcp_header, sizeof(RtcpCommonHeader) + sizeof(RtcpSrHeader));
        this->m_rtcp_header = (RtcpCommonHeader*)(this->data);
        this->m_header      = (RtcpSrHeader*)(this->data + sizeof(RtcpCommonHeader));
    }

    RtcpSrPacket() {
        memset(this->data, 0, sizeof(this->data));
        m_rtcp_header = (RtcpCommonHeader*)(this->data);
        m_rtcp_header->version     = 2;
        m_rtcp_header->padding     = 0;
        m_rtcp_header->count       = 0;
        m_rtcp_header->packet_type = (uint8_t)RTCP_SR;
        m_rtcp_header->length      = (uint32_t)_x_htons(sizeof(RtcpSrHeader)/sizeof(uint32_t));
        this->m_header             = (RtcpSrHeader*)(this->data + sizeof(RtcpCommonHeader));
    }

    ~RtcpSrPacket() {

    }

    void set_ssrc(uint32_t ssrc) {
        m_header->ssrc = (uint32_t)_x_htonl(ssrc);
    }

    uint32_t get_ssrc() {
        return _x_ntohl(m_header->ssrc);
    }

    void set_ntp(uint32_t ntp_sec, uint32_t ntp_frac) {
        m_header->ntp_sec  = (uint32_t)_x_htonl(ntp_sec);
        m_header->ntp_frac = (uint32_t)_x_htonl(ntp_frac);
    }

    uint32_t get_ntp_sec() {
        return _x_ntohl(m_header->ntp_sec);
    }

    uint32_t get_ntp_frac() {
        return _x_ntohl(m_header->ntp_frac);
    }

    void set_rtp_timestamp(uint32_t ts) {
        m_header->rtp_timestamp = (uint32_t)_x_htonl(ts);
    }

    uint32_t get_rtp_timestamp() {
        return _x_ntohl(m_header->rtp_timestamp);
    }

    void set_pkt_count(uint32_t pkt_count) {
        m_header->pkt_count = (uint32_t)_x_htonl(pkt_count);
    }

    uint32_t get_pkt_count() {
        return _x_ntohl(m_header->pkt_count);
    }

    void set_bytes_count(uint32_t bytes_count) {
        m_header->bytes_count = (uint32_t)_x_htonl(bytes_count);
    }

    uint32_t get_bytes_count() {
        return _x_ntohl(m_header->bytes_count);
    }

public:
    static RtcpSrPacket* parse(uint8_t* data, size_t len) {
        if (len != (sizeof(RtcpCommonHeader) + sizeof(RtcpSrHeader))) {
            MS_THROW_ERROR("rtcp sr len(%lu) error", len);
        }
        RtcpCommonHeader* rtcp_header = (RtcpCommonHeader*)data;

        return new RtcpSrPacket(rtcp_header);
    }

    uint8_t* serial(size_t& ret_len) {
        uint8_t* ret_data = this->data;
        ret_len = sizeof(RtcpCommonHeader) + sizeof(RtcpSrHeader);

        return ret_data;
    }

    std::string dump() {
        std::stringstream ss;

        ss << "rtcp version:" << (int)m_rtcp_header->version << ", pad:" << (int)m_rtcp_header->padding
           << ", rc:" << (int)m_rtcp_header->count << ", rtcp type:" << (int)m_rtcp_header->packet_type
           << ", length:" << (int)m_rtcp_header->length << "\r\n";
        ss << "  ssrc:" << m_header->ssrc << ", ntp sec:" << m_header->ntp_sec << ", ntp frac:"
           << m_header->ntp_frac << ", rtp timestamp:" << m_header->rtp_timestamp
           << ", packet count:" << m_header->pkt_count << ", bytes:"
           << m_header->bytes_count << "\r\n";

        return ss.str();
    }

    uint8_t* get_data() { return this->data; }
    size_t get_data_len() { return sizeof(RtcpCommonHeader) + sizeof(RtcpSrHeader); }

private:
    RtcpCommonHeader* m_rtcp_header = nullptr;
    RtcpSrHeader* m_header          = nullptr;
    uint8_t data[1500];
};
}
#endif