
#ifndef _ROOM_SRV_H
#define _ROOM_SRV_H

#include "StreamMgr.hpp"
#include "RtcSessionPub.hpp"
#include "User.hpp"
#include "TimerInterf.hpp"
#include "RoomEvent.hpp"
#include "json.hpp"
#include <stddef.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <mutex>
namespace nsMedia {
using json = nlohmann::json;

class RoomSrv;

class Room : public RoomCbkI, public TimerInterface {
private:
    // users in this room: rtc users and live source users. Keyed by uid.
    std::unordered_map<std::string, std::shared_ptr<User>> m_users; //key: uid, value: User
    // Join as a live source user (rtmp/file -> rtc): creates a User with a
    // LiveUserInfo endpoint on first call, returns the existing user otherwise.
    std::shared_ptr<User> liveUserJoin(const std::string &roomId, const std::string &uid,
                                       std::string _desc);
public:
    std::unordered_map<std::string, std::shared_ptr<User>> &getUsers() { return m_users; }
    // Single member lookup for both rtc and live source users.
    std::shared_ptr<User> getUser(const std::string &uid);
    bool hasRtcUser(const std::string &uid);
    void removeLiveUser(const std::string &roomid, const std::string &uid);

private:
    EnvironmentBase *m_env = nullptr;
    std::string m_roomId;
    std::shared_ptr<RoomSrv> m_roomSrv;
    static uint32_t makeLiveVideoSsrc();
    static uint32_t makeLiveAudioSsrc();
    // Assign rtc send ssrcs of a live user once (guarded on ssrc==0) so an
    // early subscriber never double-assigns.
    void ensureLiveSsrcAssigned(std::shared_ptr<LiveUserInfo> user_ptr);
    // Shared subscribe negotiation helpers: create the RTC_DIRECTION_SEND
    // session for a subscriber and assemble its answer sdp. Source-specific
    // ssrc/mid bookkeeping stays in the per-source handlers.
    std::shared_ptr<RtcSession> createSubscribeSession(std::shared_ptr<User> user_ptr,
                                                       const RtcMediaInfo& remote_info,
                                                       RtcMediaInfo& support_info);
    void fillSubscribeAnswerSdp(std::shared_ptr<User> user_ptr, std::shared_ptr<RtcSession> session_ptr,
                                const RtcMediaInfo& remote_info, RtcMediaInfo& support_info,
                                std::string& resp_sdp, std::string& session_id);

public:
    Room(EnvironmentBase *_env, const std::string &roomId, std::shared_ptr<RoomSrv> roomSrvPtr_);
    virtual ~Room();
    virtual void on_timer() override;

    virtual void on_request_keyframe(const std::string &pid, const std::string &sid, uint32_t media_ssrc) override;
    virtual void on_unpublish(const std::string &pid) override;
    virtual void on_rtmp_callback(const std::string &roomId, const std::string &uid, const std::string &stream_type,
                                  MediaPkt::Ptr pkt_ptr) override;
    virtual void on_update_alive(const std::string &roomId, const std::string &uid, int64_t now_ms) override;

    void rtmpStreamIngest(MediaPkt::Ptr pkt_ptr);

