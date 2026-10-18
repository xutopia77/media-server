
// User: the room member of the webrtc module.
//
// Owns the membership state of a user inside a Room: identity, room id,
// member type (rtc user / live source user), keepalive
// timestamp and the media machinery behind it - the session tables
// (m_publish_sessions / m_subscribe_sessions) plus SDP negotiation helpers
// for rtc users, or the attached LiveUserInfo endpoint for live source
// users. Also hosts the rtmp camera relay used by rtc2rtmp.

#include "User.hpp"
#include "RoomSrv.h"
#include "RtpReceiver.h"
#include "RtpSender.h"
#include "av.hpp"
#include "MediaPkt.hpp"
#include "utils/logger.hpp"
#include "utils/timeex.hpp"
#include "net/webrtc/RtpH264Pack.hpp"
#include "transcode/transcode.hpp"
#include "format/H264Header.hpp"
#include "format/AudioPub.hpp"
#include "StreamMgr.hpp"
#include "Dvr.h"
#include "format/Aac.h"
#include <functional>
#include <memory>
#include <stdlib.h>

namespace nsMedia {

User::User(const std::string& uid, const std::string& roomId, UserType _t)
:m_uid(uid), m_roomId(roomId){
    m_userType = _t;
    m_active_last_ms = now_millisec();
}

User::~User() {
    LOG_I("user destruct, uid:%s, roomid:%s", m_uid.c_str(), m_roomId.c_str());
    for (auto item : m_publish_sessions) {
        std::shared_ptr<RtcSession> session_ptr = item.second;
        session_ptr->close_session();
    }
    if (m_trans) {
        m_trans->stop();
        delete m_trans;
        m_trans = nullptr;
    }
}

int64_t User::active_last_ms() {
    // Live users keep alive via media packets refreshing the live endpoint;
    // rtc users keep alive via on_update_alive refreshing m_active_last_ms.
    if (m_userType == UserType::LiveSourceUser && m_live) {
        return m_live->active_last_ms();
    }
    return m_active_last_ms;
}

void User::attach_live_source() {
    m_live = std::make_shared<LiveUserInfo>(m_uid);
}

std::string User::typeDescGet(UserType _t){
    switch (_t) {
        case UserType::RtcUser:
            // Room api "streamDir" label of rtc users that publish. The
            // value is part of the external json contract.
            return "Publish";
        case UserType::LiveSourceUser:
            return "Live";
        default:
            return "Unknown";
    }
}

json User::parse_remote_sdp(const std::string& sdp) {
    SdpAnalyze sdp_analyze;
    return sdp_analyze.parse(sdp);
}

void User::on_rtmp_callback(const std::string& stream_type, MediaPkt::Ptr pkt_ptr) {
    if (stream_type == "camera") {
        on_rtmp_camera_callback(pkt_ptr);
    } else if (stream_type == "screen") {
        on_rtmp_screen_callback(pkt_ptr);
    } else {
        LOG_E("rtmp callback stream type(%s) is unkown, roomId(%s), uid(%s)",
                stream_type.c_str(), m_roomId.c_str(), m_uid.c_str());
    }
}

void User::update_camera_video_dts(MediaPkt::Ptr pkt_ptr) {
    const int64_t DTS_JUMP_MAX = 30*1000;

    if (m_camera_video_dts_base < 0) {//if video dts is not inited
        if (m_camera_audio_dts_base < 0) {//if audio dts is not inited as well
            m_camera_video_dts_base = 0;
        } else {//if audio dts is inited already
            m_camera_video_dts_base = m_camera_audio_dts_base;
        }
        m_camera_last_video_rtp_dts    = pkt_ptr->dts_;
        m_camera_video_rtp_dts_base    = pkt_ptr->dts_;
        pkt_ptr->pts_ = pkt_ptr->dts_ = m_camera_video_dts_base;
        m_camera_last_video_pkt_dts    = m_camera_video_dts_base;
    } else {//if video dts is inited already
        if (pkt_ptr->dts_ >= m_camera_last_video_rtp_dts) {//DTS increase...
            int64_t diff_t = pkt_ptr->dts_ - m_camera_last_video_rtp_dts;
            m_camera_last_video_rtp_dts = pkt_ptr->dts_;
            if (diff_t < DTS_JUMP_MAX) {//dts increase normally
                int64_t incr = pkt_ptr->dts_ - m_camera_video_rtp_dts_base;
                pkt_ptr->dts_ = m_camera_video_dts_base + incr;
                pkt_ptr->pts_ = pkt_ptr->dts_;
                m_camera_last_video_pkt_dts = pkt_ptr->dts_;
            } else {//dts increase a lot
                LOG_I("camera video dts increase a lot:%ld", diff_t);
                m_camera_video_dts_base        = m_camera_last_video_pkt_dts;
                m_camera_video_rtp_dts_base    = pkt_ptr->dts_;
                pkt_ptr->dts_ = pkt_ptr->pts_ = m_camera_last_video_pkt_dts;
            }
        } else {//DTS decrease
            int64_t diff_t = m_camera_last_video_rtp_dts - pkt_ptr->dts_;
            m_camera_last_video_rtp_dts = pkt_ptr->dts_;
            if (diff_t > (300 * 1000)) {//dts reverse
                LOG_I("camera video dts decrease a lot:%ld", diff_t);
                m_camera_video_dts_base        = m_camera_last_video_pkt_dts;
                m_camera_video_rtp_dts_base    = pkt_ptr->dts_;
                pkt_ptr->dts_ = pkt_ptr->pts_ = m_camera_last_video_pkt_dts;
            } else {//decrease a little
                LOG_I("camera video dts decrease a little:%ld", diff_t);
                pkt_ptr->dts_ = pkt_ptr->pts_ = m_camera_last_video_pkt_dts;
            }
        }
    }
}

void User::update_camera_audio_dts(MediaPkt::Ptr pkt_ptr) {
    const int64_t DTS_JUMP_MAX = 30*1000;

    if (m_camera_audio_dts_base < 0) {//if audio dts is not inited
        if (m_camera_video_dts_base < 0) {//if video dts is not inited as well
            m_camera_audio_dts_base = 0;
        } else {//if audio dts is inited already
            m_camera_audio_dts_base = m_camera_video_dts_base;
        }
        m_camera_last_audio_rtp_dts = pkt_ptr->dts_;
        m_camera_audio_rtp_dts_base = pkt_ptr->dts_;
        pkt_ptr->pts_ = pkt_ptr->dts_ = m_camera_audio_dts_base;
        m_camera_last_audio_pkt_dts = pkt_ptr->dts_;
    } else {//if audio dts is inited already
        if (pkt_ptr->dts_ >= m_camera_last_audio_rtp_dts) {//DTS increase...
            int64_t diff_t = pkt_ptr->dts_ - m_camera_last_audio_rtp_dts;
            m_camera_last_audio_rtp_dts = pkt_ptr->dts_;
            if (diff_t < DTS_JUMP_MAX) {//dts increase normally
                int64_t incr = pkt_ptr->dts_ - m_camera_audio_rtp_dts_base;
                pkt_ptr->dts_ = m_camera_audio_dts_base + incr;
                pkt_ptr->pts_ = pkt_ptr->dts_;
                m_camera_last_audio_pkt_dts = pkt_ptr->dts_;
            } else {//dts increase a lot
                LOG_I("camera audio dts increase a lot:%ld", diff_t);
                m_camera_audio_dts_base        = m_camera_last_audio_pkt_dts;
                m_camera_audio_rtp_dts_base    = pkt_ptr->dts_;
                pkt_ptr->dts_ = pkt_ptr->pts_ = m_camera_last_audio_pkt_dts;
            }
        } else {//DTS decrease
            int64_t diff_t = m_camera_last_audio_rtp_dts - pkt_ptr->dts_;
            m_camera_last_audio_rtp_dts = pkt_ptr->dts_;
            if (diff_t > (300 * 1000)) {//dts reverse
                LOG_I("camera audio dts decrease a lot:%ld", diff_t);
                m_camera_audio_dts_base        = m_camera_last_audio_pkt_dts;
                m_camera_audio_rtp_dts_base    = pkt_ptr->dts_;
                pkt_ptr->dts_ = pkt_ptr->pts_ = m_camera_last_audio_pkt_dts;
            } else {//decrease a little
                LOG_I("camera audio dts decrease a little:%ld", diff_t);
                pkt_ptr->dts_ = pkt_ptr->pts_ = m_camera_last_audio_pkt_dts;
            }
        }
    }
    return;
}

void User::on_rtmp_camera_callback(MediaPkt::Ptr pkt_ptr) {
    //int64_t org_dts = pkt_ptr->dts_;

    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        update_camera_video_dts(pkt_ptr);
    } else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        update_camera_audio_dts(pkt_ptr);
    } else {
        LOG_E("rtmp camera callback av type(%d) is unkown, roomId(%s), uid(%s)",
                pkt_ptr->av_type_, m_roomId.c_str(), m_uid.c_str());
        return;
    }
    if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        if (!m_trans) {
            m_trans = new nsTranscode::Transcode();
            m_trans->set_output_audio_fmt("libfdk_aac");
            m_trans->set_output_format(MEDIA_FORMAT_FLV);
            m_trans->set_output_audio_samplerate(44100);
            m_trans->start();
        }
        m_trans->send_transcode(pkt_ptr, 2);

        while(true) {
            MediaPkt::Ptr ret_pkt_ptr = m_trans->recv_transcode();
            if (!ret_pkt_ptr) {
                break;
            }
            ret_pkt_ptr->key_        = pkt_ptr->key_;
            ret_pkt_ptr->app_        = pkt_ptr->app_;
            if (ret_pkt_ptr->is_seq_hdr_) {
                LOG_I("audio seq dts:%ld, pts:%ld",
                        ret_pkt_ptr->dts_, ret_pkt_ptr->pts_);
                log_info_data((uint8_t*)ret_pkt_ptr->buffer_ptr_->data(),
                        ret_pkt_ptr->buffer_ptr_->data_len(),
                        "audio seq data");
            }
            ret_pkt_ptr->streamname_ = pkt_ptr->streamname_;
            //LOG_I("media type:%s, origin dts:%ld, dts:%ld",
            //        avtype_tostring(ret_pkt_ptr->av_type_).c_str(), org_dts, ret_pkt_ptr->dts_);
            StreamMgr::writer_media_packet(ret_pkt_ptr);
        }
       return;
    }

    //LOG_I("media type:%s, origin dts:%ld, dts:%ld",
    //        avtype_tostring(pkt_ptr->av_type_).c_str(), org_dts, pkt_ptr->dts_);
    StreamMgr::writer_media_packet(pkt_ptr);
}

void User::on_rtmp_screen_callback(MediaPkt::Ptr pkt_ptr) {

}

} // namespace nsMedia
