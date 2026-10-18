
#ifndef _RTPRECEIVER_H
#define _RTPRECEIVER_H

#include "EnvironmentBase.h"
#include "SocketAddr.hpp"
#include "av.hpp"
#include "MediaPkt.hpp"
#include "mpegts/PsDemux.h"
#include "PackHandlePub.hpp"
#include "RtpPacket.hpp"
#include "RtpRecvStream.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>

  namespace nsMedia {  
class RtpTcpPkt {
private:
    std::vector<uint8_t> m_buf;
    char* m_cur_rtp_buf = nullptr;
public:
    using Ptr = std::shared_ptr<RtpTcpPkt>;
    RtpTcpPkt() { m_cur_rtp_buf = new char[1024 * 1024](); }
    ~RtpTcpPkt() {
        if (m_cur_rtp_buf) {
            delete[] m_cur_rtp_buf;
            m_cur_rtp_buf = nullptr;
        }
    }
    void handle_data(const uint8_t *_buf, size_t _len);
    RtpPkt *get_pkt();
};

class RtpReceiver {
private:
    // 在 handle_xr_dlrr 中更新
    float m_rtt = 0;

public:
    using Ptr = std::shared_ptr<RtpReceiver>;
    ~RtpReceiver() {
        if (m_rtp_handler) {
            delete m_rtp_handler;
            m_rtp_handler = nullptr;
        }
    }
    RtpRecvStream *m_rtp_handler = nullptr;
    std::string m_id = "";
    float get_rtt() { return m_rtt; }
    void handle_data(const uint8_t *_buf, size_t _len, const uv::SocketAddr &_addr);
    void handle_xr_dlrr(uint32_t dlrr, uint32_t lrr);
};


class RtpHandlerPs : public RtpHandlerI {
    private:
        RtpCbkI* m_cbk = nullptr;
        PsDemux::Ptr m_ps_demux;
    public:
        using Ptr = std::shared_ptr<RtpHandlerPs>;
        RtpHandlerPs(RtpCbkI* cb){
            m_ps_demux = PsDemux::New();
            m_cbk = cb;
        }
        virtual void handle_rtp_pkt(RtpPktInfo::Ptr _pkt) override;
};

class GbRtpReceiver : public RtpCbkI {
private:
    EnvironmentBase* m_env = nullptr;
    RtpHandlerI *m_pack_handle = nullptr;
    RtpTcpPkt::Ptr m_rtptcp_pkt;
    virtual void handle_rtp_pkt_reset(std::shared_ptr<RtpPktInfo> pkt_ptr) override;
    virtual void handle_media_pkt(MediaPkt::Ptr _pkt) override;
    void process_rtp(RtpPkt* _pkt);
    std::unordered_map<uint32_t, MEDIA_CODEC_TYPE> m_type_code_map;
    std::unordered_map<MEDIA_CODEC_TYPE, std::shared_ptr<RtpHandlerI>> m_codec_handler_map;
    std::function<void(MediaPkt::Ptr _pkt) > m_media_out_cbk;
public:
    using Ptr = std::shared_ptr<GbRtpReceiver>;
    void set_media_out_cbk(std::function<void(MediaPkt::Ptr _pkt) > _cbk){
        m_media_out_cbk = _cbk;
    }
    bool set_codec(uint32_t payload_type, MEDIA_CODEC_TYPE _codec);
    GbRtpReceiver(EnvironmentBase* _env);
    void handle_data(const uint8_t *_buf, size_t _len, const uv::SocketAddr &_addr);
    void handle_tcp_data(const uint8_t *_buf, size_t _len, const uv::SocketAddr &_addr);
};
  }
#endif