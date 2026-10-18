#ifndef WEBRTC_SESSION_HPP
#define WEBRTC_SESSION_HPP
#include "EnvironmentBase.h"
#include "RtpReceiver.h"
#include "RtcBaseSession.hpp"
#include "RtcSessionPub.hpp"
#include "RtcDtls.hpp"
#include "RtcMediaInfo.hpp"
#include "RtcProducer.hpp"
#include "utils/timeex.hpp"
#include "modules/remote_bitrate_estimator/remote_bitrate_estimator_abs_send_time.h"

#include <functional>
#include <memory>
#include <openssl/asn1.h>
#include <openssl/bn.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/rsa.h>
#include <openssl/ssl.h>
#include <openssl/bio.h>
#include <openssl/x509.h>
#include <map>
namespace nsMedia {
class RtcSession;
class RtcSessionMgr;
class RtcSinkWriter;
namespace nsMedia_stun {
class StunPkt;
}
class RtcDtls;
class SrtpSession;
class RoomCbkI;


class RtcSession : public RtcBaseSession,
                       public TimerInterface,
                       public webrtc::RemoteBitrateObserver,
                       public std::enable_shared_from_this<RtcSession>
{
public:
    // session_mgr is owned by RtcSrv and outlives every session (sessions are
    // dropped together with RoomSrv, which MediaSrv tears down before RtcSrv).
    RtcSession(EnvironmentBase* _env, const std::string& roomId, const std::string& uid,
        RoomCbkI* room, int session_direction, const RtcMediaInfo& media_info,
        RtcSessionMgr& session_mgr);
    virtual ~RtcSession();

    // Factory: builds the session and registers it in the session manager.
    // Registration inserts shared_from_this() into the registry, so it must
    // run after the session is owned by a shared_ptr; keeping it inside
    // create() guarantees no unregistered session can escape.
    static std::shared_ptr<RtcSession> create(EnvironmentBase* _env, const std::string& roomId,
        const std::string& uid, RoomCbkI* room, int session_direction,
        const RtcMediaInfo& media_info, RtcSessionMgr& session_mgr);

    // Peer address key ("ip:port") assigned by RtcSrv when the first packet
    // binds this session; used by close_session()/dtor to drop the routing
    // entry. Empty until then.
    void bind_peer_address(const std::string& peer_id);

    std::string get_username_fragment() {return m_username_fragment;}
    std::string get_user_pwd() {return m_user_pwd;}
    std::string get_candidates_ip();
    uint16_t get_candidates_port();
    FingerPrintInfo get_local_finger_print(const std::string& algorithm_str);
    void set_remote_finger_print(const FINGER_PRINT& fingerprint);

    void close_session();

    // Subscribe sessions hold the sink writer attached to the MediaStream
    // writer table. close_sink_writer() detaches and destroys it; it is
    // idempotent and safe to call on publish sessions (no sink, no-op).
    void set_sink_writer(std::shared_ptr<RtcSinkWriter> sink) { m_sink_writer = std::move(sink); }
    void close_sink_writer();

    void on_recv_packet(const uint8_t* data, size_t data_size, const uv::SocketAddr&  address);
    void on_handle_stun_packet(nsMedia_stun::StunPkt* pkt, const uv::SocketAddr& address);
    void on_handle_dtls_data(const uint8_t* data, size_t data_len, const uv::SocketAddr&  address);
    void on_handle_rtp_data(const uint8_t* data, size_t data_len, const uv::SocketAddr&  address);
    void on_handle_rtcp_data(const uint8_t* data, size_t data_len, const uv::SocketAddr&  address);

    void on_dtls_connected(CRYPTO_SUITE_ENUM srtpCryptoSuite,
                        uint8_t* srtpLocalKey, size_t srtpLocalKeyLen,
                        uint8_t* srtpRemoteKey, size_t srtpRemoteKeyLen,
                        std::string& remoteCert);

    //implement TimerInterface
    virtual void on_timer() override;

    //implement webrtc::RemoteBitrateObserver
   virtual void OnRembServerAvailableBitrate(
       const webrtc::RemoteBitrateEstimator* remoteBitrateEstimator,
       const std::vector<uint32_t>& ssrcs,
       uint32_t availableBitrate) override;

private:
    // Registry of live sessions (owned by RtcSrv).
    RtcSessionMgr& m_sessionMgr;

    // Insert this session into the session manager registry, keyed by the
    // ICE username fragment. Only reachable through create().
    void register_self();

    //for ice
    std::string m_username_fragment;
    std::string m_user_pwd;

    // Peer address key ("ip:port") assigned by RtcSrv on first packet bind;
    // empty until then. See set_peer_id().
    std::string m_peer_id;

    //for dtls
    RtcDtls* m_dtls_trans     = nullptr;
    SrtpSession* m_write_srtp = nullptr;
    SrtpSession* m_read_srtp  = nullptr;
    uint8_t m_pkt_data[2048];

    bool m_close_session = false;
    bool m_registered = false;

    // WHEP subscribe sink (null on publish sessions)
    std::shared_ptr<RtcSinkWriter> m_sink_writer;

    int64_t m_timer_count = 0;
    NTP_TIMESTAMP m_last_xr_ntp;
    int64_t m_last_xr_ms  = 0;

    webrtc::RemoteBitrateEstimatorAbsSendTime m_bitrate_estimate;

    virtual void send_rtp_data_in_dtls(uint8_t* data, size_t data_len) override;
    virtual void send_rtcp_data_in_dtls(uint8_t* data, size_t data_len) override;

    void write_udp_data(uint8_t* data, size_t data_size, const uv::SocketAddr& address);
    void write_error_stun_packet(nsMedia_stun::StunPkt* pkt, int err, const uv::SocketAddr& address);

    void handle_rtcp_sr(uint8_t* data, size_t data_len);
    void handle_rtcp_rr(uint8_t* data, size_t data_len);
    void handle_rtcp_rtpfb(uint8_t* data, size_t data_len);
    void handle_rtcp_psfb(uint8_t* data, size_t data_len);
    void handle_rtcp_xr(uint8_t* data, size_t data_len);
    void handle_xr_dlrr(XrDlrrData* dlrr_block);
    
    void send_xr_rrt(int64_t now_ms);
    void send_xr_dlrr(int64_t now_ms);
};
}
#endif
