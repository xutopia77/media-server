#ifndef RTC_BASC_SESSION_HPP
#define RTC_BASC_SESSION_HPP
#include "RtcSessionPub.hpp"
#include "RtcMediaInfo.hpp"
#include "TimerInterf.hpp"
#include <memory>
#include <vector>

namespace nsMedia {

class RtcConsumerMgr;
class RtcProducerMgr;
class RtcProducer;
class RtcConsumer;
class RoomCbkI;

class RtcBaseSession
{
public:
    std::function<void(uv::SocketAddr& to, const char* buf, unsigned size)> m_send_udp_cbk;
    RtcBaseSession(const std::string& roomId, const std::string& uid, RoomCbkI* room,
            int session_direction, const RtcMediaInfo& media_info, EnvironmentBase* _env);
    virtual ~RtcBaseSession();
public:
    EnvironmentBase* get_env() { return m_env; }
    std::string get_id() { return m_uid; }
    void create_producer(const MEDIA_RTC_INFO& media_info);
    void remove_producer(const MEDIA_RTC_INFO& media_info);
    int remove_producer(int mid, const std::string& media_type);
    std::vector<PublisherInfo> get_publishs_information();
    
    std::shared_ptr<RtcProducer> get_producer(uint32_t ssrc);
    std::shared_ptr<RtcProducer> get_producer(int mid);
    size_t get_producer_count();//m_ssrc2publishers may have multple publish for rtx ssrc

public:
    std::shared_ptr<RtcConsumer> create_consumer(const std::string& remote_uid, const MEDIA_RTC_INFO& media_info,
                                                    const std::string& pid, RoomCbkI* room_cb);
    std::shared_ptr<RtcConsumer> get_consumer(uint32_t ssrc);
    // Live consumers of this session keyed by their send ssrc; used by the
    // subscriber statistics snapshot.
    std::map<uint32_t, std::shared_ptr<RtcConsumer>>& get_ssrc2consumers();

public:
    RtcMediaInfo get_media_info() {return m_mediaInfo;}
    std::shared_ptr<uv::SocketAddr> get_remote_info() {return m_remoteAddr;}

    void send_plaintext_data(uint8_t* data, size_t data_len);

public:
    virtual void send_rtp_data_in_dtls(uint8_t* data, size_t data_len) {};
    virtual void send_rtcp_data_in_dtls(uint8_t* data, size_t data_len) {};
    
public:
    std::string m_roomId;
    std::string m_uid;

protected:
    RoomCbkI* room_ = nullptr;
    int m_direction = 0;
    EnvironmentBase* m_env = nullptr;
    RtcMediaInfo m_mediaInfo;
    std::shared_ptr<RtcProducerMgr> m_producerMgr;
    std::shared_ptr<RtcConsumerMgr> m_consumerMgr;

protected:
    std::shared_ptr<uv::SocketAddr> m_remoteAddr;

protected:
    
    

public:
    std::map<uint32_t, std::shared_ptr<RtcProducer>>& get_ssrc2producers();
protected:
    
    
    

protected:
    int64_t m_remb_bitrate = 0;
};
}
#endif