#ifndef PACK_HANDLE_AUDIO_HPP
#define PACK_HANDLE_AUDIO_HPP
#include "av.hpp"
#include "PackHandlePub.hpp"
#include "MediaPkt.hpp"
#include <cstdint>
#include <memory>
#include <stdint.h>
#include <stddef.h>
#include <string>
namespace nsMedia {
class PackHandleAudio : public RtpHandlerI {
public:
    PackHandleAudio(RtpCbkI *cb) : m_cbk(cb) {}
    virtual ~PackHandleAudio() {}

public:
    virtual void handle_rtp_pkt(std::shared_ptr<RtpPktInfo> pkt) override {
        auto audio_pkt = std::make_shared<MediaPkt>();
        int64_t dts = (int64_t)pkt->pkt->get_timestamp();

        audio_pkt->av_type_ = MEDIA_AUDIO_TYPE;
        audio_pkt->codec_type_ = MEDIA_CODEC_OPUS;
        audio_pkt->fmt_type_ = MEDIA_FORMAT_RAW;
        audio_pkt->dts_ = dts;
        audio_pkt->pts_ = dts;

        audio_pkt->append_data((char *)pkt->pkt->get_payload(), pkt->pkt->get_payload_length());
        m_cbk->handle_media_pkt(audio_pkt);
    }

private:
    RtpCbkI *m_cbk = nullptr;
};

class PackHandleAac : public RtpHandlerI {
public:
    PackHandleAac(RtpCbkI *cb) : m_cbk(cb) {}
    virtual ~PackHandleAac() {}

public:
    uint8_t m_aac_type = 0;
    int m_sample_rate = 0;
    uint8_t m_channel = 0;
    virtual void handle_rtp_pkt(std::shared_ptr<RtpPktInfo> pkt) override;

private:
    RtpCbkI *m_cbk = nullptr;
};
}
#endif