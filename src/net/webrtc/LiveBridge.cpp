
// Live media bridge.
//
// Feeds non-webrtc sources into a Room as live source users (UserType
// LiveSourceUser). The rtmp/file publish path already writes every frame
// into the MediaStream under the "roomId/uid" key; this bridge only keeps
// the room membership in sync (join on first packet, per-track flags for
// the answer sdp, keepalive stamp). WHEP subscribers attach their
// RtcSinkWriter to that MediaStream and pack frames themselves.

#include "RoomSrv.h"
#include "RtcSrv.h"
#include "Udp.hpp"
#include "User.hpp"
#include "utils/config.hpp"
#include "logger.hpp"
#include "json.hpp"
#include <functional>
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <sstream>
#include <algorithm>

#include "RtcConsumer.hpp"
#include "net/http/HttpCommon.hpp"
#include "utils/logger.hpp"
#include "utils/uuid.hpp"
#include <unordered_map>

namespace nsMedia {
using json = nlohmann::json;

void RoomSrv::on_publish(const std::string& app, const std::string& streamname) {
    LOG_D("webrtc on publish app:%s, streamname(uid):%s", app.c_str(), streamname.c_str());
}

void RoomSrv::on_unpublish(const std::string& app, const std::string& streamname) {
    LOG_I("webrtc on unpublish app(roomid):%s, streamname(uid):%s",
            app.c_str(), streamname.c_str());
    // Look up the room without creating it: an unpublish of a stream that no
    // rtc/live user cares about must not spawn an empty Room object.
    auto iter = m_roomMap.find(app);
    if (iter == m_roomMap.end()) {
        return;
    }
    iter->second->removeLiveUser(app, streamname);
}

std::shared_ptr<User> Room::liveUserJoin(const std::string& roomId, const std::string& uid, std::string _desc) {
    std::shared_ptr<User> user_ptr = getUser(uid);
    if (!user_ptr) {
        user_ptr = std::make_shared<User>(uid, roomId, UserType::LiveSourceUser);
        user_ptr->attach_live_source();
        m_users.insert(std::make_pair(uid, user_ptr));
        LOG_I("live user join uid:%s,roomId:%s;%s", uid.c_str(), roomId.c_str(), _desc.c_str() );

        json user_json;
        user_json["type"] = "live";
        user_json["uid"] = m_roomId + "/" + uid;
        user_json["appId"] = m_roomId;
        user_json["streamId"] = uid;

        notifyUserEvent(RoomEventType::PublishStart, uid, user_json);
    }
    else {
        LOG_I("user has join;%s", _desc.c_str() );
    }
    return user_ptr;
}

void Room::on_rtmp_callback(const std::string& roomId, const std::string& uid,
                                const std::string& stream_type, MediaPkt::Ptr pkt_ptr) {
    auto iter = m_users.find(uid);
    if (iter == m_users.end() || iter->second->isLive()) {
        LOG_E("fail to find uid:%s, roomId:%s", uid.c_str(), roomId.c_str());
        return;
    }
    std::shared_ptr<User> user_ptr = iter->second;
    if (!user_ptr) {
        return;
    }
    user_ptr->on_rtmp_callback(stream_type, pkt_ptr);
}

// rtmp2rtc ingest: the rtmp/file source arrives as a live source user.
// Frames already flow through the MediaStream under the "roomId/uid" key
// (the publish path writes them there before this bridge writer runs), so
// this only keeps the room membership, the per-track flags used by the
// answer sdp and the keepalive stamp in sync.
void Room::rtmpStreamIngest(MediaPkt::Ptr pkt_ptr) {
    // Join the room as a live source user on the first packet.
    std::shared_ptr<User> user_ptr = getUser(pkt_ptr->streamname_);
    if (!user_ptr) {
        user_ptr = liveUserJoin(pkt_ptr->app_, pkt_ptr->streamname_, "rtmp stream ingest");
    }
    if (!user_ptr->isLive()) {
        LOG_E("uid:%s is not a live user, skip rtmp stream ingest", pkt_ptr->streamname_.c_str());
        return;
    }
    LiveUserInfo* live_ptr = user_ptr->live();
    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        live_ptr->set_video(true);
    } else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        live_ptr->set_audio(true);
    } else {
        LOG_D("skip packet av type:%d", pkt_ptr->av_type_);
        return;
    }
    live_ptr->update_alive(now_millisec());
}

} // namespace nsMedia
