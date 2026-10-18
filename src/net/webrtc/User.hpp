#ifndef USER_INFO_HPP
#define USER_INFO_HPP
#include "RtpReceiver.h"
#include "RtpSender.h"
#include "ProtooPub.hpp"
#include "net/webrtc/RtcSessionPub.hpp"
#include "MediaPkt.hpp"
#include "utils/timeex.hpp"
#include "SdpAnalyze.hpp"
#include "RtcMediaInfo.hpp"
#include "RtcSession.hpp"
#include <string>
#include <stdlib.h>
#include <memory>
#include <map>
#include <queue>
namespace nsMedia {

std::string make_cname();

class Transcode;
class LiveUserInfo;

// Room member type: how a user participates in a room.
enum class UserType {
    RtcUser,        // rtc user: whip publish and/or whep subscribe sessions
    LiveSourceUser  // live source user: rtmp/file -> rtc (LiveUserInfo endpoint)
};

// User: the room member. Every participant of a room is a User; the media
// machinery behind it depends on the UserType:
//   rtc users hold webrtc sessions (publish/subscribe session tables) and
//   the SDP negotiation helpers; live source users own a LiveUserInfo
//   media endpoint attached via attach_live_source().
class User
{
public:
    User(const std::string& uid, const std::string& roomId, UserType _t);
    ~User();

    static std::string typeDescGet(UserType _t);
    //key: pc_id, value: RtcSession
    std::map<std::string, std::shared_ptr<RtcSession>> m_publish_sessions;
    //key: pc_id, value: RtcSession
    std::map<std::string, std::shared_ptr<RtcSession>> m_subscribe_sessions;

    std::string uid() {return m_uid;}
    bool isLive() {return m_userType == UserType::LiveSourceUser;}
    std::string userTypeDescGet() {return typeDescGet(m_userType);}
    int64_t active_last_ms();
    void update_alive(int64_t now_ms) { m_active_last_ms = now_ms; }

    // Attach the live media endpoint (live source users only, called once
    // when the user joins). m_live stays null for rtc users.
    void attach_live_source();
    LiveUserInfo* live() { return m_live.get(); }
    std::shared_ptr<LiveUserInfo> live_ptr() { return m_live; }

    json parse_remote_sdp(const std::string& sdp);

    void on_rtmp_callback(const std::string& stream_type, MediaPkt::Ptr pkt_ptr);

private:
    std::string m_uid;
    std::string m_roomId;
    UserType m_userType = UserType::RtcUser;
    int64_t m_active_last_ms = 0;

    int64_t m_camera_video_dts_base     = -1;
    int64_t m_camera_audio_dts_base     = -1;
    int64_t m_camera_video_rtp_dts_base = -1;
    int64_t m_camera_audio_rtp_dts_base = -1;

    int64_t m_camera_last_video_rtp_dts = -1;
    int64_t m_camera_last_audio_rtp_dts = -1;
    int64_t m_camera_last_video_pkt_dts = -1;
    int64_t m_camera_last_audio_pkt_dts = -1;

    nsTranscode::Transcode* m_trans = nullptr;

    // media endpoint of live source users; null for rtc users
    std::shared_ptr<LiveUserInfo> m_live;

    void on_rtmp_camera_callback(MediaPkt::Ptr pkt_ptr);
    void on_rtmp_screen_callback(MediaPkt::Ptr pkt_ptr);
    void update_camera_video_dts(MediaPkt::Ptr pkt_ptr);
    void update_camera_audio_dts(MediaPkt::Ptr pkt_ptr);
};

class LiveUserInfo
{
public:
    //app: roomId, streamname: uid
    // P2-B2: media endpoint slimmed to the SDP answer state (ssrc/rtx/msid/
    // cname/has_video/has_audio) and the keepalive stamp. Frames flow
    // through the MediaStream; WHEP subscribers consume them via their
    // RtcSinkWriter, so no per-user RTP packing lives here anymore.
    LiveUserInfo(const std::string& uid);
    ~LiveUserInfo();

    std::string uid() { return m_uid; }

    void set_video(bool flag) { m_has_video = flag; }
    void set_audio(bool flag) { m_has_audio = flag; }
    bool has_video() { return m_has_video; }
    bool has_audio() { return m_has_audio; }

    void set_video_ssrc(uint32_t ssrc) { m_video_ssrc = ssrc; }
    void set_video_rtx_ssrc(uint32_t ssrc) { m_video_rtx_ssrc = ssrc; }
    void set_audio_ssrc(uint32_t ssrc) { m_audio_ssrc = ssrc; }
    uint32_t video_ssrc() { return m_video_ssrc; }
    uint32_t video_rtx_ssrc() { return m_video_rtx_ssrc; }
    uint32_t audio_ssrc() { return m_audio_ssrc; }

    std::string video_msid() { return m_video_msid; }
    std::string audio_msid() { return m_audio_msid; }

    #ifndef _X_FOR_TEST
    void set_video_msid(const std::string& msid) { m_video_msid = "dc9641ba-45af-40dd-9fe2-10959ea10d45"; m_video_msid += " "; m_video_msid += msid; }
    void set_audio_msid(const std::string& msid) { m_audio_msid = "dc9641ba-45af-40dd-9fe2-10959ea10d45"; m_audio_msid += " "; m_audio_msid += msid; }
    #else
    void set_video_msid(const std::string& msid) { m_video_msid = "-"; m_video_msid += " "; m_video_msid += msid; }
    void set_audio_msid(const std::string& msid) { m_audio_msid = "_"; m_audio_msid += " "; m_audio_msid += msid; }
    #endif


    std::string make_video_cname() {
        m_video_cname = make_cname();
        return m_video_cname;
    }
    std::string make_audio_cname() {
        m_audio_cname = make_cname();
        return m_audio_cname;
    }
    std::string get_video_cname() { return m_video_cname; }
    std::string get_audio_cname() { return m_audio_cname; }

    int64_t active_last_ms() { return m_active_last_ms; }
    // Keepalive refresh driven by the ingest path (one stamp per packet).
    void update_alive(int64_t now_ms) { m_active_last_ms = now_ms; }

private:
    std::string m_uid;
    bool m_has_video = false;
    bool m_has_audio = false;
    uint32_t m_video_ssrc = 0;
    uint32_t m_video_rtx_ssrc = 0;
    uint32_t m_audio_ssrc = 0;
    std::string m_video_msid;
    std::string m_audio_msid;
    std::string m_video_cname;
    std::string m_audio_cname;
    int64_t m_active_last_ms = 0;
};
}
#endif
