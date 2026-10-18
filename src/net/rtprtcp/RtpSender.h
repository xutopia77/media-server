

#ifndef _RTP_SENDER_H
#define _RTP_SENDER_H

#include "av.hpp"
#include "MediaPkt.hpp"
#include "RtpPacket.hpp"
#include "transcode.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
namespace nsMedia {
class RtpSender {
private:
    std::vector<uint8_t> m_pps;
    std::vector<uint8_t> m_sps;
    uint16_t m_vseq = 0;
    uint16_t m_aseq = 0;
    nsTranscode::Transcode *m_trans = nullptr;

    void updata_sps(uint8_t *sps, size_t sps_len);
    void updata_pps(uint8_t *pps, size_t pps_len);
    bool handle_video_pkt(MediaPkt::Ptr _pkt);
    bool handle_video_pkt_flv(MediaPkt::Ptr _pkt);
    bool handle_audio_pkt(MediaPkt::Ptr _pkt);
    bool handle_audio_pkt_flv(MediaPkt::Ptr _pkt);

    uint8_t m_aac_type = 0; //不用外部设置，根据传入的包自动获取
    int m_sample_rate = 0;  //不用外部设置，根据传入的包自动获取
    uint8_t m_channel = 0;  //不用外部设置，根据传入的包自动获取

    bool send_pkt_h264(MediaPkt::Ptr _pkt);
    bool send_pkt_ps(MediaPkt::Ptr _pkt);
    void send_pkt(const std::string &publisher_id, MEDIA_PKT_TYPE _t, RtpPkt *_pk);

public:
    using Ptr = std::shared_ptr<RtpSender>;
    // publisher id
    std::string m_id = "";
    MEDIA_PKT_TYPE m_media_type = MEDIA_UNKOWN_TYPE;
    MEDIA_CODEC_TYPE m_codec_type = MEDIA_CODEC_UNKOWN;

public:
    // ------video
    uint32_t m_video_ssrc = 0;
    uint32_t m_video_rtx_ssrc = 0;
    // [todo] 如果rtp包中的payload type 已经有值了，此值不更新进入rtp包中
    uint32_t m_video_payload_type = 0;

public:
    // ------audio
    uint32_t m_audio_ssrc = 0;
    // [todo] 如果rtp包中的payload type 已经有值了，此值不更新进入rtp包中
    uint32_t m_audio_payload_type = 0;
    // 是否把音频转码成为opus
    bool m_b_trans = true;

public:
    // 发送rtp数据出口，publisher_id是在rtc分发到房间时有用到其他地方可以不用管，直接设置为""即可
    std::function<void(const std::string &publisher_id, const RtpPkt *_pkt)> m_send_pkt_cbk = nullptr;
    RtpSender(MEDIA_PKT_TYPE _t) { m_media_type = _t; }
    bool handle_media_pkt(MediaPkt::Ptr _pkt);
    bool handle_media_pkt_flv(MediaPkt::Ptr _pkt);
};
}
#endif
