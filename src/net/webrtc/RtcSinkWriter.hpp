#ifndef RTC_SINK_WRITER_HPP
#define RTC_SINK_WRITER_HPP

#include "MediaPkt.hpp"
#include "net/rtprtcp/RtpSender.h"
#include "RtcConsumer.hpp"
#include <memory>
#include <string>

namespace nsMedia {

// Rich sink of one WHEP subscriber on a MediaStream (P2-B2 unified egress).
//
// One RtcSinkWriter is registered in the MediaStream writer table per WHEP
// subscribe session. It receives FLV frames through the AvWriterBase
// interface (write_packet), repacks them to RTP with the stock RtpSender
// (the same FLV->RTP packer the live path uses) and pushes each packet to
// the session's RtcConsumer, which rewrites ssrc/payload/mid and sends it
// over DTLS. ssrc/mid bookkeeping moves to attach_consumer time; the
// answer SDP is untouched.
//
// Video starts at the next key frame: before the first key frame only seq
// headers are fed (they carry the sps/pps the packer needs), other frames
// are dropped. On attach the MediaStream gop cache replays the seq headers
// plus the latest GOP to the sink (StreamMgr::writer_media_packet ->
// GopCache::writer_gop), so playback starts right at the cached key frame
// instead of waiting for the next one; the replayed GOP always begins with
// a key frame, which matches this gate.
class RtcSinkWriter : public AvWriterBase {
public:
    RtcSinkWriter(const std::string& stream_key);
    virtual ~RtcSinkWriter();

    // Bind one consumer track (video or audio) of the subscribe session to
    // this sink: creates the per-track RtpSender packer and seeds it with
    // the consumer's negotiated ssrc/payload.
    void attach_consumer(std::shared_ptr<RtcConsumer> consumer);

    // Consumer tracks bound to this sink (null when that track was not
    // negotiated). Reader: the subscriber stats assembly in RoomState.cpp.
    std::shared_ptr<RtcConsumer> video_consumer() { return m_video_consumer; }
    std::shared_ptr<RtcConsumer> audio_consumer() { return m_audio_consumer; }

public: // implement AvWriterBase
    virtual int write_packet(MediaPkt::Ptr pkt_ptr) override;
    virtual std::string get_key() override { return m_stream_key; }
    virtual std::string get_writerid() override { return m_writer_id; }
    virtual void close_writer() override;
    virtual bool is_inited() override { return m_inited; }
    virtual void set_init_flag(bool flag) override { m_inited = flag; }
    virtual bool is_rtc_sink() override { return true; }

private:
    std::string m_stream_key;
    std::string m_writer_id;
    std::string m_room_id;
    bool m_inited = false;
    bool m_closed = false;
    bool m_video_started = false;

    std::shared_ptr<RtcConsumer> m_video_consumer;
    std::shared_ptr<RtpSender>   m_video_packer;
    std::shared_ptr<RtcConsumer> m_audio_consumer;
    std::shared_ptr<RtpSender>   m_audio_packer;
};

}
#endif
