#include "RtcBaseSession.hpp"
#include "RtpReceiver.h"
#include "Udp.hpp"
#include "RtcProducer.hpp"
#include "RtcConsumer.hpp"
#include "RtcSession.hpp"
#include "utils/logger.hpp"
#include "ProtooPub.hpp"
#include <functional>
#include <memory>
namespace nsMedia {
RtcBaseSession::RtcBaseSession(const std::string& roomId, const std::string& uid,
                    RoomCbkI* room, int session_direction,
                    const RtcMediaInfo& media_info, EnvironmentBase* _env):m_roomId(roomId)
                            , m_uid(uid)
                            , room_(room)
                            , m_direction(session_direction)
                            , m_mediaInfo(media_info)
                            , m_env(_env) {
    LOG_I("RtcBaseSession construct direction:%s, roomId:%s, uid:%s",
            (m_direction == RTC_DIRECTION_SEND) ? "send" : "receive",
            roomId.c_str(), uid.c_str());
    m_producerMgr = std::make_shared<RtcProducerMgr>();
    m_consumerMgr = std::make_shared<RtcConsumerMgr>();
}
    
RtcBaseSession::~RtcBaseSession() {

    if (m_direction == RTC_DIRECTION_SEND) {
        // Subscriber cleanup is owned by the session sink (RtcSinkWriter);
        // no per-consumer room callback is needed anymore.
        m_consumerMgr->clear_trackrs(nullptr);
    }
    if (m_direction == RTC_DIRECTION_RECV) {
        m_producerMgr->clear_trackers(std::bind(&RoomCbkI::on_unpublish, room_, std::placeholders::_1));
    }

    LOG_I("RtcBaseSession destruct direction:%s, roomId:%s, uid:%s",
            (m_direction == RTC_DIRECTION_SEND) ? "send" : "receive",
            m_roomId.c_str(), m_uid.c_str());
}

size_t RtcBaseSession::get_producer_count() {
    return m_producerMgr->get_producer_count();
}
    std::map<uint32_t, std::shared_ptr<RtcProducer>>& RtcBaseSession::get_ssrc2producers(){
        return m_producerMgr->get_ssrc2producers();
    }

    std::shared_ptr<RtcConsumer> RtcBaseSession::create_consumer(const std::string &remote_uid,
                                                                        const MEDIA_RTC_INFO &media_info,
                                                                        const std::string &pid, RoomCbkI *room_cb) {
        RtcConsumerCreateReq req;
        req.media_info = media_info;
        req.pid = pid;
        req.remote_uid = remote_uid;
        req.room = room_cb;
        req.roomid = m_roomId;
        req.uid = m_uid;
        req.session = this;
        return m_consumerMgr->create_tracker(req);
    }

std::shared_ptr<RtcConsumer> RtcBaseSession::get_consumer(uint32_t ssrc) {
    return m_consumerMgr->get_consumer(ssrc);
}

std::map<uint32_t, std::shared_ptr<RtcConsumer>>& RtcBaseSession::get_ssrc2consumers() {
    return m_consumerMgr->get_ssrc2consumers();
}

// [todo] 实际应该名称是创建tracker
void RtcBaseSession::create_producer(const MEDIA_RTC_INFO& media_info) {

    PublisherCreateTrackerReq req;
    req.media_info = media_info;
    req.room = room_;
    req.roomid = m_roomId;
    req.uid = m_uid;
    req.rtc_session = this;
    bool bRe = m_producerMgr->create_tracker(req);
    if(!bRe){
        LOG_E("create tracker err");
    }
}

void RtcBaseSession::remove_producer(const MEDIA_RTC_INFO& media_info) {
    m_producerMgr->remove_tracker(media_info);
}

int RtcBaseSession::remove_producer(int mid, const std::string& media_type) {
    bool bRe = m_producerMgr->remove_producer(mid, media_type);
    return bRe?0:RM_PUBLISH_ERROR;
}

std::vector<PublisherInfo> RtcBaseSession::get_publishs_information() {
    return m_producerMgr->get_publishs_information();
}

std::shared_ptr<RtcProducer> RtcBaseSession::get_producer(int mid) {

    return m_producerMgr->get_tracker(mid);
}

std::shared_ptr<RtcProducer> RtcBaseSession::get_producer(uint32_t ssrc) {

    return m_producerMgr->get_tracker(ssrc);
}

void RtcBaseSession::send_plaintext_data(uint8_t* data, size_t data_len) {
    if (!m_send_udp_cbk) {
        MS_THROW_ERROR("single udp server is not inited");
    }
    if (m_remoteAddr->getIp().empty() || m_remoteAddr->getPort() == 0) {
        MS_THROW_ERROR("remote address is not inited");
    }
    auto addr = *m_remoteAddr;
    m_send_udp_cbk( addr, (char*)data, data_len);
}
}