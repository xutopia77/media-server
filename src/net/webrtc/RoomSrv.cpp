
// Room / RoomSrv composition core.
//
// RoomSrv owns the room table and the event listener registry; Room owns
// the member table (m_users) and acts as the signaling callback hub.
// Per-area implementations live in their own files:
//   whip_signal.cpp        - WHIP/WHEP HTTP signaling entry points
//   sdp_answer_builder.cpp - live ssrc/msid allocation
//   room_state.cpp         - user table (rtc + live source), timers, statistics
//   live_bridge.cpp        - rtmp -> rtc live source ingest
// WHEP media egress lives in RtcSinkWriter, attached to the MediaStream
// writer table (P2-B2 unified egress); Room carries no media routing.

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

Room::Room(EnvironmentBase* _env, const std::string &roomId, std::shared_ptr<RoomSrv> roomSrvPtr_) :
    TimerInterface(_env, 2000), m_roomId(roomId) {
        m_env = _env;
        m_roomSrv = roomSrvPtr_;
    start_timer();
}

Room::~Room() {
    stop_timer();
    m_users.clear();
}

void Room::on_unpublish(const std::string& stream_id) {
    // The publisher session is gone: drop the MediaStream publisher state.
    // StreamMgr closes every attached writer (RtcSinkWriter included), which
    // is the EOF-style cleanup path for the subscribers of this stream.
    // Called once per track of the publish session; extra calls are no-ops.
    StreamMgr::remove_publisher(stream_id);
    LOG_I("unpublish stream id:%s", stream_id.c_str());
}

void Room::on_request_keyframe(const std::string& pid, const std::string& sid, uint32_t media_ssrc) {
    LOG_I("request keyframe publisherid:%s, subscriberid:%s, media ssrc:%u", pid.c_str(), sid.c_str(), media_ssrc);

    for(auto user : m_users) {
        for (auto session_item : user.second->m_publish_sessions) {
            auto session_ptr = session_item.second;

            auto publisher_ptr = session_ptr->get_producer(media_ssrc);
            if (!publisher_ptr) {
                continue;
            }
            if (publisher_ptr->get_publisher_id() == pid) {
                LOG_I("request keyframe from uid(%s), pid(%s)", user.first.c_str(), pid.c_str());
                publisher_ptr->request_keyframe(media_ssrc);
                break;
            }
        }
    }
}

RoomSrv::RoomSrv(EnvironmentBase* _env){
    m_env = _env;
}

RoomSrv::~RoomSrv(){
}

void RoomSrv::addEventListener(IRoomEventListener* listener) {
    std::lock_guard<std::mutex> lock(m_listeners_mutex);
    m_event_listeners.push_back(listener);
}

void RoomSrv::removeEventListener(IRoomEventListener* listener) {
    std::lock_guard<std::mutex> lock(m_listeners_mutex);
    auto it = std::find(m_event_listeners.begin(), m_event_listeners.end(), listener);
    if (it != m_event_listeners.end()) {
        m_event_listeners.erase(it);
    }
}

void RoomSrv::notifyEvent(const RoomEvent& event) {
    std::lock_guard<std::mutex> lock(m_listeners_mutex);
    for (auto listener : m_event_listeners) {
        listener->onRoomEvent(event);
    }
}

void RoomSrv::removeRoomService(const std::string& roomId) {
    auto iter = m_roomMap.find(roomId);
    if (iter == m_roomMap.end()) {
        return;
    }
    m_roomMap.erase(iter);
}

std::shared_ptr<Room> RoomSrv::getOrCreateRoomService(const std::string& roomId) {
    auto iter = m_roomMap.find(roomId);
    if (iter != m_roomMap.end()) {
        return iter->second;
    }
    auto room_ptr = std::make_shared<Room>(m_env, roomId, shared_from_this() );
    m_roomMap.insert(std::make_pair(roomId, room_ptr));
    return room_ptr;
}

} // namespace nsMedia
