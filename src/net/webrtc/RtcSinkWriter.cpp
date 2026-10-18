
// RtcSinkWriter implementation. See the header for the design notes.

#include "RtcSinkWriter.hpp"
#include "StreamMgr.hpp"
#include "logger.hpp"
#include "utils/uuid.hpp"
#include "utils/timeex.hpp"

namespace nsMedia {

RtcSinkWriter::RtcSinkWriter(const std::string& stream_key)
    : m_stream_key(stream_key) {
    m_writer_id = make_uuid();
    size_t pos = m_stream_key.find('/');
    if (pos != std::string::npos) {
        m_room_id = m_stream_key.substr(0, pos);
    }
    LOG_I("RtcSinkWriter construct stream:%s, writer id:%s",
        m_stream_key.c_str(), m_writer_id.c_str());
}

RtcSinkWriter::~RtcSinkWriter() {
    // Safety net: detach from the stream registry if close_writer() was
    // never called (close_writer is idempotent).
    close_writer();
    LOG_I("RtcSinkWriter destruct stream:%s, writer id:%s",
        m_stream_key.c_str(), m_writer_id.c_str());
}

void RtcSinkWriter::attach_consumer(std::shared_ptr<RtcConsumer> consumer) {
    if (m_closed || !consumer) {
        return;
    }
    const bool is_video = (consumer->get_media_type() == "video");
    MEDIA_PKT_TYPE media_type = is_video ? MEDIA_VIDEO_TYPE : MEDIA_AUDIO_TYPE;
    auto packer = std::make_shared<RtpSender>(media_type);
    packer->m_id = consumer->get_uid();
    if (is_video) {
        packer->m_video_ssrc = consumer->get_rtp_ssrc();
        packer->m_video_payload_type = consumer->get_payload();
    } else {
        packer->m_audio_ssrc = consumer->get_rtp_ssrc();
        packer->m_audio_payload_type = consumer->get_payload();
    }
    // The packer hands over freshly allocated packets; the callback owns
    // them and must delete each one after the consumer sent it.
    std::string room_id = m_room_id;
    std::string pid = m_stream_key;
    packer->m_send_pkt_cbk = [consumer, room_id, pid](const std::string& /*publisher_id*/,
                                                      const RtpPkt* pkt) {
        consumer->send_rtp_packet(room_id, pid, (RtpPkt*)pkt);
        delete pkt;
    };

    if (is_video) {
        m_video_consumer = consumer;
        m_video_packer = packer;
    } else {
        m_audio_consumer = consumer;
        m_audio_packer = packer;
    }
    LOG_I("RtcSinkWriter attach %s consumer, ssrc:%u, payload:%d, stream:%s, writer id:%s",
        is_video ? "video" : "audio", consumer->get_rtp_ssrc(), consumer->get_payload(),
        m_stream_key.c_str(), m_writer_id.c_str());
}

int RtcSinkWriter::write_packet(MediaPkt::Ptr pkt_ptr) {
    if (m_closed || !pkt_ptr) {
        return 0;
    }
    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        if (!m_video_packer) {
            return 0;
        }
        if (!m_video_started) {
            // Feed seq headers so the packer captures sps/pps; hold data
            // frames until the first key frame.
            if (pkt_ptr->is_seq_hdr_) {
                m_video_packer->handle_media_pkt_flv(pkt_ptr);
                return 0;
            }
            if (!pkt_ptr->is_key_frame_) {
                return 0;
            }
            m_video_started = true;
        }
        if (pkt_ptr->fmt_type_ == MEDIA_FORMAT_FLV) {
            m_video_packer->handle_media_pkt_flv(pkt_ptr);
        } else {
            m_video_packer->handle_media_pkt(pkt_ptr);
        }
        return 0;
    }
    if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        if (!m_audio_packer) {
            return 0;
        }
        if (pkt_ptr->fmt_type_ == MEDIA_FORMAT_FLV) {
            m_audio_packer->handle_media_pkt_flv(pkt_ptr);
        } else {
            m_audio_packer->handle_media_pkt(pkt_ptr);
        }
    }
    // metadata / unknown types carry no rtc media: ignore them.
    return 0;
}

void RtcSinkWriter::close_writer() {
    if (m_closed) {
        return;
    }
    m_closed = true;
    // Drop the packers and consumers first so no further RTP is produced,
    // then detach from the MediaStream writer table.
    m_video_packer.reset();
    m_audio_packer.reset();
    m_video_consumer.reset();
    m_audio_consumer.reset();
    StreamMgr::remove_player(m_writer_id);
    LOG_I("RtcSinkWriter close stream:%s, writer id:%s",
        m_stream_key.c_str(), m_writer_id.c_str());
}

} // namespace nsMedia
