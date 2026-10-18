
// WHIP/WHEP HTTP signaling entry points.
//
// Everything related to handling publish/subscribe requests received via
// the WHIP/WHEP HTTP API lives here: room lookup, SDP offer parsing and
// answer assembly for each request, session creation and teardown.
// Pure room state bookkeeping lives in room_state.cpp.

#include "RoomSrv.h"
#include "RtcSrv.h"
#include "User.hpp"
#include "SupportRtcInfo.hpp"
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
#include "RtcSinkWriter.hpp"
#include "net/http/HttpCommon.hpp"
#include "utils/logger.hpp"
#include "utils/uuid.hpp"
#include <unordered_map>

namespace nsMedia {
using json = nlohmann::json;

/**
 * @brief handle whip publish
 *
 * @param roomId
 * @param userid
 * @param sdp
 * @param[out] resp_sdp
 * @param[out] session_id
 * @param[out] err_msg
 * @return int
 */
int RoomSrv::handlePublish(const std::string& roomId, const std::string& userid, const std::string& sdp,
                std::string& resp_sdp, std::string& session_id, std::string& err_msg) {
    std::shared_ptr<Room> room_ptr = getOrCreateRoomService(roomId);
    if (!room_ptr) {
        err_msg = "get or create roomid ";
        err_msg += roomId + " error";
        LOG_E("%s", err_msg.c_str());
        return -1;
    }
    return room_ptr->whipPublish(userid, sdp, resp_sdp, session_id, err_msg);
}

int RoomSrv::whipUnpublisher(const std::string& roomId, const std::string& uid, std::string& err_msg) {
    auto iter = m_roomMap.find(roomId);
    if (iter == m_roomMap.end()) {
        err_msg = "get room error by roomid ";
        err_msg += roomId;
        return -1;
    }
    std::shared_ptr<Room> room_ptr = iter->second;
    if (!room_ptr) {
        std::string err_msg = "get room error by roomid ";
        err_msg += roomId;
        return -1;
    }
    return room_ptr->whipUnpublish(uid, err_msg);
}

int RoomSrv::whipUnpublisher(const std::string& roomId, const std::string& uid, const std::string& sessionid, std::string& err_msg) {
    auto iter = m_roomMap.find(roomId);
    if (iter == m_roomMap.end()) {
        err_msg = "get room error by roomid ";
        err_msg += roomId;
        return -1;
    }
    std::shared_ptr<Room> room_ptr = iter->second;
    if (!room_ptr) {
        std::string err_msg = "get room error by roomid ";
        err_msg += roomId;
        return -1;
    }
    return room_ptr->whipUnpublish(uid, sessionid, err_msg);
}

int RoomSrv::whipSubscriber(const std::string& roomId, const std::string& remote_uid,
            const std::string& data, std::string& resp_sdp, std::string& session_id, std::string& err_msg) {
    auto iter = m_roomMap.find(roomId);
    if (iter == m_roomMap.end()) {
        err_msg = "get room error by roomid ";
        err_msg += roomId;
        return -1;
    }
    std::shared_ptr<Room> room_ptr = iter->second;
    if (!room_ptr) {
        std::string err_msg = "get room error by roomid ";
        err_msg += roomId;
        return -1;
    }
    std::string uid = make_uuid();
    return room_ptr->whepSubscribe(uid, remote_uid, data, resp_sdp, session_id, err_msg);
}

int RoomSrv::whipUnsubscriber(const std::string& roomId, const std::string& uid, const std::string& remote_uid,
                    std::string& err_msg) {
    auto iter = m_roomMap.find(roomId);
    if (iter == m_roomMap.end()) {
        err_msg = "get room error by roomid ";
        err_msg += roomId;
        return -1;
    }
    std::shared_ptr<Room> room_ptr = iter->second;
    if (!room_ptr) {
        err_msg = "get room error by roomid ";
        err_msg += roomId;
        return -1;
    }
    return room_ptr->whepUnsubscribe(uid, remote_uid, err_msg);
}

int RoomSrv::whipUnsubscriber(const std::string& roomId, const std::string& uid, const std::string& remote_uid,
                    const std::string& sessionid, std::string& err_msg) {
    auto iter = m_roomMap.find(roomId);
    if (iter == m_roomMap.end()) {
        err_msg = "get room error by roomid ";
        err_msg += roomId;
        return -1;
    }
    std::shared_ptr<Room> room_ptr = iter->second;
    if (!room_ptr) {
        err_msg = "get room error by roomid ";
        err_msg += roomId;
        return -1;
    }
    return room_ptr->whepUnsubscribe(uid, remote_uid, sessionid, err_msg);
}

std::string Room::getUidByJson(const json& data_json) {
    std::string uid;

    auto uid_json = data_json.find("uid");
    if (uid_json == data_json.end()) {
        return uid;
    }
    if (!uid_json->is_string()) {
        return uid;
    }

    uid = uid_json->get<std::string>();
    return uid;
}

int Room::whipPublish(const std::string& uid, const std::string& data,
                        std::string& resp_sdp, std::string& session_id, std::string& err_msg) {
    std::string sdp = data;
    std::shared_ptr<User> user_ptr;

    err_msg = "ok";
    // 1, get or add user; PublishStart fires once when the user first joins
    // the room (same payload shape as the room api listing, 0 sessions yet).
    bool first_join = userAdd(uid, UserType::RtcUser, "handle publish");
    user_ptr = getUser(uid);
    if (!user_ptr || user_ptr->isLive()) {
        err_msg = "uid conflicts with an existing live user";
        LOG_E("publish uid(%s) conflicts with an existing live user", uid.c_str());
        return -1;
    }
    if (first_join) {
        notifyUserEvent(RoomEventType::PublishStart, uid, makeRtcUserJson(user_ptr));
    }

    //2, parse sdp
    json info_json = user_ptr->parse_remote_sdp(sdp);
    //LOG_I("publish sdp json:%s", info_json.dump().c_str());

    // 1) get remote media info
    RtcMediaInfo info = RtcMediaInfo::parse_from(info_json);
    //LOG_I("http publish get input sdp dump:\r\n%s", info.dump().c_str());

    // 2) get support media info
    RtcMediaInfo support_info;
    get_support_rtc_media(info, support_info);
    //LOG_I("http publish support info sdp dump:\r\n%s", support_info.dump().c_str());

    // 3 create rtc session
    std::shared_ptr<RtcSession> session_ptr = RtcSession::create(m_env, m_roomId, uid,
                                                    this, RTC_DIRECTION_RECV, support_info,
                                                    m_roomSrv->session_mgr());
    session_ptr->m_send_udp_cbk = m_roomSrv->udp_sender();
    session_ptr->set_remote_finger_print(info.finger_print);
    for (auto media_item : support_info.medias) {
        if (media_item.rtp_encodings.empty()) {
            std::stringstream ss;
            ss << "publish media rtp encodings is empty, mid:" << media_item.mid
               << ", media type:" << media_item.media_type << ", protocal:" << media_item.protocol;
            err_msg = ss.str();
            LOG_E("%s", ss.str().c_str());
            return -1;
        }
        session_ptr->create_producer(media_item);
    }

    support_info.ice.ice_pwd = session_ptr->get_user_pwd();
    support_info.ice.ice_ufrag = session_ptr->get_username_fragment();

    support_info.finger_print.type = info.finger_print.type;
    FingerPrintInfo fingerprint = session_ptr->get_local_finger_print(info.finger_print.type);
    support_info.finger_print.hash = fingerprint.value;

    CANDIDATE_INFO candidate_data = {
        .foundation = "0",
        .component  = 1,
        .transport  = "udp",
        .priority   = 2113667327,
        .ip         = session_ptr->get_candidates_ip(),
        .port       = session_ptr->get_candidates_port(),
        .type       = "host"
    };

    support_info.candidates.push_back(candidate_data);

    // suppot publish rtc information is ready
    resp_sdp = rtc_media_info_2_sdp(support_info);

    user_ptr->m_publish_sessions[session_ptr->get_id()] = session_ptr;
    session_id = session_ptr->get_id();
    LOG_I("http publish response sessionid:%s\nsdp=[\n%s\n]", session_id.c_str(), resp_sdp.c_str());

    return 0;
}

int Room::whipUnpublish(const std::string& uid, const std::string& sessionid, std::string& err_msg) {
    std::shared_ptr<User> user_ptr;
    err_msg = "ok";

    user_ptr = getUser(uid);
    if (!user_ptr || user_ptr->isLive()) {
        err_msg = "uid doesn't exist";
        return -1;
    }

    auto session_iter = user_ptr->m_publish_sessions.find(sessionid);
    if (session_iter == user_ptr->m_publish_sessions.end()) {
        err_msg = "peer connection id doesn't exist";
        return -1;
    }
    std::shared_ptr<RtcSession> session_ptr = session_iter->second;
    user_ptr->m_publish_sessions.erase(session_iter);

    // Tear down the webrtc session: unpublish the media trackers and leave
    // the session manager. Without this the session lingers until the
    // 20s rtc user timeout reaps it. The session teardown chain also drops
    // the MediaStream publisher state (Room::on_unpublish), so no extra
    // stream bookkeeping is needed here.
    session_ptr->close_session();

    // Drop the room entry when the user holds no sessions anymore, so the
    // room api stops listing a publisher that already sent WHIP DELETE.
    // PublishStop fires with the same payload shape as before the move.
    if (user_ptr->m_publish_sessions.empty() && user_ptr->m_subscribe_sessions.empty()) {
        userRemove(uid);
        notifyUserEvent(RoomEventType::PublishStop, uid, makeRtcUserJson(user_ptr));
    }
    return 0;
}

int Room::whipUnpublish(const std::string& uid, std::string& err_msg) {
    std::shared_ptr<User> user_ptr;
    err_msg = "ok";

    user_ptr = getUser(uid);
    if (!user_ptr || user_ptr->isLive()) {
        err_msg = "uid doesn't exist";
        return -1;
    }

    auto session_iter = user_ptr->m_publish_sessions.begin();
    if (session_iter == user_ptr->m_publish_sessions.end()) {
        err_msg = "peer connection id doesn't exist";
        return -1;
    }
    std::shared_ptr<RtcSession> session_ptr = session_iter->second;
    user_ptr->m_publish_sessions.erase(session_iter);

    // Same teardown chain as the sessionid overload: the session destructor
    // drops the MediaStream publisher state via Room::on_unpublish.
    session_ptr->close_session();
    return 0;
}

std::shared_ptr<RtcSession> Room::createSubscribeSession(std::shared_ptr<User> user_ptr,
                                                         const RtcMediaInfo& remote_info,
                                                         RtcMediaInfo& support_info) {
    auto session_ptr = RtcSession::create(m_env, m_roomId, user_ptr->uid(), this,
                                                    RTC_DIRECTION_SEND, support_info,
                                                    m_roomSrv->session_mgr());
    session_ptr->m_send_udp_cbk = m_roomSrv->udp_sender();
    session_ptr->set_remote_finger_print(remote_info.finger_print);
    user_ptr->m_subscribe_sessions[session_ptr->get_id()] = session_ptr;
    return session_ptr;
}

void Room::fillSubscribeAnswerSdp(std::shared_ptr<User> user_ptr, std::shared_ptr<RtcSession> session_ptr,
                                  const RtcMediaInfo& remote_info, RtcMediaInfo& support_info,
                                  std::string& resp_sdp, std::string& session_id) {
    support_info.ice.ice_pwd = session_ptr->get_user_pwd();
    support_info.ice.ice_ufrag = session_ptr->get_username_fragment();

    support_info.finger_print.type = remote_info.finger_print.type;
    FingerPrintInfo fingerprint = session_ptr->get_local_finger_print(remote_info.finger_print.type);
    support_info.finger_print.hash = fingerprint.value;

    CANDIDATE_INFO candidate_data = {
        .foundation = "0",
        .component  = 1,
        .transport  = "udp",
        .priority   = 2113667327,
        .ip         = session_ptr->get_candidates_ip(),
        .port       = session_ptr->get_candidates_port(),
        .type       = "host"
    };
    support_info.candidates.push_back(candidate_data);

    resp_sdp = rtc_media_info_2_sdp(support_info);
    session_id = session_ptr->get_id();
}

int Room::handleHttpWebrtcSubscribe(std::shared_ptr<User> user_ptr, std::shared_ptr<User> remote_user_ptr, const std::string& data,
                    std::string& resp_sdp, std::string& session_id, std::string& err_msg) {
    std::string uid = user_ptr->uid();
    std::string remote_uid = remote_user_ptr->uid();

    if (remote_user_ptr->m_publish_sessions.empty()) {
        err_msg = "subscriber pcid doesn't exist";
        LOG_E("subscribe uid(%s) doesn't exist", uid.c_str());
        return -1;
    }

    auto remote_session_iter = remote_user_ptr->m_publish_sessions.begin();
    std::shared_ptr<RtcSession> remote_session_ptr = remote_session_iter->second;
    std::vector<PublisherInfo> publishers = remote_session_ptr->get_publishs_information();

    std::string sdp = data;

    json info_json = user_ptr->parse_remote_sdp(sdp);
    //LOG_I("http subscribe sdp json:%s", info_json.dump().c_str());

    RtcMediaInfo info = RtcMediaInfo::parse_from(info_json);
    //LOG_I("http subscribe input media info:\r\n%s", info.dump().c_str());

    RtcMediaInfo support_info;
    get_support_rtc_media(info, support_info);

    /******************* add ssrc info from publisher *************************/
    for (auto& media : support_info.medias) {
        for (auto info : publishers) {
            if (info.media_type == media.media_type) {
                auto publisher_ptr =  remote_session_ptr->get_producer(info.mid);
                if (!publisher_ptr) {
                    LOG_E("fail to get publisher by mid:%d", info.mid);
                    err_msg = "fail to get publisher by mid";
                    return -1;
                }
                media.ssrc_infos    = publisher_ptr->get_media_info().ssrc_infos;
                media.ssrc_groups   = publisher_ptr->get_media_info().ssrc_groups;
                media.msid          = publisher_ptr->get_media_info().msid;
                media.publisher_id  = publisher_ptr->get_publisher_id();
                media.src_mid       = info.mid;
                break;
            }
        }
    }

    /********************** create subscribe session **************************/
    auto session_ptr = createSubscribeSession(user_ptr, info, support_info);

    /***************** create subscribers and the stream sink *****************/
    // P2-B2 unified egress: the subscribe session owns one RtcSinkWriter
    // attached to the MediaStream of the source (key "roomId/uid"). The
    // sink receives FLV frames and repacks them to RTP per track.
    std::string sink_key = m_roomId;
    sink_key += "/";
    sink_key += remote_uid;
    auto sink = std::make_shared<RtcSinkWriter>(sink_key);
    for (auto media_item : support_info.medias) {
        auto subscirber_ptr = session_ptr->create_consumer(remote_uid, media_item, media_item.publisher_id, this);
        subscirber_ptr->set_stream_type(RTC_STREAM_TYPE);
        sink->attach_consumer(subscirber_ptr);
    }
    session_ptr->set_sink_writer(sink);
    StreamMgr::add_player(sink);

    /********************** add ice and finger print **************************/
    fillSubscribeAnswerSdp(user_ptr, session_ptr, info, support_info, resp_sdp, session_id);

    LOG_I("subscribe sdp:%s", resp_sdp.c_str());

    return 0;
}

int Room::handleHttpLiveSubscribe(std::shared_ptr<User> user_ptr, std::shared_ptr<LiveUserInfo> remote_user_ptr, const std::string& data,
                    std::string& resp_sdp, std::string& session_id, std::string& err_msg) {
    std::string remote_uid = remote_user_ptr->uid();

    std::string sdp = data;

    json info_json = user_ptr->parse_remote_sdp(sdp);
    //LOG_I("http subscribe sdp json:%s", info_json.dump().c_str());

    RtcMediaInfo info = RtcMediaInfo::parse_from(info_json);
    //LOG_I("http subscribe input media info:\r\n%s", info.dump().c_str());

    RtcMediaInfo support_info;
    get_support_rtc_media(info, support_info);

    remote_user_ptr->make_video_cname();
    remote_user_ptr->make_audio_cname();

    // The live user may start before its ssrcs are assigned (media not yet
    // ready when the subscribe arrives); assign once here so the answer and
    // the actual send ssrc always match.
    ensureLiveSsrcAssigned(remote_user_ptr);

    /******************* add ssrc info from publisher *************************/
    for (auto& media : support_info.medias) {
        // The client's offer carries its own placeholder ssrcs; drop them so
        // the answer and the send ssrc both use the live publisher's ssrcs.
        // Keeping the offer's entries would make the subscriber bind to one
        // ssrc while we send with another.
        media.ssrc_infos.clear();
        media.ssrc_groups.clear();

        std::string pid;

        //index == 0, video; index == 1, audio
        for (int index = 0; index < 2; index++) {
           SSRC_INFO ssrc_group_item;
           SSRC_INFO rtx_ssrc_group_item;
           SSRC_GROUPS group;
           group.semantics = "FID";
           std::string cname;

           if ((index == 0) && (media.media_type != "video")) {
               continue;
           }

           if ((index == 1) && (media.media_type != "audio")) {
               continue;
           }
           if (index == 0) {
               cname = remote_user_ptr->get_video_cname();
           } else if (index == 1) {
               cname = remote_user_ptr->get_audio_cname();
           }
           ssrc_group_item.attribute = "cname";
           ssrc_group_item.value = cname;
           rtx_ssrc_group_item.attribute = "cname";
           rtx_ssrc_group_item.value = cname;

           if (index == 0) {
               ssrc_group_item.ssrc = remote_user_ptr->video_ssrc();
               rtx_ssrc_group_item.ssrc = remote_user_ptr->video_rtx_ssrc();
               media.ssrc_infos.push_back(ssrc_group_item);
               media.ssrc_infos.push_back(rtx_ssrc_group_item);

               group.ssrcs.push_back(remote_user_ptr->video_ssrc());
               group.ssrcs.push_back(remote_user_ptr->video_rtx_ssrc());
               media.msid = remote_user_ptr->video_msid();
           } else if (index == 1) {
               ssrc_group_item.ssrc = remote_user_ptr->audio_ssrc();
               media.ssrc_infos.push_back(ssrc_group_item);

               group.ssrcs.push_back(remote_user_ptr->audio_ssrc());
               media.msid = remote_user_ptr->audio_msid();
           }

           std::stringstream ss_debug;
           ss_debug << "ssrc infos:" << "\r\n";
           for (auto ssrc_info_item : media.ssrc_infos) {
               ss_debug << "attribute:" << ssrc_info_item.attribute
                       << ", value:" << ssrc_info_item.value
                       << ", ssrc:" << ssrc_info_item.ssrc
                       << "\r\n";
           }

        if( media.media_type != "audio" ){
            // LOG_I("==================not grp");
            media.ssrc_groups.push_back(group);
        }

           for (auto ssrc_group_item : media.ssrc_groups) {
               ss_debug << "semantics:" << ssrc_group_item.semantics << " ";
               ss_debug << "ssrcs: ";
               for (auto ssrc : ssrc_group_item.ssrcs) {
                   ss_debug << ssrc << " ";
               }
               ss_debug << "\r\n";
           }

           // Live source pid: the stable stream key, the same key space rtc
           // publishers use in the room route table.
           media.publisher_id  = m_roomId;
           media.publisher_id += "/";
           media.publisher_id += remote_user_ptr->uid();
           // Source track index for room routing: video=0, audio=1. Never
           // taken from LiveUserInfo mid state - that state is written back
           // from each WHEP offer and is not a stable source identity.
           media.src_mid = (index == 0) ? 0 : 1;
           ss_debug << "msid: " << media.msid << "\r\n";
           ss_debug << "publisher id: " << media.publisher_id << "\r\n";
           ss_debug << "src mid: " << media.src_mid << "\r\n";

           //LOG_I("live media type:%s, debug info:%s", info.media_type.c_str(), ss_debug.str().c_str());
           break;
        }
    }
    std::shared_ptr<RtcSession> session_ptr = createSubscribeSession(user_ptr, info, support_info);

    /***************** create subscribers and the stream sink *****************/
    // P2-B2 unified egress: same sink model as the rtc source path. The
    // sink attaches to the MediaStream the rtmp publisher feeds (key
    // "roomId/uid") and repacks FLV frames to RTP per track.
    std::string sink_key = m_roomId;
    sink_key += "/";
    sink_key += remote_uid;
    auto sink = std::make_shared<RtcSinkWriter>(sink_key);
    for (auto& media_item : support_info.medias) {
        media_item.header_extentions.clear();

        if (media_item.media_type == "audio") {
            media_item.fmtps.clear();
        }
        auto subscirber_ptr = session_ptr->create_consumer(remote_uid, media_item, media_item.publisher_id, this);
        subscirber_ptr->set_stream_type(LIVE_STREAM_TYPE);
        sink->attach_consumer(subscirber_ptr);
    }
    session_ptr->set_sink_writer(sink);
    StreamMgr::add_player(sink);

    /********************** add ice and finger print **************************/
    fillSubscribeAnswerSdp(user_ptr, session_ptr, info, support_info, resp_sdp, session_id);
    //LOG_I("subscribe sdp:%s", resp_sdp.c_str());
    return 0;
}

int Room::whepSubscribe(const std::string& uid, const std::string& remote_uid, const std::string& data,
                        std::string& resp_sdp, std::string& session_id, std::string& err_msg) {
    std::shared_ptr<User> user_ptr;
    std::shared_ptr<User> remote_user_ptr;
    err_msg = "ok";
    userAdd(uid, UserType::RtcUser, "handle subscribe");

    user_ptr = getUser(uid);
    if (!user_ptr || user_ptr->isLive()) {
        err_msg = "subscribe uid doesn't exist";
        LOG_E("subscribe uid(%s) doesn't exist", uid.c_str());
        return -1;
    }
    remote_user_ptr = getUser(remote_uid);
    if (!remote_user_ptr) {
        err_msg = "live subscriber uid doesn't exist";
        LOG_E("live subscribe uid(%s) doesn't exist", remote_uid.c_str());
        return -1;
    }

    if (remote_user_ptr->isLive()) {
        LOG_I("get live subscriber remote uid:%s", remote_uid.c_str());
        return handleHttpLiveSubscribe(user_ptr, remote_user_ptr->live_ptr(), data,
                        resp_sdp, session_id, err_msg);
    }

    return handleHttpWebrtcSubscribe(user_ptr, remote_user_ptr, data,
                        resp_sdp, session_id, err_msg);
}

int Room::whepUnsubscribe(const std::string& uid, const std::string& remote_uid,
                                    const std::string& sessionid, std::string& err_msg) {
    std::shared_ptr<User> user_ptr;

    user_ptr = getUser(uid);
    if (!user_ptr || user_ptr->isLive()) {
        err_msg = "subscribe uid doesn't exist";
        return -1;
    }

    //remove pcid frome user_info's publisher_sessions: key<remote_pcid>, value<RtcSession>
    if (user_ptr->m_subscribe_sessions.empty()) {
        LOG_I("unsubscribe fail to get remote publishers");
        err_msg = "unsubscribe doesn't exist";
        return -1;
    }
    auto subscriber_session_iter = user_ptr->m_subscribe_sessions.find(sessionid);
    if (subscriber_session_iter == user_ptr->m_subscribe_sessions.end()) {
        LOG_I("http unsubscribe fail to find sessionid:%s", sessionid.c_str());
        err_msg = "unsubscribe fail to find sessionid";
        return -1;
    }

    // Tear down the subscriber session: close_sink_writer detaches the sink
    // from the MediaStream writer table (no hanging writer) and
    // close_session leaves the session manager, so the session is not
    // leaked until the rtc user timeout reaps it.
    std::shared_ptr<RtcSession> subscriber_session_ptr = subscriber_session_iter->second;
    user_ptr->m_subscribe_sessions.erase(subscriber_session_iter);
    subscriber_session_ptr->close_session();
    LOG_I("unsubscribe remote uid:%s", uid.c_str());

    // Drop the room entry when the user holds no sessions anymore, so the
    // room api stops listing a subscriber that already sent WHEP DELETE.
    if (user_ptr->m_publish_sessions.empty() && user_ptr->m_subscribe_sessions.empty()) {
        userRemove(uid);
    }
    return 0;
}

int Room::whepUnsubscribe(const std::string& uid, const std::string& remote_uid,
                                        std::string& err_msg) {
    std::shared_ptr<User> user_ptr;

    user_ptr = getUser(uid);
    if (!user_ptr || user_ptr->isLive()) {
        err_msg = "subscribe uid doesn't exist";
        return -1;
    }

    //remove pcid frome user_info's publisher_sessions: key<remote_pcid>, value<RtcSession>
    if (user_ptr->m_subscribe_sessions.empty()) {
        LOG_I("unsubscribe fail to get remote publishers");
        err_msg = "unsubscribe doesn't exist";
        return -1;
    }
    auto subscriber_session_iter = user_ptr->m_subscribe_sessions.begin();

    // Tear down the subscriber session: close_sink_writer detaches the sink
    // from the MediaStream writer table (no hanging writer) and
    // close_session leaves the session manager, so the session is not
    // leaked until the rtc user timeout reaps it.
    std::shared_ptr<RtcSession> subscriber_session_ptr = subscriber_session_iter->second;
    user_ptr->m_subscribe_sessions.erase(subscriber_session_iter);
    subscriber_session_ptr->close_session();
    LOG_I("unsubscribe remote uid:%s", uid.c_str());

    // Drop the room entry when the user holds no sessions anymore, so the
    // room api stops listing a subscriber that already sent WHEP DELETE.
    if (user_ptr->m_publish_sessions.empty() && user_ptr->m_subscribe_sessions.empty()) {
        userRemove(uid);
    }
    return 0;
}

} // namespace nsMedia
