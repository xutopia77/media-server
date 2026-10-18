#ifndef RTC_SESSION_PUB_HPP
#define RTC_SESSION_PUB_HPP
#include <string>
#include <stdint.h>
#include <stddef.h>
#include "MediaPkt.hpp"
#include "RtpPacket.hpp"
namespace nsMedia {
#define RTC_DIRECTION_SEND 1
#define RTC_DIRECTION_RECV 2

typedef enum
{
    PUBLISH_WEBRTC,
    PUBLISH_LIVE,
} PUBLISH_TYPE;

class RtpPkt;
class RtcProducer;
class RtcBaseSession;

struct PublisherInfo
{
    std::string media_type;
    uint32_t ssrc;
    int mid;
    std::string pid;
    PUBLISH_TYPE publish_type;
} ;

class RoomCbkI {
public:
    virtual void on_request_keyframe(const std::string &pid, const std::string &sid, uint32_t media_ssrc) = 0;
    virtual void on_unpublish(const std::string &pid) = 0;
    virtual void on_update_alive(const std::string &roomId, const std::string &uid, int64_t now_ms) = 0;
    virtual void on_rtmp_callback(const std::string &roomId, const std::string &uid, const std::string &stream_type,
                                  MediaPkt::Ptr pkt_ptr) = 0;
};
}
#endif