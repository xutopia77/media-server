#ifndef PACK_HANDLE_PUB_HPP
#define PACK_HANDLE_PUB_HPP
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <memory>
#include "JitterbufferPub.hpp"
#include "MediaPkt.hpp"
#include "RtpPacket.hpp"
namespace nsMedia {
#define PACK_BUFFER_TIMEOUT 600 //ms

/*
RTP processor callback interface class,
To transfer information to the outside
*/
class RtpCbkI {
public:
    // virtual void pack_handle_reset(RtpPktInfo::Ptr _pkt) = 0;
    virtual void handle_rtp_pkt_reset(RtpPktInfo::Ptr _pkt) = 0;
    // This interface is invoked when the RTP processor gets a frame media data
    virtual void handle_media_pkt(MediaPkt::Ptr _pkt) = 0;
};

/*
Interface classes of the RTP processor
*/
class RtpHandlerI {
public:
    RtpHandlerI() {}
    virtual ~RtpHandlerI() {}

public:
    // This interface is the processor to receive a complete frame of RTP data
    virtual void handle_rtp_pkt(RtpPktInfo::Ptr _pkt) = 0;
};
}
#endif
