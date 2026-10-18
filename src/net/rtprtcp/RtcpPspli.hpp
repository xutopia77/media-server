#ifndef RTCP_PS_PLI_HPP
#define RTCP_PS_PLI_HPP
#include "RtprtcpPub.hpp"
#include "RtcpFbPub.hpp"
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
class RtcpPspli
{
public:
    RtcpPspli() {
        memset(this->data, 0, sizeof(this->data));
        m_header = (RtcpFbCommonHeader*)(this->data);
        m_fb_header = (RtcpFbHeader*)(m_header + 1);

        //init field...
        m_header->version     = 2;
        m_header->padding     = 0;
        m_header->fmt         = (uint8_t)FB_PS_PLI;
        m_header->packet_type = (uint8_t)RTCP_PSFB;
        m_header->length      = _x_htons(2);
    }

    ~RtcpPspli() {
    }

    static RtcpPspli* parse(uint8_t* data, size_t len) {
        if (len != (sizeof(RtcpFbCommonHeader) + sizeof(RtcpFbHeader))) {
            return nullptr;
        }
        RtcpPspli* pkt = new RtcpPspli();
        memcpy(pkt->data, data, len);
        pkt->m_header = (RtcpFbCommonHeader*)(pkt->data);
        pkt->m_fb_header = (RtcpFbHeader*)(pkt->m_header + 1);

        return pkt;
    }

public:
    void set_sender_ssrc(uint32_t sender_ssrc) { m_fb_header->sender_ssrc = (uint32_t)_x_htonl(sender_ssrc);}
    void set_media_ssrc(uint32_t media_ssrc) { m_fb_header->media_ssrc = (uint32_t)_x_htonl(media_ssrc);}
    uint32_t get_sender_ssrc() { return (uint32_t)_x_ntohl(m_fb_header->sender_ssrc); }
    uint32_t get_media_ssrc() { return (uint32_t)_x_ntohl(m_fb_header->media_ssrc); }

    uint8_t* get_data() { return this->data; }
    size_t get_data_len() { return sizeof(RtcpFbCommonHeader) + sizeof(RtcpFbHeader); }

    std::string dump() {
        std::stringstream ss;
        
        ss << "rtcp ps feedback length:" << this->get_data_len();
        ss << ", sender ssrc:" << this->get_sender_ssrc();
        ss << ", media ssrc:" << this->get_media_ssrc() << "";
        return ss.str();
    }

private:
    uint8_t data[RTP_PACKET_MAX_SIZE];
    RtcpFbCommonHeader* m_header;
    RtcpFbHeader* m_fb_header;
};
}
#endif