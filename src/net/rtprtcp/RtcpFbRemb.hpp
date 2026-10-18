#ifndef RTCP_FB_REMB_HPP
#define RTCP_FB_REMB_HPP
#include "RtprtcpPub.hpp"
#include "RtcpFbPub.hpp"
#include "utils/ByteStream.hpp"
#include "utils/logger.hpp"
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>
namespace nsMedia {
#define REMB_ASCII 0x52454D42 //REMB

/*
    0                   1                   2                   3
    0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |V=2|P| FMT=15  |   PT=206      |             length            |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |                  SSRC of packet sender                        |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |                  SSRC of media source                         |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |  Unique identifier 'R' 'E' 'M' 'B'                            |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |  Num SSRC     | BR Exp    |  BR Mantissa                      |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |   SSRC feedback                                               |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |  ...                                                          |
*/

typedef struct rtcpfb_remb_block_s
{
    uint8_t unique_identifier[4];
    uint8_t ssrc_num;
    uint8_t br_exp;
    uint16_t br_mantissa;
} RtcpFbRembBlock;

// Receiver Estimated Max Bitrate
class RtcpFbRemb
{
public:
    RtcpFbRemb(uint32_t sender_ssrc, uint32_t media_ssrc): m_sender_ssrc(sender_ssrc)
                                                        , m_media_ssrc(media_ssrc)
    {
        memset(m_data, 0, sizeof(m_data));

        m_header = (RtcpFbCommonHeader*)m_data;
        m_header->version     = 2;
        m_header->padding     = 0;
        m_header->fmt         = FB_PS_AFB;
        m_header->packet_type = RTCP_PSFB;
        m_header->length      = 0;//update in serial.

        m_fb_header = (RtcpFbHeader*)(m_header + 1);
        m_fb_header->sender_ssrc = _x_htonl(m_sender_ssrc);
        m_fb_header->media_ssrc  = _x_htonl(m_media_ssrc);

        m_remb_block = (RtcpFbRembBlock*)(m_fb_header + 1);
        m_remb_block->unique_identifier[0] = 'R';
        m_remb_block->unique_identifier[1] = 'E';
        m_remb_block->unique_identifier[2] = 'M';
        m_remb_block->unique_identifier[3] = 'B';
    }

    ~RtcpFbRemb() {

    }

    static RtcpFbRemb* parse(uint8_t* data, size_t len) {
        RtcpFbRemb* remb = new RtcpFbRemb(0, 0);

        memcpy(remb->get_data(), data, len);

        remb->m_sender_ssrc = _x_ntohl(remb->m_fb_header->sender_ssrc);
        remb->m_media_ssrc  = _x_ntohl(remb->m_fb_header->media_ssrc);

        uint8_t exponenta = remb->m_remb_block->br_exp >> 2;
        uint64_t mantissa = (static_cast<uint32_t>(remb->m_remb_block->br_exp & 0x03) << 16) | _x_ntohs(remb->m_remb_block->br_mantissa);
        remb->m_bitrate = (mantissa << exponenta);
        bool shift_overflow = (static_cast<uint64_t>(remb->m_bitrate) >> exponenta) != mantissa;
        if (shift_overflow) {
          return nullptr;
        }

        uint8_t ssrc_num = remb->m_remb_block->ssrc_num;
        uint8_t* p = (uint8_t*)(&(remb->m_remb_block->ssrc_num));

        //LOG_I("ssrc num:%d, br_exp:%d, br_mantissa:%d",
        //    ssrc_num, remb->m_remb_block->br_exp, _x_ntohs(remb->m_remb_block->br_mantissa));
        p += 4;
        uint32_t* ssrc_p = (uint32_t*)p;
        for (uint8_t index = 0; index < ssrc_num; index++) {
            //LOG_I("ssrc:%u", _x_ntohl(*ssrc_p));
            remb->m_ssrcs.push_back(_x_ntohl(*ssrc_p));
            ssrc_p++;
        }
        return remb;
    }

    uint8_t* serial(size_t& data_len) {
        data_len = get_data_len();
        m_header->length = _x_htons((uint16_t)(data_len/4 - 1));

        m_remb_block->ssrc_num = (uint8_t)m_ssrcs.size();
        
        int64_t mantissa = m_bitrate;
        uint8_t exponent = 0;

        while (mantissa > 0x3FFFF /* max mantissa (18 bits) */) {
            mantissa >>= 1;
            ++exponent;
        }

        m_remb_block->br_exp = (exponent << 2) | (mantissa >> 16);
        m_remb_block->br_mantissa = _x_htons((uint16_t)(mantissa & 0xffff));

        uint8_t* p = (uint8_t*)(m_remb_block + 1);
        for (auto ssrc : m_ssrcs) {
            write_4bytes(p, ssrc);
            p += sizeof(uint32_t);
        }
        return m_data;
    }

    void set_ssrcs(const std::vector<uint32_t>& ssrcs) {
        m_ssrcs = ssrcs;
    }

    std::vector<uint32_t> get_ssrcs() {
        return m_ssrcs;
    }

    int64_t get_bitrate() {
        return m_bitrate;
    }

    void set_bitrate(int64_t bitrate) {
        m_bitrate = bitrate;
    }

    uint8_t* get_data() {
        return m_data;
    }

    size_t get_data_len() {
        size_t data_len = sizeof(RtcpFbCommonHeader) + sizeof(RtcpFbHeader) + sizeof(RtcpFbRembBlock);

        data_len += sizeof(uint32_t) * m_ssrcs.size();

        return data_len;
    }

private:
    uint8_t m_data[RTP_PACKET_MAX_SIZE];

private:
    uint32_t m_sender_ssrc = 0;
    uint32_t m_media_ssrc  = 0;
    std::vector<uint32_t> m_ssrcs;
    int64_t m_bitrate = 0;

private:
    RtcpFbCommonHeader* m_header  = nullptr;
    RtcpFbHeader* m_fb_header      = nullptr;
    RtcpFbRembBlock* m_remb_block  = nullptr;
};
}
#endif
