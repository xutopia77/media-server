#ifndef RTCP_XR_DLRR_HPP
#define RTCP_XR_DLRR_HPP
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <string.h>
#include <arpa/inet.h>
#include <vector>
#include "RtprtcpPub.hpp"

/*
  https://datatracker.ietf.org/doc/html/rfc3611#page-21

    0                   1                   2                   3
    0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |V=2|P|reserved |   PT=XR=207   |             length            |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |                              SSRC                             |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   :                         report blocks                         :
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+

 dlrr block
  0                   1                   2                   3
  0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
 +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
 |     BT=5      |   reserved    |         block length          |
 +=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+
 |                 SSRC_1 (SSRC of first receiver)               | sub-
 +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+ block
 |                         last RR (LRR)                         |   1
 +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
 |                   delay since last RR (DLRR)                  |
 +=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+
 |                 SSRC_2 (SSRC of second receiver)              | sub-
 +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+ block
 :                               ...                             :   2
 +=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+
*/

namespace nsMedia {

typedef struct xr_dlrr_data_s {
    uint8_t  bt;
    uint8_t  reserver;
    uint16_t block_length;
    uint32_t ssrc;
    uint32_t lrr;
    uint32_t dlrr;
} XrDlrrData;

inline void init_dlrr_block(XrDlrrData* dlrr_block) {
    dlrr_block->bt = XR_DLRR;
    dlrr_block->reserver = 0;
    dlrr_block->block_length = _x_htons(3);
}

class XrDlrr
{
public:
    XrDlrr()
    {
        memset(data, 0, sizeof(data));
        header = (RtcpCommonHeader*)data;
        header->version = 2;
        header->padding = 0;
        header->count   = 0;
        header->packet_type = RTCP_XR;
        header->length      = 0;

        ssrc_p = (uint32_t*)(header + 1);
    }
    ~XrDlrr()
    {
    }

public:
    void set_ssrc(uint32_t ssrc) {
        *ssrc_p = _x_htonl(ssrc);
    }

    uint32_t get_ssrc() {
        return _x_ntohl(*ssrc_p);
    }

    void addr_dlrr_block(uint32_t ssrc, uint32_t lrr, uint32_t dlrr) {
        if (dlrr_block == nullptr) {
            ssrc_p = (uint32_t*)(header + 1);
            dlrr_block = (XrDlrrData*)(ssrc_p + 1);
        } else {
            dlrr_block = dlrr_block + 1;
        }
        init_dlrr_block(dlrr_block);

        dlrr_block->ssrc = _x_htonl(ssrc);
        dlrr_block->lrr  = _x_htonl(lrr);
        dlrr_block->dlrr = _x_htonl(dlrr);

        block_count++;
        
        header->length = _x_htons((uint16_t)(4 + sizeof(XrDlrrData)*block_count)/4);
        data_len = sizeof(RtcpCommonHeader) + 4 + sizeof(XrDlrrData)*block_count;
        return;
    }

    std::vector<XrDlrrData> get_dlrr_blocks() {
        std::vector<XrDlrrData> blocks;
        XrDlrrData* dlrr_block_item = (XrDlrrData*)(ssrc_p + 1);
        size_t count = 0;

        if (data_len < (sizeof(RtcpCommonHeader) + 4 + sizeof(XrDlrrData))) {
            return blocks;
        }

        count = (data_len - sizeof(RtcpCommonHeader) - 4) / sizeof(XrDlrrData);
        for (size_t index = 0; index < count; index++) {
            XrDlrrData item;

            item.bt           = dlrr_block_item->bt;
            item.reserver     = dlrr_block_item->reserver;
            item.block_length = _x_ntohs(dlrr_block_item->block_length);
            item.ssrc         = _x_ntohl(dlrr_block_item->ssrc);
            item.lrr          = _x_ntohl(dlrr_block_item->lrr);
            item.dlrr         = _x_ntohl(dlrr_block_item->dlrr);

            blocks.push_back(item);
            dlrr_block_item++;
        }
        return blocks;
    }
    
    uint8_t* get_data() {
        return data;
    }

    size_t get_data_len() {
        return data_len;
    }

private:
    uint8_t data[RTP_PACKET_MAX_SIZE];
    size_t data_len = 0;
    RtcpCommonHeader* header = nullptr;
    uint32_t* ssrc_p           = nullptr;
    XrDlrrData* dlrr_block   = nullptr;
    size_t block_count         = 0;
};



}

#endif
