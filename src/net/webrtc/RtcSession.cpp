#include "RtcSession.hpp"
#include "webrtc_session_manager.hpp"
#include "RtpReceiver.h"
#include "SocketAddr.hpp"
#include "Udp.hpp"
#include "RtcBaseSession.hpp"
#include "Dvr.h"
#include "logger.hpp"
#include "stringex.hpp"
#include "net/stun/StunPkt.hpp"
#include "net/rtprtcp/RtprtcpPub.hpp"
#include "net/rtprtcp/RtpPacket.hpp"
#include "net/rtprtcp/RtcpSr.hpp"
#include "net/rtprtcp/RtcpRr.hpp"
#include "net/rtprtcp/RtcpFbPub.hpp"
#include "net/rtprtcp/RtcpFbNack.hpp"
#include "net/rtprtcp/RtcpPspli.hpp"
#include "net/rtprtcp/RtcpXrDlrr.hpp"
#include "net/rtprtcp/RtcpXrRrt.hpp"
#include "net/rtprtcp/RtcpFbRemb.hpp"
#include "RtcDtls.hpp"
#include "RtcConsumer.hpp"
#include "RtcSinkWriter.hpp"
#include "SrtpSession.hpp"
#include "utils/ipaddress.hpp"
#include "utils/ByteCrypto.hpp"
#include "utils/timeex.hpp"
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <map>
#include <vector>
#include <assert.h>
#include <stdio.h>
#include <openssl/asn1.h>
#include <openssl/bn.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/rsa.h>
#include <openssl/ssl.h>
namespace nsMedia {

using namespace nsMedia_stun;





RtcSession::RtcSession(EnvironmentBase* _env, const std::string& roomId, const std::string& uid,
                RoomCbkI* room, int session_direction, const RtcMediaInfo& media_info,
                RtcSessionMgr& session_mgr)
                :RtcBaseSession(roomId, uid, room, session_direction, media_info, _env)
            , TimerInterface(_env, 500)
            , m_sessionMgr(session_mgr)
            , m_bitrate_estimate(this) {
    
    m_username_fragment = ByteCrypto::get_random_string(16);
    m_user_pwd          = ByteCrypto::get_random_string(32);

    m_dtls_trans = new RtcDtls(this, _env);

    m_close_session = false;
    start_timer();

    m_last_xr_ntp.ntp_sec  = 0;
    m_last_xr_ntp.ntp_frac = 0;
    LOG_I("RtcSession construct username fragement:%s, user password:%s, roomid:%s, uid:%s, direction:%s",
        m_username_fragment.c_str(), m_user_pwd.c_str(), m_roomId.c_str(), m_uid.c_str(),
        (m_direction == RTC_DIRECTION_SEND) ? "send" : "receive");
}

std::shared_ptr<RtcSession> RtcSession::create(EnvironmentBase* _env, const std::string& roomId,
                const std::string& uid, RoomCbkI* room, int session_direction,
                const RtcMediaInfo& media_info, RtcSessionMgr& session_mgr) {
    std::shared_ptr<RtcSession> session_ptr = std::make_shared<RtcSession>(_env, roomId, uid,
                                                    room, session_direction, media_info, session_mgr);
    session_ptr->register_self();
    return session_ptr;
}

void RtcSession::register_self() {
    if (m_registered) {
        return;
    }
    m_registered = true;
    m_sessionMgr.insert_by_ufrag(m_username_fragment, shared_from_this());
    LOG_I("webrtc session registered by key:%s", m_username_fragment.c_str());
}

RtcSession::~RtcSession() {
    stop_timer();

    // Detach the subscribe sink first so the MediaStream writer table never
    // outlives this session's consumers (base dtor clears them below).
    close_sink_writer();

    if (!m_close_session) {
        m_close_session = true;
        if (m_direction == RTC_DIRECTION_RECV) {
            for (auto item : m_mediaInfo.medias) {
                LOG_I("start remove publish, media type:%s", item.media_type.c_str());
                RtcBaseSession::remove_producer(item);
            }
        }
        // close_session() normally removed both registry entries already.
        // This dtor path only runs for sessions destroyed without
        // close_session() (e.g. an abrupt user teardown); shared_from_this()
        // is not usable here, so fall back to removing by key.
        m_sessionMgr.remove_by_ufrag(m_username_fragment);
        m_sessionMgr.remove_by_peer(m_peer_id);
    }
    
    if (m_write_srtp) {
        delete m_write_srtp;
        m_write_srtp = nullptr;
    }

    if (m_read_srtp) {
        delete m_read_srtp;
        m_read_srtp = nullptr;
    }

    if (m_dtls_trans) {
        delete m_dtls_trans;
        m_dtls_trans = nullptr;
    }
    LOG_I("RtcSession destruct username fragement:%s, user password:%s, roomid:%s, uid:%s, direction:%s",
        m_username_fragment.c_str(), m_user_pwd.c_str(), m_roomId.c_str(), m_uid.c_str(),
        (m_direction == RTC_DIRECTION_SEND) ? "send" : "receive");
}

void RtcSession::close_session() {
    if (m_close_session) {
        return;
    }
    m_close_session = true;
    // WHEP DELETE: detach the sink from the MediaStream writer table right
    // away so no hanging writer survives the teardown.
    close_sink_writer();
    if (m_direction == RTC_DIRECTION_RECV) {
        for (auto item : m_mediaInfo.medias) {
            LOG_I("start remove publish, media type:%s", item.media_type.c_str());
            RtcBaseSession::remove_producer(item);
        }
    }

    // Drop both routing entries (ufrag + peer address). The peer entry must
    // go now rather than wait for the dtor: a dying-but-referenced session
    // would otherwise swallow packets from a new session reusing the same
    // ip:port.
    m_sessionMgr.remove_by_ufrag(m_username_fragment);
    m_sessionMgr.remove_by_peer(m_peer_id);
}

void RtcSession::bind_peer_address(const std::string& peer_id) {
    if (m_peer_id == peer_id) {
        return;
    }
    if (!m_peer_id.empty()) {
        // Client address drifted (roamed): retire the stale routing entry so
        // the peer table keeps at most one row per session.
        m_sessionMgr.remove_by_peer(m_peer_id);
    }
    m_peer_id = peer_id;
    m_sessionMgr.insert_by_peer(peer_id, shared_from_this());
    LOG_I("webrtc session bound to peer address:%s, ufrag:%s",
        peer_id.c_str(), m_username_fragment.c_str());
}

void RtcSession::close_sink_writer() {
    if (!m_sink_writer) {
        return;
    }
    auto sink = m_sink_writer;
    m_sink_writer = nullptr;
    sink->close_writer();
}

void RtcSession::on_timer() {
    const int64_t XR_RRT_COUNT = 2;
    const int64_t XR_DLRR_COUNT = 2;
    int64_t now_ms = now_millisec();
    m_timer_count++;

    if ((m_timer_count % XR_RRT_COUNT) == 0) {
        send_xr_rrt(now_ms);//for publisher
    }

    if ((m_timer_count % XR_DLRR_COUNT) == 0) {
        send_xr_dlrr(now_ms);//for subscriber
    }

    return;
}

void RtcSession::send_xr_dlrr(int64_t now_ms) {
    XrDlrr dlrr_obj;

    if (m_last_xr_ms <= 0) {
        return;
    }

    if ((now_ms - m_last_xr_ms) > 5000) {
        return;
    }

    dlrr_obj.set_ssrc(0x01);
    auto&  m_ssrc2subscribers = m_consumerMgr->get_ssrc2consumers();
    for (auto& item : m_ssrc2subscribers) {
        std::shared_ptr<RtcConsumer> subscriber_ptr = item.second;
        uint32_t rtp_ssrc = subscriber_ptr->get_rtp_ssrc();

        uint32_t lrr = (m_last_xr_ntp.ntp_sec & 0xffff) << 16;
        lrr |= (m_last_xr_ntp.ntp_frac & 0xffff0000) >> 16;

        int64_t diff_ms = now_ms - m_last_xr_ms;
        uint32_t dlrr = (uint32_t)(diff_ms / 1000) << 16;
        dlrr |= (uint32_t)((diff_ms % 1000) * 65536 / 1000);
        dlrr_obj.addr_dlrr_block(rtp_ssrc, lrr, dlrr);
    }

    send_rtcp_data_in_dtls(dlrr_obj.get_data(), dlrr_obj.get_data_len());
}

void RtcSession::send_xr_rrt(int64_t now_ms) {
    for (auto& item : m_producerMgr->get_ssrc2producers()) {
        std::shared_ptr<RtcProducer> publisher_ptr = item.second;
        XrRrt rrt;

        publisher_ptr->get_xr_rrt(rrt, now_ms);
        send_rtcp_data_in_dtls(rrt.get_data(), rrt.get_data_len());
    }
}

void RtcSession::send_rtp_data_in_dtls(uint8_t* data, size_t data_len) {
    if(!m_write_srtp) {
        return;
    }
    bool ret = m_write_srtp->encrypt_rtp(const_cast<uint8_t**>(&data), &data_len);
    if (!ret) {
        return;
    }
    //LOG_I("sent srtp data len:%u, remote:%s", data_len, m_remoteAddr->to_string().c_str());
    write_udp_data(data, data_len, *m_remoteAddr);
}

void RtcSession::send_rtcp_data_in_dtls(uint8_t* data, size_t data_len) {
    if(!m_write_srtp) {
        return;
    }
    bool ret = m_write_srtp->encrypt_rtcp(const_cast<uint8_t**>(&data), &data_len);
    if (!ret) {
        LOG_E("encrypt rtcp error");
        return;
    }
    write_udp_data(data, data_len, *m_remoteAddr);
}

void RtcSession::write_udp_data(uint8_t* data, size_t data_size, const uv::SocketAddr& address) {
    if(!m_send_udp_cbk){
        LOG_W("single udp server is not inited");
        return;
    }
    m_send_udp_cbk((uv::SocketAddr&)address, (char*)data, data_size);
}

void RtcSession::on_recv_packet(const uint8_t* udp_data, size_t udp_data_len,
                            const uv::SocketAddr& _address) {
    auto address = _address;
    memcpy(m_pkt_data, udp_data, udp_data_len);

    if (StunPkt::is_stun(m_pkt_data, udp_data_len)) {
        try {
            StunPkt* packet = StunPkt::parse((uint8_t*)m_pkt_data, udp_data_len);
            on_handle_stun_packet(packet, address);
            delete packet;
        }
        catch(const std::exception& e) {
            LOG_E("handle stun packet exception:%s", e.what());
        }
    } else if (is_rtcp(m_pkt_data, udp_data_len)) {
        on_handle_rtcp_data(m_pkt_data, udp_data_len, address);
    } else if (is_rtp(m_pkt_data, udp_data_len)) {
        on_handle_rtp_data(m_pkt_data, udp_data_len, address);
    } else if (RtcDtls::is_dtls(m_pkt_data, udp_data_len)) {
        LOG_I("receive dtls packet len:%lu, remote:%s",
                udp_data_len, address.toStr().c_str());
        on_handle_dtls_data(m_pkt_data, udp_data_len, address);
    } else {
        LOG_E("receive unkown packet len:%lu, remote:%s",
                udp_data_len, address.toStr().c_str());
    }
    return;
}

void RtcSession::write_error_stun_packet(StunPkt* pkt, int err, const uv::SocketAddr& _address) {
   StunPkt* resp_pkt = pkt->create_error_response(err);
    auto address = _address;
   resp_pkt->serialize();

   LOG_I("write error stun, data len:%lu, error:%d, remote address:%s",
       resp_pkt->data_len, err, address.toStr().c_str());
   write_udp_data(resp_pkt->data, resp_pkt->data_len, address);
   delete resp_pkt;
   return;
}

void RtcSession::on_dtls_connected(CRYPTO_SUITE_ENUM suite,
                uint8_t* local_key, size_t local_key_len,
                uint8_t* remote_key, size_t remote_key_len,
                std::string& remote_cert) {
    LOG_HEX_D(local_key, local_key_len, "on dtls connected srtp local key");
    LOG_HEX_D(remote_key, remote_key_len, "on dtls connected srtp remote key");
    LOG_D("on dtls connected remote cert:\r\n%s", remote_cert.c_str());

    try {
        SAFE_DELETE(m_write_srtp);
        SAFE_DELETE(m_read_srtp);
        m_write_srtp = new SrtpSession(SRTP_SESSION_OUT_TYPE, suite, local_key, local_key_len);
        m_read_srtp  = new SrtpSession(SRTP_SESSION_IN_TYPE, suite, remote_key, remote_key_len);
    }
    catch(const std::exception& e) {
        LOG_E("create srtp session error:%s", e.what());
    }
}

void RtcSession::on_handle_rtp_data(const uint8_t* data, size_t data_len, const uv::SocketAddr&  address) {
    if (m_dtls_trans->state != DTLS_CONNECTED) {
        LOG_E("dtls is not connected and discard rtp packet, stat:%d", (int)m_dtls_trans->state);
        return;
    }

    if (!m_read_srtp) {
        LOG_E("read srtp session is not ready and discard rtp packet");
        return;
    }

    bool ret = m_read_srtp->decrypt_srtp(const_cast<uint8_t*>(data), &data_len);
    if (!ret) {
        //RtpCommonHeader* header = (RtpCommonHeader*)data;
        //LOG_E("rtp decrypt error, data len:%lu, version:%d, padding:%d, ext:%d, csrc count:%d, marker:%d, payload type:%d, seq:%d, timestamp:%u, ssrc:%u",
        //    data_len, header->version, header->padding, header->extension, header->csrc_count, header->marker, header->payload_type,
        //    _x_ntohs(header->sequence), _x_ntohl(header->timestamp), _x_ntohl(header->ssrc));
        return;
    }

    // 1，解析rtp包
    //handle rtp packet
    RtpPkt* pkt = nullptr;
    try {
        pkt = RtpPkt::parse(const_cast<uint8_t*>(data), data_len);
    }
    catch(const std::exception& e) {
        LOG_E("rtp packet parse error:%s", e.what());
        return;
    }

    // LOG_I("recv rtp:%s", pkt->dumpLine().c_str());

    std::string filename = "rtp_ssrc/rtc.recv_ssrc_" + std::to_string(pkt->get_ssrc()) + ".rtp";
    Dvr::wr_block_by_rm_first(DVR_MAKE_FILE_NAME(filename), pkt->get_data(), pkt->get_data_length() );

    // 2，找到publi，在下发publish命令的时候就已经添加进来了
    uint32_t ssrc = pkt->get_ssrc();
    auto publisher_ptr = RtcBaseSession::get_producer(ssrc);
    if (!publisher_ptr) {
        LOG_E("fail to get publisher object by ssrc:%u", pkt->get_ssrc());
        return;
    }

    uint32_t abs_time = 0;
    bool ret_abs_time = false;
    int abstime_id = publisher_ptr->get_abstime_id();
    pkt->set_abs_time_extension_id((uint8_t)abstime_id);
    ret_abs_time = pkt->read_abs_time(abs_time);
    // 3，publish处理rtp包
    publisher_ptr->on_handle_rtppacket(pkt);
    
    if (ret_abs_time) {
        int64_t arrivalTimeMs = now_millisec();
        m_bitrate_estimate.IncomingPacket(arrivalTimeMs, pkt->get_payload_length(), ssrc, abs_time);
        LOG_T("rtp media:%s abs_time:%u, ssrc:%u\n",
            publisher_ptr->get_media_type().c_str(), abs_time, ssrc);
    }
}

void RtcSession::OnRembServerAvailableBitrate(
       const webrtc::RemoteBitrateEstimator* remoteBitrateEstimator,
       const std::vector<uint32_t>& ssrcs,
       uint32_t availableBitrate) {
    RtcpFbRemb remb_pkt(0, 0);
    remb_pkt.set_ssrcs(ssrcs);
    remb_pkt.set_bitrate((int64_t)availableBitrate);

    size_t data_len = 0;
    uint8_t* remb_data = remb_pkt.serial(data_len);

    if (remb_data && (data_len > 0)) {
        //std::stringstream ss;

        //ss << "ssrcs:[";
        //for (auto& ssrc : ssrcs) {
        //    ss << " " << ssrc;
        //}
        //ss << " ]";
        //ss << ", bitrate:" << availableBitrate;
        //ss << ", datalen:" << data_len;
        //LOG_I("send remb %s", ss.str().c_str());
        //log_info_data(remb_data, data_len, "remb data");
        send_rtcp_data_in_dtls(remb_data, data_len);
    }
}

void RtcSession::on_handle_rtcp_data(const uint8_t* data, size_t data_len, const uv::SocketAddr&  address) {
    if (m_dtls_trans->state != DTLS_CONNECTED) {
        LOG_E("dtls is not connected and discard rtcp packet");
        return;
    }

    if (!m_read_srtp) {
        LOG_E("read srtp session is not ready and discard rtcp packet");
        return;
    }

    bool ret = m_read_srtp->decrypt_srtcp(const_cast<uint8_t*>(data), &data_len);
    if (!ret) {
        return;
    }

    //handle rtcp packet
    int left_len = (int)data_len;
    uint8_t* p = const_cast<uint8_t*>(data);

    LOG_D("handle rtcp direction:%s, total len:%lu",
        (m_direction == RTC_DIRECTION_SEND) ? "send" : "recv", data_len);
    //log_info_data(data, data_len, "rtcp packet");
    while (left_len > 0) {
        RtcpCommonHeader* header = (RtcpCommonHeader*)p;
        uint16_t payload_length = get_rtcp_length(header);
        size_t item_total = sizeof(RtcpCommonHeader) + payload_length;

        switch (header->packet_type)
        {
            case RTCP_SR:
            {
                handle_rtcp_sr(p, item_total);
                break;
            }
            case RTCP_RR:
            {
                handle_rtcp_rr(p, item_total);
                break;
            }
            case RTCP_SDES:
            {
                //rtcp sdes packet needn't to be handled.
                break;
            }
            case RTCP_BYE:
            {
                break;
            }
            case RTCP_APP:
            {
                break;
            }
            case RTCP_RTPFB:
            {
                handle_rtcp_rtpfb(p, item_total);
                break;
            }
            case RTCP_PSFB:
            {
                handle_rtcp_psfb(p, item_total);
                break;
            }
            case RTCP_XR:
            {
                handle_rtcp_xr(p, item_total);
                break;
            }
            default:
            {
                LOG_E("unkown rtcp type:%d", header->packet_type);
            }
        }
        p        += item_total;
        left_len -= item_total;
    }
}

void RtcSession::handle_rtcp_xr(uint8_t* data, size_t data_len) {
    RtcpCommonHeader* header = (RtcpCommonHeader*)data;
    uint32_t* ssrc_p          = (uint32_t*)(header + 1);
    RtcpXrHeader* xr_hdr    = (RtcpXrHeader*)(ssrc_p + 1);
    int64_t xr_len            = data_len - sizeof(RtcpCommonHeader) - 4;

    while(xr_len > 0) {
        switch(xr_hdr->bt)
        {
            case XR_DLRR:
            {
                XrDlrrData* dlrr_block = (XrDlrrData*)xr_hdr;
                handle_xr_dlrr(dlrr_block);
                break;
            }
            case XR_RRT:
            {
                XrRrtData* rrt_block = (XrRrtData*)xr_hdr;
                m_last_xr_ntp.ntp_sec  = _x_ntohl(rrt_block->ntp_sec);
                m_last_xr_ntp.ntp_frac = _x_ntohl(rrt_block->ntp_frac);
                m_last_xr_ms = now_millisec();
                break;
            }
            default:
            {
                LOG_E("handle unkown xr type:%d", xr_hdr->bt);
            }
        }
        int64_t offset = 4 + _x_ntohs(xr_hdr->block_length)*4;
        xr_len -= offset;
        data   += offset;
        xr_hdr = (RtcpXrHeader*)data;
    }
}

void RtcSession::handle_xr_dlrr(XrDlrrData* dlrr_block) {
    uint32_t media_ssrc = _x_ntohl(dlrr_block->ssrc);
    std::shared_ptr<RtcProducer> publisher_ptr = get_producer(media_ssrc);
    
    if (!publisher_ptr) {
        LOG_E("fail to get publisher by ssrc:%u", media_ssrc);
        return;
    }
    publisher_ptr->handle_xr_dlrr(dlrr_block);
}

void RtcSession::handle_rtcp_psfb(uint8_t* data, size_t data_len) {
    if (data_len <=sizeof(RtcpFbCommonHeader)) {
        return;
    }

    int64_t now_ms = now_millisec();
    try {
        RtcpFbCommonHeader* header = (RtcpFbCommonHeader*)data;
        switch (header->fmt)
        {
            case FB_PS_PLI:
            {
                RtcpPspli* pspli_pkt = RtcpPspli::parse(data, data_len);
                if (!pspli_pkt) {
                    LOG_E("parse rtcp ps pli error");
                    return;
                }
                LOG_I("receive keyframe request: %s", pspli_pkt->dump().c_str());
                if (m_direction != RTC_DIRECTION_SEND) {
                    LOG_E("webrtc session recv direction get rtcp ps pli....");
                    return;
                }
                std::shared_ptr<RtcConsumer> subscriber_ptr = get_consumer(pspli_pkt->get_media_ssrc());
                if (!subscriber_ptr) {
                    LOG_E("get subscriber error, media ssrc:%u, sender ssrc:%u",
                            pspli_pkt->get_media_ssrc(), pspli_pkt->get_sender_ssrc());
                    return;
                }
                subscriber_ptr->update_alive(now_ms);
                subscriber_ptr->request_keyframe();
                
                break;
            }
            case FB_PS_AFB:
            {
                RtcpFbRemb* remb_pkt = RtcpFbRemb::parse(data, data_len);
                if (!remb_pkt) {
                    break;
                }
                //LOG_I("subscriber bitrate:%ld", remb_pkt->get_bitrate());
                m_remb_bitrate = remb_pkt->get_bitrate();
                std::vector<uint32_t> ssrcs = remb_pkt->get_ssrcs();
                auto& m_ssrc2subscribers = m_consumerMgr->get_ssrc2consumers();
                for (auto ssrc : ssrcs) {
                    auto iter = m_ssrc2subscribers.find(ssrc);
                    if (iter != m_ssrc2subscribers.end()) {
                        iter->second->set_remb_bitrate(m_remb_bitrate);
                    }
                }
                delete remb_pkt;
                break;
            }
            default:
            {
                LOG_D("rtcp psfb doesn't handle fmt:%d", header->fmt);
                break;
            }
        }
    }
    catch(const std::exception& e) {
        LOG_E("handle rtcp ps feedback error:%s", e.what());
    }
}

void RtcSession::handle_rtcp_rtpfb(uint8_t* data, size_t data_len) {
    if (data_len <=sizeof(RtcpFbCommonHeader)) {
        return;
    }
    int64_t now_ms = now_millisec();
    try {
        RtcpFbCommonHeader* header = (RtcpFbCommonHeader*)data;
        switch (header->fmt)
        {
            case FB_RTP_NACK:
            {
                RtcpFbNack* nack_pkt = RtcpFbNack::parse(data, data_len);
                uint32_t media_ssrc = nack_pkt->get_media_ssrc();
                std::shared_ptr<RtcConsumer> subscriber_ptr = get_consumer(media_ssrc);
                if (!subscriber_ptr) {
                    return;
                }
                subscriber_ptr->update_alive(now_ms);
                subscriber_ptr->handle_fb_rtp_nack(nack_pkt);
                break;
            }
            default:
            {
                LOG_W("receive rtcp psfb format(%d) is not handled.", header->fmt);
                break;
            }
        }
    }
    catch(const std::exception& e) {
        LOG_E("rtcp feedback parse error:%s", e.what());
    }
}

void RtcSession::handle_rtcp_sr(uint8_t* data, size_t data_len) {
    if (data_len <=sizeof(RtcpCommonHeader)) {
        return;
    }
    try {
        RtcpSrPacket* sr_pkt = RtcpSrPacket::parse(data, data_len);
        if (sr_pkt) {
            std::shared_ptr<RtcProducer> publisher_ptr = get_producer(sr_pkt->get_ssrc());
            if (!publisher_ptr) {
                LOG_E("fail to get publisher by ssrc:%u for rtcp sr", sr_pkt->get_ssrc());
            } else {
                publisher_ptr->on_handle_rtcp_sr(sr_pkt);
            }
            delete sr_pkt;
        }
    }
    catch(const std::exception& e) {
        LOG_E("rtcp sr parse error:%s", e.what());
    }
}

void RtcSession::handle_rtcp_rr(uint8_t* data, size_t data_len) {
    if (data_len <=sizeof(RtcpCommonHeader)) {
        return;
    }
    
    int64_t now_ms = now_millisec();
    try {
        RtcpRrPacket* rr_pkt = RtcpRrPacket::parse(data, data_len);
        std::shared_ptr<RtcConsumer> subscriber_ptr = get_consumer(rr_pkt->get_reportee_ssrc());
        if (!subscriber_ptr) {
            LOG_E("fail to get subscribe by ssrc:%u for rtcp rr", rr_pkt->get_reportee_ssrc());
        } else {
            subscriber_ptr->update_alive(now_ms);
            subscriber_ptr->handle_rtcp_rr(rr_pkt);
            //handl rtcp rr;
        }
        delete rr_pkt;
    }
    catch(const std::exception& e) {
        //LOG_E("rtcp rr parse error:%s", e.what());
    }
}

void RtcSession::on_handle_dtls_data(const uint8_t* data, size_t data_len, const uv::SocketAddr&  _address) {
    auto address = _address;
    if ((m_remoteAddr->getIp() != address.getIp()) && (m_remoteAddr->getPort() != address.getPort())) {
        LOG_W("remote address(%s) is not equal to the address(%s)",
            m_remoteAddr->toStr().c_str(), address.toStr().c_str());
    }

    //update remote address
    m_remoteAddr = std::make_shared<uv::SocketAddr>(address.getIp(), address.getPort());

    if ((m_dtls_trans->state != DTLS_CONNECTING) && (m_dtls_trans->state != DTLS_CONNECTED)) {
        LOG_E("dtls state(%d) is not ready.", m_dtls_trans->state);
        return;
    }
    m_dtls_trans->handle_dtls_data(data, data_len);
}

void RtcSession::on_handle_stun_packet(StunPkt* pkt, const uv::SocketAddr&  _address) {
    uv::SocketAddr address = _address;
    if (pkt->stun_method != STUN_METHOD_ENUM::BINDING) {
        LOG_E("stun packet method is not binding");
        write_error_stun_packet(pkt, 400, address);
        return;
    }

    if (!pkt->has_fingerprint && pkt->stun_class != STUN_CLASS_ENUM::STUN_INDICATION) {
        LOG_E("stun packet class(%d) has no fingerprint.", (int)pkt->stun_class);
        write_error_stun_packet(pkt, 400, address);
        return;
    }

    if (pkt->stun_class == STUN_CLASS_ENUM::STUN_REQUEST) {
        if (!pkt->message_integrity || !pkt->priority || pkt->user_name.empty()) {
            LOG_E("receive stun packet missing attribute, message_integrity:%d, priority:%d, username:%s",
                    pkt->message_integrity, pkt->priority, pkt->user_name.c_str());
            write_error_stun_packet(pkt, 400, address);
        }

        STUN_AUTHENTICATION ret_auth = pkt->check_auth(this->m_username_fragment, this->m_user_pwd);
        if (ret_auth == STUN_AUTHENTICATION::OK) {
            //LOG_I("stun packet is authentication ok, remote:%s", address.to_string().c_str());
        } else if (ret_auth == STUN_AUTHENTICATION::UNAUTHORIZED) {
            LOG_E("stun packet is unauthorized, remote:%s", address.toStr().c_str());
            write_error_stun_packet(pkt, 401, address);
            return;
        } else if (ret_auth == STUN_AUTHENTICATION::BAD_REQUEST) {
            LOG_E("stun packet authoriz return bad request, remote:%s", address.toStr().c_str());
            write_error_stun_packet(pkt, 400, address);
            return;
        } else {
            assert(0);
        }

        if (pkt->ice_controlled) {
            LOG_E("peer ice controlled...");
            write_error_stun_packet(pkt, 487, address);
            return;
        }

        struct sockaddr src_address;
        uint16_t tmp_u16 = address.getPort();
        uint16_t src_port = tmp_u16>>8;
        src_port |= tmp_u16<<8;
        get_ipv4_sockaddr(address.getIp(), src_port, &src_address);

        StunPkt* resp_pkt = pkt->create_success_response();
        resp_pkt->xor_address = &src_address;
        resp_pkt->password    = this->m_user_pwd;
        resp_pkt->serialize();
        
        m_remoteAddr = std::make_shared<uv::SocketAddr>(address.getIp(), address.getPort());
        LOG_I("stun pkt ip=%s", m_remoteAddr->toStr().c_str() );
        write_udp_data(resp_pkt->data, resp_pkt->data_len, address);
        delete resp_pkt;

        m_dtls_trans->start(ROLE_SERVER);
    } else {
        LOG_W("the server doesn't handle stun class:%d", (int)pkt->stun_class);
    }
}

std::string RtcSession::get_candidates_ip() {
    return m_sessionMgr.get_candidate_ip();
}

uint16_t RtcSession::get_candidates_port() {
    return m_sessionMgr.get_candidate_port();
}

FingerPrintInfo RtcSession::get_local_finger_print(const std::string& algorithm_str) {
    FingerPrintInfo info;

    finger_print_algorithm_enum algorithm = string2finger_print_algorithm[algorithm_str];
    
    std::string value;
    for (auto item : RtcDtls::s_local_fingerprint_vec) {
        if (item.algorithm == algorithm) {
            value = item.value;
            break;
        }
    }

    if (value.empty()) {
        MS_THROW_ERROR("fail to find algorithm:%s", algorithm_str.c_str());
    }
    info.algorithm = algorithm;
    info.value = value;
    
    return info;
}

void RtcSession::set_remote_finger_print(const FINGER_PRINT& fingerprint) {
    m_dtls_trans->remote_finger_print.value = fingerprint.hash;
    m_dtls_trans->remote_finger_print.algorithm = string2finger_print_algorithm[fingerprint.type];

    LOG_I("set remote fingerprint algorithm:%d, value:%s",
        (int)m_dtls_trans->remote_finger_print.algorithm,
        m_dtls_trans->remote_finger_print.value.c_str());
}
}