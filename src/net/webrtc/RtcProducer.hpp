#ifndef RTC_PUBLISH_HPP
#define RTC_PUBLISH_HPP
#include "RtcMediaInfo.hpp"
#include "net/rtprtcp/RtpPacket.hpp"
#include "net/rtprtcp/RtcpSr.hpp"
#include "net/rtprtcp/RtcpXrDlrr.hpp"
#include "net/rtprtcp/RtcpXrRrt.hpp"
#include "TimerInterf.hpp"
#include "utils/timeex.hpp"
#include "RtpRecvStream.hpp"
#include "RtcStreamPub.hpp"
#include "JitterbufferPub.hpp"
#include "jitterbuffer.hpp"
#include "PackHandlePub.hpp"
#include "DataBuffer.hpp"
#include "json.hpp"

#include "RtpReceiver.h"

#include <functional>
#include <memory>
#include <vector>
#include <queue>
#include <stdint.h>
#include <stddef.h>
#include <string>
namespace nsMedia {
using json = nlohmann::json;

class RtcBaseSession;
class RoomCbkI;

class RtcProducer : public TimerInterface, public RtcStreamCallback, public JitterbufferCbi, public RtpCbkI
{
public:
    std::shared_ptr<RtpReceiver> m_rtp_receiver;
    RtcProducer(const std::string& roomId, const std::string& uid,
            RoomCbkI* room, RtcBaseSession* session, const MEDIA_RTC_INFO& media_info);
    virtual ~RtcProducer();

public:
    void on_handle_rtppacket(RtpPkt* pkt);
    void on_handle_rtcp_sr(RtcpSrPacket* sr_pkt);

public:
    MEDIA_RTC_INFO get_media_info() {return m_mediaInfo;}
    std::string get_publisher_id() {return m_pid;}
    std::string get_media_type();
    uint32_t get_rtp_ssrc() {return m_rtp_ssrc;}
    uint32_t get_rtx_ssrc() {return m_rtx_ssrc;}
    int get_mid() {return m_mediaInfo.mid;}
    int get_abstime_id() {return m_abs_time_extension_id;}
    int get_clockrate();
    uint8_t get_rtp_payloadtype();
    uint8_t get_rtx_payloadtype();
    bool has_rtx();
    void set_stream_type(const std::string& stream_type) { m_stream_type = stream_type; }
    std::string get_stream_type() { return m_stream_type; }
    MEDIA_CODEC_TYPE get_codec_type() { return m_codec_type_; }
    void get_statics(json& json_data);

public:
    void request_keyframe(uint32_t media_ssrc);
    void get_xr_rrt(XrRrt& rrt, int64_t now_ms);
    void handle_xr_dlrr(XrDlrrData* dlrr_block);

public://implement TimerInterface
    virtual void on_timer() override;

public://implement RtcStreamCallback
    virtual void stream_send_rtcp(uint8_t* data, size_t len) override;
    virtual void stream_send_rtp(uint8_t* data, size_t len) override;

public://implement jitterbuffer_pub
    virtual void rtp_packet_reset(std::shared_ptr<RtpPktInfo> pkt_ptr) override;
    virtual void rtp_packet_output(std::shared_ptr<RtpPktInfo> pkt_ptr) override;

public://implement 
    virtual void handle_rtp_pkt_reset(std::shared_ptr<RtpPktInfo> pkt_ptr) override;
    virtual void handle_media_pkt(MediaPkt::Ptr pkt_ptr) override;

private:
    void set_rtmp_info(MediaPkt::Ptr pkt_ptr);
    
private:
    std::string m_roomId;
    std::string m_uid;
    RoomCbkI* room_ = nullptr;
    RtcBaseSession* m_session = nullptr;

private:
    std::string m_pid;
    MEDIA_RTC_INFO m_mediaInfo;
    std::string m_media_type_str;
    MEDIA_PKT_TYPE m_media_type = MEDIA_UNKOWN_TYPE;
    MEDIA_CODEC_TYPE m_codec_type_ = MEDIA_CODEC_UNKOWN;
    std::string m_stream_type   = "camera";
    uint32_t m_rtp_ssrc         = 0;
    uint32_t m_rtx_ssrc         = 0;
    int m_channel               = 2;
    int m_clock_rate            = 0;
    uint8_t m_payloadtype       = 0;
    uint8_t m_rtx_payloadtype   = 0;
    bool m_has_rtx              = false;
    int m_mid_extension_id      = 0;
    int m_abs_time_extension_id = 0;

private:
    Jitterbuffer m_jb_handler;
    RtpHandlerI* m_pack_handle = nullptr;
    DataBuffer m_sps_data;
    DataBuffer m_pps_data;
    std::queue<MediaPkt::Ptr> m_flv_queue;
    bool m_first_flv_audio = true;

private:
    int64_t m_last_rrt = 0;
    float   m_rtt     = 0;

private:
    int64_t m_last_keyrequest_ts = 0;
};

struct PublisherCreateTrackerReq{
    MEDIA_RTC_INFO media_info;
    std::string roomid;
    std::string uid;
    RoomCbkI* room = nullptr;
    RtcBaseSession* rtc_session= nullptr;
};

struct PublisherInfo;
class RtcProducerMgr {
private:
    std::map<int, std::shared_ptr<RtcProducer>> m_mid2publishers;         //key: mid, value: RtcProducer
    std::map<uint32_t, std::shared_ptr<RtcProducer>> m_ssrc2publishers;   //key: ssrc, value: RtcProducer

public:
    using Ptr = std::shared_ptr<RtcProducerMgr>;
    RoomCbkI* m_room = nullptr;
    ~RtcProducerMgr();

    bool create_tracker(PublisherCreateTrackerReq& _req);
    bool remove_tracker(const MEDIA_RTC_INFO& media_info);
    bool remove_producer(int mid, const std::string& media_type);
    std::shared_ptr<RtcProducer> get_tracker(int mid);
    std::shared_ptr<RtcProducer> get_tracker(uint32_t ssrc);
    std::vector<PublisherInfo> get_publishs_information();
    void clear_trackers(std::function<void(const std::string &pid)> _cbk);
    size_t get_producer_count();
    std::map<uint32_t, std::shared_ptr<RtcProducer>>& get_ssrc2producers();
};
}
#endif
