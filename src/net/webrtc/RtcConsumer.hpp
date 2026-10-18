#ifndef RTC_SUBSCRIBER_HPP
#define RTC_SUBSCRIBER_HPP
#include "utils/uuid.hpp"
#include "TimerInterf.hpp"
#include "RtcMediaInfo.hpp"
#include "RtpSendStream.hpp"
#include "RtcStreamPub.hpp"
#include "net/rtprtcp/RtpPacket.hpp"
#include "net/rtprtcp/RtcpFbNack.hpp"
#include "net/rtprtcp/RtcpRr.hpp"
#include "json.hpp"
#include <functional>
#include <string>
#include <stdint.h>
#include <stddef.h>
#include <memory>
namespace nsMedia {
typedef enum
{
    RTC_STREAM_TYPE,
    LIVE_STREAM_TYPE
} SOURCE_STREAM_TYPE;

using json = nlohmann::json;

class RtcBaseSession;
class RoomCbkI;

class RtcConsumer : public TimerInterface, public RtcStreamCallback
{
public:
    RtcConsumer(const std::string& roomId, const std::string& uid, const std::string& remote_uid, const std::string& pid
            , RtcBaseSession* session, const MEDIA_RTC_INFO& media_info, RoomCbkI* room_cb);
    virtual ~RtcConsumer();

public:
    std::string get_roomid() {return m_roomId;}
    std::string get_uid() {return m_uid;}
    std::string get_remote_uid() {return m_remote_uid;}
    std::string get_publisher_id() {return m_pid;}
    std::string get_subscirber_id() {return m_sid;}
    std::string get_session_ip();
    uint32_t get_rtp_ssrc() { return m_rtp_ssrc; }
    uint32_t get_rtx_ssrc() { return m_rtx_ssrc; }
    uint8_t get_mid() { return m_mediaInfo.mid; }
    int get_src_mid() { return m_src_mid; }
    const std::string& get_media_type() { return m_media_type; }
    uint8_t get_payload() { return m_payloadtype; }
    uint8_t get_rtx_payload() { return m_rtx_payloadtype; }
    int get_clockrate() { return m_clock_rate; }
    void set_stream_type(SOURCE_STREAM_TYPE stream_type) { m_stream_type = stream_type; }
    SOURCE_STREAM_TYPE get_stream_type() { return m_stream_type; }
    int64_t get_remb_bitrate() { return m_remb_bitrate; }
    void set_remb_bitrate(int64_t bitrate);
    void get_statics(json& json_data);
    void update_alive(int64_t now_ms);

public:
    void send_rtp_packet(const std::string& roomId,
                    const std::string& publish_id, RtpPkt* pkt);
    void handle_fb_rtp_nack(RtcpFbNack* nack_pkt);
    void handle_rtcp_rr(RtcpRrPacket* rr_pkt);
    void request_keyframe();

public://implement TimerInterface
    virtual void on_timer() override;

public://implement RtcStreamCallback
    virtual void stream_send_rtcp(uint8_t* data, size_t len) override;
    virtual void stream_send_rtp(uint8_t* data, size_t len) override;

private:
    std::string m_roomId;
    std::string m_uid;
    std::string m_remote_uid;
    std::string m_pid;
    std::string m_sid;
    SOURCE_STREAM_TYPE m_stream_type = RTC_STREAM_TYPE;
    RtcBaseSession* m_session = nullptr;
    std::shared_ptr<RtpSendStream> m_stream_ptr;

private:
    MEDIA_RTC_INFO m_mediaInfo;
    std::string m_media_type;
    int      m_mid            = 0;
    int      m_src_mid        = 0;
    uint32_t m_rtp_ssrc       = 0;
    uint32_t m_rtx_ssrc       = 0;
    int m_clock_rate          = 0;
    uint8_t m_payloadtype     = 0;
    uint8_t m_rtx_payloadtype = 0;
    bool m_has_rtx            = false;

private:
    RoomCbkI* m_room_cb = nullptr;

private:
    int64_t m_remb_bitrate = 0;
};

struct RtcConsumerCreateReq {
    RtcBaseSession *session = nullptr;
    std::string remote_uid;
    MEDIA_RTC_INFO media_info;
    std::string pid;
    RoomCbkI *room = nullptr;
    std::string roomid;
    std::string uid;
};

class RtcConsumerMgr {
private:
    std::map<int, std::shared_ptr<RtcConsumer>> m_mid2subscribers;       //key: mid, value: RtcConsumer
    std::map<uint32_t, std::shared_ptr<RtcConsumer>> m_ssrc2subscribers; //key: ssrc, value: RtcConsumer
    std::map<std::string, std::shared_ptr<RtcConsumer>>
        m_pid2subscribers; //key: publisher_id, value: RtcConsumer

public:
    using Ptr = std::shared_ptr<RtcConsumerMgr>;

    std::shared_ptr<RtcConsumer> get_consumer(uint32_t ssrc);
    std::shared_ptr<RtcConsumer> create_tracker(RtcConsumerCreateReq &_req);

    bool clear_trackrs(std::function<void(const std::string &pid, const std::string &sid)> _cbk);
    std::map<uint32_t, std::shared_ptr<RtcConsumer>> &get_ssrc2consumers() { return m_ssrc2subscribers; }
};
}
#endif