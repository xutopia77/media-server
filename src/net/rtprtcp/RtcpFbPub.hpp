#ifndef RTCP_FB_PUB_HPP
#define RTCP_FB_PUB_HPP
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <cstring>

#include <stdio.h>
#include <arpa/inet.h>  // _x_htonl(), _x_htons(), _x_ntohl(), _x_ntohs()
namespace nsMedia {
/*
    0                   1                   2                   3
    0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |V=2|P|   FMT   |       PT      |          length               |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |                  SSRC of packet sender                        |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |                  SSRC of media source                         |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   :            Feedback Control Information (FCI)                 :
   :                                                               :
*/

typedef struct rtcp_fb_header_s
{
    uint32_t sender_ssrc;
    uint32_t media_ssrc;
} RtcpFbHeader;
}
#endif