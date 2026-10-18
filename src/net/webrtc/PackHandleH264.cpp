#include "PackHandleH264.hpp"
#include "MediaPkt.hpp"
#include "logger.hpp"
#include "ByteStream.hpp"
#include "timeex.hpp"
namespace nsMedia {
static const uint8_t NAL_START_CODE[4] = {0, 0, 0, 1};
static const size_t H264_STAPA_FIELD_SIZE = 2;

PackHandleH264::PackHandleH264(RtpCbkI* cb,EnvironmentBase* _env):TimerInterface(_env, 100)
                                                    , m_cb(cb)
{
    start_timer();
}

PackHandleH264::~PackHandleH264() {
    stop_timer();
}

void PackHandleH264::get_startend_bit(RtpPkt* pkt, bool& start, bool& end) {
    uint8_t* payload_data = pkt->get_payload();
    uint8_t fu_header = payload_data[1];

    start = false;
    end   = false;

    if ((fu_header & 0x80) != 0) {
        start = true;
    }

    if ((fu_header & 0x40) != 0) {
        end = true;
    }

    return;
}

void PackHandleH264::on_timer() {
    check_fua_timeout();
}

void PackHandleH264::handle_rtp_pkt(std::shared_ptr<RtpPktInfo> pkt_ptr) {
    if (!m_initFlag) {
        m_initFlag = true;
        m_last_extend_seq = pkt_ptr->m_extend_seq;
    } else {
        if ((m_last_extend_seq + 1) != pkt_ptr->m_extend_seq) {
            m_packets_queue.clear();
            m_startFlag = false;
            m_end_flag   = false;

            report_lost(pkt_ptr);
            m_last_extend_seq = pkt_ptr->m_extend_seq;
            return;
        }
        m_last_extend_seq = pkt_ptr->m_extend_seq;
    }

    uint8_t* payload_data = pkt_ptr->pkt->get_payload();
    uint8_t nal_type = payload_data[0] & 0x1f;

    if ((nal_type >= 1) && (nal_type <= 23)) {//single nalu
        int64_t dts = pkt_ptr->pkt->get_timestamp();

        auto h264_pkt_ptr = std::make_shared<MediaPkt>();

        h264_pkt_ptr->buffer_ptr_->append_data((char*)NAL_START_CODE, sizeof(NAL_START_CODE));
        h264_pkt_ptr->buffer_ptr_->append_data((char*)payload_data, pkt_ptr->pkt->get_payload_length());

        h264_pkt_ptr->av_type_    = MEDIA_VIDEO_TYPE;
        h264_pkt_ptr->codec_type_ = MEDIA_CODEC_H264;
        h264_pkt_ptr->fmt_type_   = MEDIA_FORMAT_RAW;
        h264_pkt_ptr->dts_        = dts;
        h264_pkt_ptr->pts_        = dts;
        if ((nal_type == kAvcNaluTypeSPS) || (nal_type == kAvcNaluTypePPS)) {
            h264_pkt_ptr->is_seq_hdr_   = true;
            h264_pkt_ptr->is_key_frame_ = false;
        } else if (nal_type == kAvcNaluTypeIDR) {
            h264_pkt_ptr->is_seq_hdr_   = false;
            h264_pkt_ptr->is_key_frame_ = true;
        } else {
            h264_pkt_ptr->is_seq_hdr_   = false;
            h264_pkt_ptr->is_key_frame_ = false;
        }

        m_cb->handle_media_pkt(h264_pkt_ptr);
        return;
    } else if (nal_type == 28) {//rtp fua
        bool start = false;
        bool end   = false;

        get_startend_bit(pkt_ptr->pkt, start, end);

        if (start && !end) {
            m_packets_queue.clear();
            m_startFlag = start;
        } else if (start && end) {//exception happened
            LOG_E("rtp h264 pack error: both start and end flag are enable");
            reset_rtp_fua();
            report_lost(pkt_ptr);
            return;
        }

        if (end && !m_startFlag) {
            LOG_E("rtp h264 pack error: get end rtp packet but there is no start rtp packet");
            reset_rtp_fua();
            report_lost(pkt_ptr);
            return;
        }

        if (end) {
            m_end_flag = true;
        }

        m_packets_queue.push_back(pkt_ptr);

        if (m_startFlag && m_end_flag) {
            auto h264_pkt_ptr = std::make_shared<MediaPkt>();
            int64_t dts = 0;
            bool ok = demux_fua(h264_pkt_ptr, dts);
            if (ok) {
                h264_pkt_ptr->av_type_    = MEDIA_VIDEO_TYPE;
                h264_pkt_ptr->codec_type_ = MEDIA_CODEC_H264;
                h264_pkt_ptr->fmt_type_   = MEDIA_FORMAT_RAW;
                h264_pkt_ptr->dts_        = dts;
                h264_pkt_ptr->pts_        = dts;
                nal_type = ((uint8_t*)h264_pkt_ptr->buffer_ptr_->data())[4];
                nal_type = nal_type & 0x1f;
                if ((nal_type == kAvcNaluTypeSPS) || (nal_type == kAvcNaluTypePPS)) {
                    h264_pkt_ptr->is_seq_hdr_   = true;
                    h264_pkt_ptr->is_key_frame_ = false;
                } else if (nal_type == kAvcNaluTypeIDR) {
                    h264_pkt_ptr->is_seq_hdr_   = false;
                    h264_pkt_ptr->is_key_frame_ = true;
                } else {
                    h264_pkt_ptr->is_seq_hdr_   = false;
                    h264_pkt_ptr->is_key_frame_ = false;
                }
                m_cb->handle_media_pkt(h264_pkt_ptr);
            } else {
                report_lost(pkt_ptr);
            }
            m_startFlag = false;
            m_end_flag   = false;
            return;
        }

        check_fua_timeout();
        return;
    } else if (nal_type == 24) {//handle stapA
        bool ret = demux_stapA(pkt_ptr);
        if (!ret) {
            report_lost(pkt_ptr);
        }
    }

    return;
}

void PackHandleH264::report_lost(std::shared_ptr<RtpPktInfo> pkt_ptr) {
    int64_t now_ms = now_millisec();

    if ((now_ms - m_report_lost_ts) > 500) {
        m_report_lost_ts = now_ms;
        m_cb->handle_rtp_pkt_reset(pkt_ptr);
    }
}

void PackHandleH264::check_fua_timeout() {
    size_t queue_len = m_packets_queue.size();
    int64_t now_ms = now_millisec();
    for (size_t index = 0; index < queue_len; index++) {
        std::shared_ptr<RtpPktInfo> pkt_ptr = m_packets_queue.front();
        int64_t pkt_local_ms = pkt_ptr->pkt->get_local_ms();
        if ((now_ms - pkt_local_ms) < PACK_BUFFER_TIMEOUT) {
            break;
        }
        m_packets_queue.pop_front();
        LOG_W("h264 fua list is timeout, packet pop seq:%d", pkt_ptr->pkt->get_seq());
    }
    return;
}

bool PackHandleH264::demux_stapA(std::shared_ptr<RtpPktInfo> pkt_ptr) {
    uint8_t* payload_data = pkt_ptr->pkt->get_payload();
    size_t payload_length = pkt_ptr->pkt->get_payload_length();
    std::vector<size_t> offsets;

    if (payload_length <= (sizeof(uint8_t) + H264_STAPA_FIELD_SIZE)) {
        LOG_E("demux stapA error: payload length(%lu) is too short", payload_length);
        return false;
    }

    bool ret = parse_stapA_offsets(payload_data, payload_length, offsets);
    if (!ret) {
        return ret;
    }
    int64_t dts = (int64_t)pkt_ptr->pkt->get_timestamp();

    offsets.push_back(payload_length + H264_STAPA_FIELD_SIZE);//end offset.
    for (size_t index = 0; index < (offsets.size() - 1); index++) {
        size_t start_offset = offsets[index];
        size_t end_offset = offsets[index + 1] - H264_STAPA_FIELD_SIZE;
        if ((end_offset - start_offset) < sizeof(uint8_t)) {
            LOG_E("demux stapA error: start offset:%lu, end offset:%lu",
                start_offset,  end_offset);
            return false;
        }
        auto h264_pkt_ptr = std::make_shared<MediaPkt>();

        h264_pkt_ptr->buffer_ptr_->append_data((char*)NAL_START_CODE, sizeof(NAL_START_CODE));
        h264_pkt_ptr->buffer_ptr_->append_data((char*)payload_data + start_offset, end_offset - start_offset);
        h264_pkt_ptr->av_type_    = MEDIA_VIDEO_TYPE;
        h264_pkt_ptr->codec_type_ = MEDIA_CODEC_H264;
        h264_pkt_ptr->fmt_type_   = MEDIA_FORMAT_RAW;
        h264_pkt_ptr->dts_        = dts;
        h264_pkt_ptr->pts_        = dts;

        uint8_t nal_type = *(payload_data + start_offset) & 0x1f;

        if ((nal_type == kAvcNaluTypeSPS) || (nal_type == kAvcNaluTypePPS)) {
            h264_pkt_ptr->is_seq_hdr_   = true;
            h264_pkt_ptr->is_key_frame_ = false;
        } else if (nal_type == kAvcNaluTypeIDR) {
            h264_pkt_ptr->is_seq_hdr_   = false;
            h264_pkt_ptr->is_key_frame_ = true;
        } else {
            h264_pkt_ptr->is_seq_hdr_   = false;
            h264_pkt_ptr->is_key_frame_ = false;
        }
        m_cb->handle_media_pkt(h264_pkt_ptr);
    }
    return true;
}

bool PackHandleH264::parse_stapA_offsets(const uint8_t* data, size_t data_len, std::vector<size_t> &offsets) {
    
    size_t offset = 1;
    size_t left_len = data_len;
    const uint8_t* p = data + offset;
    left_len -= offset;

    while (left_len > 0) {
        if (left_len < sizeof(uint16_t)) {
            LOG_E("h264 stapA nalu len error: left length(%lu) is not enough.", left_len);
            return false;
        }
        uint16_t nalu_len = read_2bytes(p);
        p += sizeof(uint16_t);
        left_len -= sizeof(uint16_t);
        if (nalu_len > left_len) {
            LOG_E("h264 stapA nalu len error: left length(%lu) is smaller than nalu length(%d).",
                    left_len, nalu_len);
            return false;
        }
        p += nalu_len;
        left_len -= nalu_len;
        offsets.push_back(offset + H264_STAPA_FIELD_SIZE);
        offset += H264_STAPA_FIELD_SIZE + nalu_len;
    }
    
    return true;
}

bool PackHandleH264::demux_fua(MediaPkt::Ptr h264_pkt_ptr, int64_t& timestamp) {
    size_t queue_len = m_packets_queue.size();
    bool has_start = false;
    bool has_end   = false;

    std::shared_ptr<DataBuffer> buffer_ptr = h264_pkt_ptr->buffer_ptr_;
    for (size_t index = 0; index < queue_len; index++) {
        bool start = false;
        bool end   = false;

        std::shared_ptr<RtpPktInfo> pkt_ptr = m_packets_queue.front();
        m_packets_queue.pop_front();

        timestamp = (int64_t)pkt_ptr->pkt->get_timestamp();
        get_startend_bit(pkt_ptr->pkt, start, end);

        uint8_t* payload   = pkt_ptr->pkt->get_payload();
        size_t payload_len = pkt_ptr->pkt->get_payload_length();
        if (index == 0) {
            if (start) {
                has_start = true;
                uint8_t fu_indicator = payload[0];
                uint8_t fu_header    = payload[1];
                uint8_t nalu_header  = (fu_indicator & 0xe0) | (fu_header & 0x1f);
                buffer_ptr->append_data((char*)NAL_START_CODE, sizeof(NAL_START_CODE));
                buffer_ptr->append_data((char*)&nalu_header, sizeof(nalu_header));
                buffer_ptr->append_data((char*)payload + 2, payload_len - 2);
            }
        } else {
            if (has_start) {
                buffer_ptr->append_data((char*)payload + 2, payload_len - 2);
            }
        }
        if (end) {
            has_end = true;
            break;
        }
    }
    if (!has_start || !has_end) {
        LOG_E("rtp h264 demux fua error: has start:%d, has end:%d", has_start, has_end);
        return false;
    }
    return true;
}
void PackHandleH264::reset_rtp_fua() {
    m_startFlag = false;
    m_end_flag   = false;
    m_packets_queue.clear();
}


}    