    // Insert a user; returns true when newly created. Publish events are
    // fired by the signaling callers, not here.
    bool userAdd(const std::string& uid, UserType _t, std::string _desc);
    void userRemove(const std::string& uid);
    int whipPublish(const std::string &uid, const std::string &data, std::string &resp_sdp,
                            std::string &session_id, std::string &err_msg);
    int whipUnpublish(const std::string &uid, std::string &err_msg);
    int whipUnpublish(const std::string &uid, const std::string &sessionid, std::string &err_msg);
    int whepSubscribe(const std::string &my_uid, const std::string &remote_uid, const std::string &data,
                              std::string &resp_sdp, std::string &session_id, std::string &err_msg);
    int handleHttpWebrtcSubscribe(std::shared_ptr<User> user_ptr, std::shared_ptr<User> remote_user_ptr,
                                     const std::string &data, std::string &resp_sdp, std::string &session_id,
                                     std::string &err_msg);
    int handleHttpLiveSubscribe(std::shared_ptr<User> user_ptr,
                                   std::shared_ptr<LiveUserInfo> remote_user_ptr, const std::string &data,
                                   std::string &resp_sdp, std::string &session_id, std::string &err_msg);
    int whepUnsubscribe(const std::string &my_uid, const std::string &remote_uid, std::string &err_msg);
    int whepUnsubscribe(const std::string &my_uid, const std::string &remote_uid,
                                const std::string &sessionid, std::string &err_msg);

private:
    std::string getUidByJson(const json &json_obj);
    void notifyUserEvent(RoomEventType eventType, const std::string& uid, const json& userInfo);
    // Room api json of one rtc user, shared by room listing and events.
    json makeRtcUserJson(std::shared_ptr<User> user_ptr);

public:
    void buildUsersList(json& data);
};

class RoomSrv : public std::enable_shared_from_this<RoomSrv>, public StreamMgrCallbackI {
public:
    // UDP send hook for rtc sessions: MediaSrv binds it to the shared media
    // socket of RtcSrv, so RoomSrv can push rtc packets without knowing RtcSrv.
    using UdpSendFunc = std::function<void(uv::SocketAddr&, const char*, unsigned)>;
private:
    std::unordered_map<std::string, std::shared_ptr<Room>> m_roomMap;
    std::vector<IRoomEventListener*> m_event_listeners;
    std::mutex m_listeners_mutex;
    UdpSendFunc m_udp_sender;
    class RtcSessionMgr* m_sessionMgr = nullptr;

public:
    using Ptr = std::shared_ptr<RoomSrv>;
    EnvironmentBase *m_env = nullptr;
    RoomSrv(EnvironmentBase *_env);
    ~RoomSrv();

    void set_udp_sender(UdpSendFunc sender) { m_udp_sender = std::move(sender); }
    const UdpSendFunc& udp_sender() const { return m_udp_sender; }
    // Owned by RtcSrv; injected at assembly time by MediaSrv.
    void set_session_mgr(class RtcSessionMgr* mgr) { m_sessionMgr = mgr; }
    class RtcSessionMgr& session_mgr() const { return *m_sessionMgr; }

    void addEventListener(IRoomEventListener* listener);
    void removeEventListener(IRoomEventListener* listener);
    void notifyEvent(const RoomEvent& event);
    
    virtual void on_publish(const std::string &app, const std::string &streamname) override;
    virtual void on_unpublish(const std::string &app, const std::string &streamname) override;

    // ------ for webrtc statics
    int getPublisherStatics(const std::string &roomId, const std::string &uid, json &data_json);
    int getSubscriberStatics(const std::string &roomId, const std::string &uid, json &data_json);
    bool getRoomStatics(json &data_json);
    // ------ for webrtc whip
    int whipUnsubscriber(const std::string &roomId, const std::string &uid, const std::string &remote_uid,
                          const std::string &sessionid, std::string &err_msg);
    int whipUnsubscriber(const std::string &roomId, const std::string &uid, const std::string &remote_uid,
                          std::string &err_msg);
    int whipSubscriber(const std::string &roomId, const std::string &remote_uid, const std::string &data,
                        std::string &resp_sdp, std::string &session_id, std::string &err_msg);
    int whipUnpublisher(const std::string &roomId, const std::string &uid, const std::string &sessionid,
                         std::string &err_msg);
    int whipUnpublisher(const std::string &roomId, const std::string &uid, std::string &err_msg);
    int handlePublish(const std::string &roomId, const std::string &uid, const std::string &sdp,
                       std::string &resp_sdp, std::string &session_id, std::string &err_msg);
    // ------ other
    void removeRoomService(const std::string &roomId);
    std::shared_ptr<Room> getOrCreateRoomService(const std::string &roomId);
    bool roomHasRtcUid(const std::string &roomId, const std::string &uid);
};

} // namespace nsMedia
#endif
