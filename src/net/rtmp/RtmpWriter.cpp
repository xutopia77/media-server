#include "RtmpWriter.hpp"
#include "ChunkStream.hpp"
#include "RtmpServerSession.hpp"
#include "FlvPub.hpp"
#include "logger.hpp"
#include <stdio.h>
namespace nsMedia {
namespace nsRtmp {
RtmpWriter::RtmpWriter(RtmpServerSession* session):session_(session)
{

}

RtmpWriter::~RtmpWriter()
{

}
int RtmpWriter::write_packet(MediaPkt::Ptr pkt_ptr) {
    uint16_t csid;
    uint8_t  type_id;

    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        csid = 6;
        type_id = RTMP_MEDIA_PACKET_VIDEO;
    } else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        csid = 4;
        type_id = RTMP_MEDIA_PACKET_AUDIO;
    } else if (pkt_ptr->av_type_ == MEDIA_METADATA_TYPE) {
        csid = 6;
        type_id = pkt_ptr->typeid_;
    } else {
        LOG_E("doesn't support av type:%d", (int)pkt_ptr->av_type_);
        return -1;
    }
    write_data_by_chunk_stream(session_, csid,
                    pkt_ptr->dts_, type_id,
                    pkt_ptr->streamid_, session_->get_chunk_size(),
                    pkt_ptr->buffer_ptr_);
    return RTMP_OK;
}

std::string RtmpWriter::get_key() {
    return session_->req_.key_;
}

std::string RtmpWriter::get_writerid() {
    return session_->get_sesson_key();
}

void RtmpWriter::close_writer() {
    // The writer object is owned by the session (play_writer_ shared_ptr),
    // so never delete it here. Closing the session tears down the player
    // connection and routes cleanup through the normal close chain
    // (remove_player + session map erase). Guarded against reentry because
    // close_writer() may be invoked from a snapshot loop while the session
    // close chain is already running.
    if (closed_) {
        return;
    }
    closed_ = true;
    if (session_) {
        session_->close();
    }
}

bool RtmpWriter::is_inited() {
    return init_flag_;
}

void RtmpWriter::set_init_flag(bool flag) {
    init_flag_ = flag;
}
}}