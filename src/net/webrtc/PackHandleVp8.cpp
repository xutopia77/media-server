#include "PackHandleVp8.hpp"
namespace nsMedia {
PackHandleVp8::PackHandleVp8(RtpCbkI* cb, EnvironmentBase* _env):TimerInterface(_env, 100)
                                                    , m_cb(cb)
{
    start_timer();

    m_buffer_pkt_ptr = std::make_shared<MediaPkt>();
}

PackHandleVp8::~PackHandleVp8()
{
    stop_timer();
}


void PackHandleVp8::handle_rtp_pkt(std::shared_ptr<RtpPktInfo> pkt_ptr) {
    bool key_frame = false;

    if (!m_init) {
        m_init = true;
        m_last_seq = pkt_ptr->m_extend_seq;
    } else {
        if ((((m_last_seq + 1) != pkt_ptr->m_extend_seq) && (m_buffer_pkt_ptr->buffer_ptr_->data_len() > 0)) ||
            (m_buffer_pkt_ptr->dts_ != pkt_ptr->pkt->get_timestamp())) {
            m_last_seq = pkt_ptr->m_extend_seq;
            clear_packet_buffer();
            return;
        }
        m_last_seq = pkt_ptr->m_extend_seq;
    }

    uint8_t extended_control_bits;
    uint8_t start_of_vp8_partition;
    const uint8_t *ptr, *pend;

    ptr = (const uint8_t *)(pkt_ptr->pkt->get_payload());
    pend = ptr + pkt_ptr->pkt->get_payload_length();

    // VP8 payload descriptor
    extended_control_bits = ptr[0] & 0x80;  //X
    start_of_vp8_partition = ptr[0] & 0x10; //S
    ptr++;

    /*
         0 1 2 3 4 5 6 7
        +-+-+-+-+-+-+-+-+
        |X|R|N|S|R| PID | (REQUIRED)
        +-+-+-+-+-+-+-+-+
    X:  |I|L|T|K|   RSV | (OPTIONAL)
        +-+-+-+-+-+-+-+-+
    I:  |M|  PictureID  | (OPTIONAL)
        +-+-+-+-+-+-+-+-+
        |   PictureID   |
        +-+-+-+-+-+-+-+-+
    L:  |   TL0PICIDX   | (OPTIONAL)
        +-+-+-+-+-+-+-+-+
    T/K:|TID|Y|  KEYIDX | (OPTIONAL)
        +-+-+-+-+-+-+-+-+
    */
    if (extended_control_bits && ptr < pend) {
        uint8_t pictureid_present;
        uint8_t tl0picidx_present;
        uint8_t tid_present;
        uint8_t keyidx_present;

        pictureid_present = ptr[0] & 0x80;
        tl0picidx_present = ptr[0] & 0x40;
        tid_present = ptr[0] & 0x20;
        keyidx_present = ptr[0] & 0x10;
        ptr++;

        if (pictureid_present && ptr < pend) {
            uint16_t picture_id;
            picture_id = ptr[0] & 0x7F;
            if ((ptr[0] & 0x80) && ptr + 1 < pend) {
                picture_id = (picture_id << 8) | ptr[1];
                ptr++;
            }
            ptr++;
        }

        if (tl0picidx_present && ptr < pend) {
            // ignore temporal level zero index
            ptr++;
        }

        if ((tid_present || keyidx_present) && ptr < pend) {
            // ignore KEYIDX
            ptr++;
        }
    }

    if (ptr >= pend) {
        clear_packet_buffer();
        return;
    }

    // VP8 payload header (3 octets)
    if (start_of_vp8_partition) {
        /*
        0 1 2 3 4 5 6 7
        +-+-+-+-+-+-+-+-+
        |Size0|H| VER |P|
        +-+-+-+-+-+-+-+-+
        | Size1 |
        +-+-+-+-+-+-+-+-+
        | Size2 |
        +-+-+-+-+-+-+-+-+
        */
        // P: Inverse key frame flag. When set to 0, the current frame is a key
        //    frame. When set to 1, the current frame is an interframe. Defined in [RFC6386]
        if ((ptr[0] & 0x01) == 0) {// PID == 0 mean keyframe
            LOG_I("vp8 get keyframe");
            key_frame = true;
        }
        // new frame begin
        output_packet();
    }

    if (key_frame) {
        m_buffer_pkt_ptr->is_key_frame_ = true;
    }
    m_buffer_pkt_ptr->dts_ = pkt_ptr->pkt->get_timestamp();
    m_buffer_pkt_ptr->pts_ = pkt_ptr->pkt->get_timestamp();
    m_buffer_pkt_ptr->av_type_    = MEDIA_VIDEO_TYPE;
    m_buffer_pkt_ptr->codec_type_ = MEDIA_CODEC_VP8;
    m_buffer_pkt_ptr->fmt_type_   = MEDIA_FORMAT_RAW;

    m_buffer_pkt_ptr->buffer_ptr_->append_data((const char*)ptr, pend - ptr);

    if (pkt_ptr->pkt->get_marker()) {
        output_packet();
    }
    return;
}

void PackHandleVp8::output_packet() {
    if (m_buffer_pkt_ptr->buffer_ptr_->data_len() > 0) {
        m_cb->handle_media_pkt(m_buffer_pkt_ptr);
    }
    clear_packet_buffer();
}

void PackHandleVp8::on_timer() {

    return;
}

void PackHandleVp8::clear_packet_buffer() {
    m_buffer_pkt_ptr->buffer_ptr_->reset();
    m_buffer_pkt_ptr->dts_ = 0;
    m_buffer_pkt_ptr->pts_ = 0;
    m_buffer_pkt_ptr->is_key_frame_ = false;
    m_buffer_pkt_ptr->is_seq_hdr_   = false;
    return;
}
}