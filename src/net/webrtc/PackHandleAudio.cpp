
#include "PackHandleAudio.hpp"
#include "AudioPub.hpp"
#include "MediaPkt.hpp"
namespace nsMedia {
void PackHandleAac::handle_rtp_pkt(std::shared_ptr<RtpPktInfo> pkt) {
    auto pkt_buf = pkt->pkt->get_payload();
    auto pkt_len = pkt->pkt->get_payload_length();

    auto aac_buf = pkt_buf + 4;
    auto aac_len = pkt_len - 4;

    auto audio_pkt = std::make_shared<MediaPkt>();
    int64_t dts = (int64_t)pkt->pkt->get_timestamp();

    audio_pkt->av_type_ = MEDIA_AUDIO_TYPE;
    audio_pkt->codec_type_ = MEDIA_CODEC_AAC;
    audio_pkt->fmt_type_ = MEDIA_FORMAT_RAW;
    audio_pkt->dts_ = dts;
    audio_pkt->pts_ = dts;

    uint8_t adts_data[32];
    int adts_len = make_adts(adts_data, m_aac_type, m_sample_rate, 
    m_channel, (int)aac_len);
    assert(adts_len == 7);

    audio_pkt->append_data((char *)adts_data, adts_len);
    audio_pkt->append_data((char *)aac_buf, aac_len);
    m_cbk->handle_media_pkt(audio_pkt);
}
}