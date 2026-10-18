
// Room state bookkeeping.
//
// Owns the single member table of a Room (m_users): rtc users
// (UserType::RtcUser) and live source users (UserType::LiveSourceUser)
// share it. Lookup, join/leave, keepalive/timeout sweeping and the
// user-list snapshots + events exposed to listeners live here. Everything
// else (signaling, ssrc allocation, media bridging) lives in its own file
// and goes through these accessors.

#include "RoomSrv.h"
#include "User.hpp"
#include "logger.hpp"
#include "json.hpp"
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <algorithm>

#include "RtcConsumer.hpp"
#include "RtcSinkWriter.hpp"
#include "RtcSession.hpp"
#include "utils/logger.hpp"
#include <vector>

namespace nsMedia {
using json = nlohmann::json;

bool RoomSrv::roomHasRtcUid(const std::string& roomId, const std::string& uid) {
    auto iter = m_roomMap.find(roomId);
    if (iter == m_roomMap.end()) {
        return false;
    }
    std::shared_ptr<Room> room_ptr = iter->second;
    if (!room_ptr) {
        return false;
    }
    return room_ptr->hasRtcUser(uid);
}

std::shared_ptr<User> Room::getUser(const std::string& uid) {
    std::shared_ptr<User> user_ptr;
    auto iter = m_users.find(uid);
    if (iter == m_users.end()) {
        return user_ptr;
    }
    return iter->second;
}

bool Room::hasRtcUser(const std::string& uid) {
    auto iter = m_users.find(uid);
    if (iter != m_users.end() && !iter->second->isLive()) {
        return true;
    }
    return false;
}

void Room::removeLiveUser(const std::string& roomid, const std::string& uid) {
    auto iter = m_users.find(uid);
    if (iter != m_users.end() && iter->second->isLive()) {
        json user_json;
        user_json["type"] = "live";
        user_json["uid"] = m_roomId + "/" + uid;
        user_json["appId"] = m_roomId;
        user_json["streamId"] = uid;

        m_users.erase(iter);
        LOG_I("remove live uid:%s in roomid:%s", uid.c_str(), roomid.c_str());

        notifyUserEvent(RoomEventType::PublishStop, uid, user_json);
    } else {
        // Also reached when an rtc source unpublishes: the StreamMgr
        // unpublish callback routes here for every source type and the uid
        // is an rtc user (or already gone). Expected, not an error.
        LOG_D("no live user to remove by uid:%s in roomid:%s",
                uid.c_str(), roomid.c_str());
    }
    return;
}

void Room::on_timer() {
    int64_t now_ms = now_millisec();
    for (auto user_iter = m_users.begin();
        user_iter != m_users.end();) {
        std::shared_ptr<User> user_ptr = user_iter->second;
        int64_t diff_t = now_ms - user_ptr->active_last_ms();
        if (diff_t > 20*1000) {
            std::string uid = user_ptr->uid();
            bool is_live_user = user_ptr->isLive();
            std::string userTypeDesc = user_ptr->userTypeDescGet();

            user_iter = m_users.erase(user_iter);

            if (is_live_user) {
                LOG_I("live user(%s) is timeout", uid.c_str());

                json user_json;
                user_json["type"] = "live";
                user_json["uid"] = m_roomId + "/" + uid;
                user_json["appId"] = m_roomId;
                user_json["streamId"] = uid;

                notifyUserEvent(RoomEventType::PublishStop, uid, user_json);
            } else {
                LOG_I("room erase rtc user(%s) type(%s) is timeout:%ld, now_ms:%ld",
                        uid.c_str(),
                        userTypeDesc.c_str(), diff_t, now_ms);

                // PublishStop only for users that actually published;
                // subscribe-only users time out silently.
                if (!user_ptr->m_publish_sessions.empty()) {
                    notifyUserEvent(RoomEventType::PublishStop, uid, makeRtcUserJson(user_ptr));
                }
            }
        } else {
            user_iter++;
        }
    }
}

void Room::on_update_alive(const std::string& roomId, const std::string& uid, int64_t now_ms) {
    auto user_iter = m_users.find(uid);
    if (user_iter != m_users.end()) {
        user_iter->second->update_alive(now_ms);
        return;
    }
}

void Room::buildUsersList(json& data) {
    if (data.find("users") == data.end()) {
        data["users"] = json::array();
    }
    auto& jUserArr = data["users"];

    for (auto& user_item : m_users) {
        std::shared_ptr<User> user_ptr = user_item.second;

        // rtc users are listed only while they hold publish sessions;
        // subscribe-only users stay hidden, as before.
        if (!user_ptr->isLive() && !user_ptr->m_publish_sessions.empty()) {
            jUserArr.emplace_back(makeRtcUserJson(user_ptr));
        } else if (user_ptr->isLive()) {
            json live_user_json = json::object();
            live_user_json["type"] = "live";
            live_user_json["uid"] = m_roomId + "/" + user_item.first;
            live_user_json["appId"] = m_roomId;
            live_user_json["streamId"] = user_item.first;
            jUserArr.emplace_back(live_user_json);
        }
    }
}

void Room::notifyUserEvent(RoomEventType eventType, const std::string& uid, const json& userInfo) {
    RoomEvent event(eventType, m_roomId, uid);
    event.data["user"] = userInfo;
    buildUsersList(event.data);
    m_roomSrv->notifyEvent(event);
}

// Room api json of one rtc user (room listing and Publish events share the
// same shape). Reads the session tables of the user, so call it before they
// are modified to keep the reported counters.
json Room::makeRtcUserJson(std::shared_ptr<User> user_ptr) {
    json user_json = json::object();
    user_json["type"] = "rtc";
    user_json["uid"] = m_roomId + "/" + user_ptr->uid();
    user_json["streamDir"] = user_ptr->userTypeDescGet();
    user_json["appId"] = m_roomId;
    user_json["streamId"] = user_ptr->uid();
    user_json["publishers"] = user_ptr->m_publish_sessions.size();
    user_json["subscribers"] = user_ptr->m_subscribe_sessions.size();
    return user_json;
}

// Insert a user; returns true when the user was newly created, false when
// it already existed. Events are fired by the callers that know whether the
// join starts a publish or subscribe flow.
bool Room::userAdd(const std::string& uid, UserType _t, std::string _desc) {
    auto iter = m_users.find(uid);
    if (iter != m_users.end()) {
        LOG_I("user has join uid:%s, roomId:%s;%s", uid.c_str(), m_roomId.c_str(), _desc.c_str() );
        return false;
    }
    auto user_ptr = std::make_shared<User>(uid, m_roomId, _t);
    m_users.insert(std::make_pair(uid, user_ptr));
    LOG_I("user join uid:%s, roomId:%s;%s", uid.c_str(), m_roomId.c_str(), _desc.c_str() );
    return true;
}

void Room::userRemove(const std::string& uid) {
    auto iter = m_users.find(uid);
    if (iter == m_users.end()) {
        LOG_I("user %s not found in room %s", uid.c_str(), m_roomId.c_str());
        return;
    }

    m_users.erase(iter);
    LOG_I("user leave uid:%s, roomId:%s", uid.c_str(), m_roomId.c_str());
}

bool RoomSrv::getRoomStatics(json& data_json) {
    data_json["users"] = json::array();

    for (auto& room_item : m_roomMap) {
        std::shared_ptr<Room> room_ptr = room_item.second;
        room_ptr->buildUsersList(data_json);
    }
    return true;
}

int RoomSrv::getSubscriberStatics(const std::string& roomId, const std::string& uid, json& data_json) {
    auto iter = m_roomMap.find(roomId);
    if (iter == m_roomMap.end()) {
        LOG_I("the roomid(%s) does not exist", roomId.c_str());
        return -1;
    }
    std::shared_ptr<Room> room_ptr = iter->second;
    if (!room_ptr) {
        LOG_E("the room(%s) is null", roomId.c_str());
        return -1;
    }

    // P2-B3: the stream registry is the single source of subscriber stats.
    // Every WHEP subscription is a RtcSinkWriter attached to a MediaStream;
    // walk the sinks and list the consumer tracks owned by the requesting
    // user. Entries are sorted by ssrc so the json keeps the stable order
    // the session-table traversal used to produce.
    struct SubscriberEntry {
        uint32_t ssrc;
        json data;
    };
    std::vector<SubscriberEntry> entries;

    for (auto& stream_item : StreamMgr::m_streams) {
        for (auto& writer_item : stream_item.second->m_writers) {
            auto sink_ptr = std::dynamic_pointer_cast<RtcSinkWriter>(writer_item.second);
            if (!sink_ptr) {
                continue;
            }
            std::shared_ptr<RtcConsumer> consumers[2] = {
                sink_ptr->video_consumer(), sink_ptr->audio_consumer()};
            for (auto& consumer_ptr : consumers) {
                if (!consumer_ptr || consumer_ptr->get_uid() != uid
                        || consumer_ptr->get_roomid() != roomId) {
                    continue;
                }
                SubscriberEntry entry;
                entry.ssrc = consumer_ptr->get_rtp_ssrc();
                consumer_ptr->get_statics(entry.data);
                entries.push_back(std::move(entry));
            }
        }
    }

    std::sort(entries.begin(), entries.end(),
              [](const SubscriberEntry& a, const SubscriberEntry& b) {
                  return a.ssrc < b.ssrc;
              });

    data_json["list"] = json::array();
    for (auto& entry : entries) {
        data_json["list"].emplace_back(std::move(entry.data));
    }
    data_json["count"] = (int)entries.size();
    return 0;
}

int RoomSrv::getPublisherStatics(const std::string& roomId, const std::string& uid, json& data_json) {
    auto iter = m_roomMap.find(roomId);
    if (iter == m_roomMap.end()) {
        LOG_I("the roomid(%s) does not exist", roomId.c_str());
        return -1;
    }
    std::shared_ptr<Room> room_ptr = iter->second;
    if (!room_ptr) {
        LOG_E("the room(%s) is null", roomId.c_str());
        return -1;
    }

    std::shared_ptr<User> rtc_user_ptr = room_ptr->getUser(uid);
    if (rtc_user_ptr && !rtc_user_ptr->isLive()) {
        auto iter = rtc_user_ptr->m_publish_sessions.begin();
        if (iter == rtc_user_ptr->m_publish_sessions.end()) {
            data_json["count"] = 0;
            return 0;
        }

        std::shared_ptr<RtcSession> session_ptr = iter->second;
        if (!session_ptr) {
            data_json["count"] = 0;
            return 0;
        }
        if (session_ptr->get_ssrc2producers().size() == 0) {
            data_json["count"] = 0;
            return 0;
        }

        data_json["list"]  = json::array();
        int count = 0;
        for (auto item : session_ptr->get_ssrc2producers()) {
            if (item.first == item.second->get_rtx_ssrc()) {
                continue;
            }
            json publisher_data = json::object();

            item.second->get_statics(publisher_data);
            data_json["list"].emplace_back(publisher_data);
            count++;
        }
        data_json["count"] = count;
    } else {
        LOG_I("the rtc user(%s) does not exist", uid.c_str());
    }

    return 0;
}

} // namespace nsMedia
