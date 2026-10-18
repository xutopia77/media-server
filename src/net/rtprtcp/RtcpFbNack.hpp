#ifndef RTCP_FEEDBACK_NACK_HPP
#define RTCP_FEEDBACK_NACK_HPP
#include "RtcpFbPub.hpp"
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <cstring>
#include <sstream>
#include <stdio.h>
#include <arpa/inet.h>  // _x_htonl(), _x_htons(), _x_ntohl(), _x_ntohs()
#include <vector>
namespace nsMedia {
/*
        0                   1                   2                   3
        0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
header |V=2|P|  FMT=1  |   PT=205      |             length            |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |                          sender ssrc                          |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |                           media ssrc                          |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
       |     packet identifier         |     bitmap of loss packets    |
       +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
 */

typedef struct rtcp_nack_block_s
{
    uint16_t packet_id;//base seq
    uint16_t lost_bitmap;
} RtcpNackBlock;

class RtcpFbNack
{
public:
    RtcpFbNack(uint32_t sender_ssrc, uint32_t media_ssrc)
    {
        m_fb_common_header = (RtcpFbCommonHeader*)(this->data);
        m_nack_header = (RtcpFbHeader*)(m_fb_common_header + 1);
        this->data_len = sizeof(RtcpFbCommonHeader) + sizeof(RtcpFbHeader);

        m_fb_common_header->version     = 2;
        m_fb_common_header->padding     = 0;
        m_fb_common_header->fmt         = (int)FB_RTP_NACK;
        m_fb_common_header->packet_type = RTCP_RTPFB;
        m_fb_common_header->length      = (uint16_t)_x_htons((uint16_t)this->data_len/4) - 1;

        m_nack_header->sender_ssrc = (uint32_t)_x_htonl(sender_ssrc);
        m_nack_header->media_ssrc  = (uint32_t)_x_htonl(media_ssrc);
    }

    ~RtcpFbNack()
    {

    }

public:
    static RtcpFbNack* parse(uint8_t* data, size_t len) {
        if (len <= sizeof(RtcpFbCommonHeader) + sizeof(RtcpFbHeader)) {
            return nullptr;
        }
        
        RtcpFbNack* pkt = new RtcpFbNack(0, 0);
        (void)pkt->update_data(data, len);
        return pkt;
    }


    void insert_seq_list(const std::vector<uint16_t>& seq_vec) {
        std::vector<uint16_t> report_seqs;

        for (size_t index = 0; index < seq_vec.size(); index++) {
            uint16_t lost_seq = seq_vec[index];
            report_seqs.push_back(lost_seq);

            if ((report_seqs[report_seqs.size() - 1] - report_seqs[0]) > 16) {
                insert_block(report_seqs);
                report_seqs.clear();
            }
        }
        if (!report_seqs.empty()) {
            insert_block(report_seqs);
            report_seqs.clear();
        }
    }

    void insert_block(const std::vector<uint16_t>& report_seqs) {
        uint16_t packet_id = report_seqs[0];
        uint16_t bitmap    = 0;

        for (size_t r = 1; r < report_seqs.size(); r++) {
            uint16_t temp_seq = report_seqs[r];
            bitmap |= 1 << (16 - (temp_seq - packet_id));
        }
        RtcpNackBlock* block = (RtcpNackBlock*)(this->data + this->data_len);
        block->packet_id   = _x_htons(packet_id);
        block->lost_bitmap = _x_htons(bitmap);

        m_nack_blocks.push_back(block);

        this->data_len += sizeof(RtcpNackBlock);
        m_fb_common_header->length = _x_htons((uint16_t)(this->data_len/4 - 1));
    }

    std::vector<uint16_t> get_lost_seqs() {
        std::vector<uint16_t> seqs;

        for (auto block : m_nack_blocks) {
            uint16_t seq = _x_ntohs(block->packet_id);
            
            seqs.push_back(seq);
            seq++;
            for (uint16_t bit_mask = _x_ntohs(block->lost_bitmap);
                bit_mask != 0;
                bit_mask >>= 1, ++seq) {
                
                if (bit_mask & 0x01) {
                    seqs.push_back(seq);
                }
            }
        }

        return seqs;
    }

public:
    uint32_t get_sender_ssrc() {return (uint32_t)_x_ntohl(m_nack_header->sender_ssrc);}
    uint32_t get_media_ssrc() {return (uint32_t)_x_ntohl(m_nack_header->media_ssrc);}
    uint8_t* get_data() {return this->data;}
    size_t get_len() {return this->data_len;}
    size_t get_payload_len() {
        RtcpFbCommonHeader* header = (RtcpFbCommonHeader*)(this->data);
        return (size_t)_x_ntohs(header->length) * 4;
    }
    uint16_t get_base_seq(RtcpNackBlock* block) {
        return _x_ntohs(block->packet_id);
    }
    uint16_t get_bit_mask(RtcpNackBlock* block) {
        return _x_ntohs(block->lost_bitmap);
    }

    std::string dump() {
        std::stringstream ss;

        ss << "rtcp fb nack: sender ssrc=" << get_sender_ssrc() << ", media ssrc=" << get_media_ssrc() << "\r\n";
        
        for (auto block : m_nack_blocks) {
            char bitmap_sz[80];
            snprintf(bitmap_sz, sizeof(bitmap_sz), "0x%04x", _x_ntohs(block->lost_bitmap));
            ss << " base seq:" << _x_ntohs(block->packet_id) << ", " << "bitmap:" << std::string(bitmap_sz) << "\r\n";
        }
        char print_data[4*1024];
        size_t print_len = 0;
        const size_t max_print = 256;
        size_t len = this->data_len;
    
        for (size_t index = 0; index < (len > max_print ? max_print : len); index++) {
            if ((index%16) == 0) {
                print_len += snprintf(print_data + print_len, sizeof(print_data) - print_len, "\r\n");
            }
            
            print_len += snprintf(print_data + print_len, sizeof(print_data) - print_len,
                " %02x", this->data[index]);
        }
        ss << std::string(print_data) << "\r\n";

        return ss.str();
    }
private:
    bool update_data(uint8_t* data, size_t len) {
        if (len <= sizeof(RtcpFbCommonHeader) + sizeof(RtcpFbHeader)) {
            return false;
        }
        memcpy(this->data, data, len);
        this->data_len = len;
        m_fb_common_header = (RtcpFbCommonHeader*)(this->data);
        RtcpFbHeader* nack_header = (RtcpFbHeader*)(m_fb_common_header + 1);
        RtcpNackBlock* block = (RtcpNackBlock*)(nack_header + 1);
        uint8_t* p = (uint8_t*)block;

        while ((size_t)(p - this->data) < this->data_len) {
            m_nack_blocks.push_back(block);
            block++;
            p = (uint8_t*)block;
        }
        return true;
    }

private:
    uint8_t data[1500];
    size_t  data_len = 0;
    RtcpFbCommonHeader* m_fb_common_header = nullptr;
    RtcpFbHeader* m_nack_header        = nullptr;
    std::vector<RtcpNackBlock*>  m_nack_blocks;
    

};
}
#endif