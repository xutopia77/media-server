#include "transcode.hpp"
#include "utils/logger.hpp"
#include <chrono>
#include <functional>
namespace nsMedia {
namespace nsTranscode {

Transcode::Transcode() {
    dec_ = new DecodeOper(this);
    output_audio_fmt_ = "libfdk_aac";
    LOG_I("transcode construct...");
}

Transcode::~Transcode() {
    stop();
    if (dec_) {
        delete dec_;
        dec_ = nullptr;
    }
    if (venc_) {
        delete venc_;
        venc_ = nullptr;
    }
    if (aenc_) {
        delete aenc_;
        aenc_ = nullptr;
    }
    clear();
    LOG_I("transcode destruct...");
}

void Transcode::start() {
    if (run_) {
        return;
    }
    run_ = true;
    thread_ptr_ = std::make_shared<std::thread>(std::bind(&Transcode::on_work, this));
}

void Transcode::stop() {
    if (!run_) {
        return;
    }
    run_ = false;
    thread_ptr_->join();
    clear();
    return;
}

void Transcode::clear() {
    do {
        std::unique_lock<std::mutex> locker(send_mutex_);
        while(!send_queue_.empty()) {
            RtpPacketInfo info = send_queue_.front();
            send_queue_.pop();
            delete info.pkt;
        }
    } while(0);
    
    do {
        std::unique_lock<std::mutex> locker(recv_mutex_);
        while(!recv_queue_.empty()) {
            recv_queue_.pop();
        }
    } while(0);
    return;
}

void Transcode::insert_send_queue(RtpPacketInfo info) {
    std::unique_lock<std::mutex> locker(send_mutex_);
    send_queue_.push(info);
}

AVPacket* Transcode::get_send_queue(MEDIA_CODEC_TYPE& codec_type) {
    std::unique_lock<std::mutex> locker(send_mutex_);
    if (send_queue_.empty()) {
        return nullptr;
    }
    RtpPacketInfo info = send_queue_.front();
    send_queue_.pop();
    codec_type = info.codec_type;
    return info.pkt;
}

void Transcode::insert_recv_queue(MediaPkt::Ptr pkt_ptr) {
    std::unique_lock<std::mutex> locker(recv_mutex_);
    recv_queue_.push(pkt_ptr);
}


MediaPkt::Ptr Transcode::get_recv_queue() {
    std::unique_lock<std::mutex> locker(recv_mutex_);
    MediaPkt::Ptr pkt_ptr;
    if (recv_queue_.empty()) {
        return pkt_ptr;
    }
    pkt_ptr = recv_queue_.front();
    recv_queue_.pop();
    return pkt_ptr;
}

void Transcode::on_work() {
    LOG_I("transcode work thread is running...");
    while(run_) {
        if (!dec_) {
            break;
        }
        MEDIA_CODEC_TYPE codec_type = MEDIA_CODEC_UNKOWN;
        AVPacket* pkt = get_send_queue(codec_type);
        if (!pkt) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            continue;
        }
        
        dec_->input_avpacket(pkt, codec_type);
        av_packet_free(&pkt);
    }
    LOG_I("transcode work thread is over...");
    return;
}

void Transcode::on_avpacket_callback(AVPacket* pkt, MEDIA_CODEC_TYPE codec_type,
                                     uint8_t* extra_data, size_t extra_data_size) {
    auto pkt_ptr = get_media_packet(pkt, codec_type);
    if (!pkt_ptr) {
        LOG_E("make media packet error");
        return;
    }

    pkt_ptr->fmt_type_ = MEDIA_FORMAT_FLV;
    if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        if (first_audio_ && extra_data && (extra_data_size > 0)) {
            uint8_t data[2] = {0xaf, 0x00};
            first_audio_ = false;

            auto first_pkt_ptr = std::make_shared<MediaPkt>();
            first_pkt_ptr->av_type_ = MEDIA_AUDIO_TYPE;
            first_pkt_ptr->codec_type_ = codec_type;
            first_pkt_ptr->dts_        = pkt_ptr->dts_;
            first_pkt_ptr->pts_        = pkt_ptr->pts_;
            first_pkt_ptr->fmt_type_   = MEDIA_FORMAT_FLV;
            first_pkt_ptr->is_seq_hdr_ = true;

            if (output_format_ == MEDIA_FORMAT_FLV) {
                first_pkt_ptr->buffer_ptr_->append_data((char*)data, sizeof(data));
            }
            first_pkt_ptr->buffer_ptr_->append_data((char*)extra_data, extra_data_size);
            insert_recv_queue(first_pkt_ptr);
        }
        pkt_ptr->is_seq_hdr_ = false;
        if (output_format_ == MEDIA_FORMAT_FLV) {
            pkt_ptr->buffer_ptr_->consume_data(-2);
            uint8_t* data = (uint8_t*)pkt_ptr->buffer_ptr_->data();
            data[0] = 0xaf;
            data[1] = 0x01;
        }
    } else if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        if (first_video_) {
            uint8_t data[5] = {0x17, 0, 0, 0, 0};
            first_video_ = false;
            
            auto first_pkt_ptr = std::make_shared<MediaPkt>();
            first_pkt_ptr->av_type_ = MEDIA_VIDEO_TYPE;
            first_pkt_ptr->codec_type_ = codec_type;
            first_pkt_ptr->dts_        = pkt_ptr->dts_;
            first_pkt_ptr->pts_        = pkt_ptr->pts_;
            first_pkt_ptr->fmt_type_   = MEDIA_FORMAT_FLV;
            first_pkt_ptr->buffer_ptr_->append_data((char*)data, sizeof(data));
            first_pkt_ptr->buffer_ptr_->append_data((char*)extra_data, extra_data_size);
            insert_recv_queue(first_pkt_ptr);
        }
        pkt_ptr->buffer_ptr_->consume_data(-5);
        uint8_t* data = (uint8_t*)pkt_ptr->buffer_ptr_->data();
        data[0] = 0x17;
        data[1] = 0x01;
        data[2] = data[3] = data[4] = 0;
    } else {
        LOG_E("unkown av type:%d", pkt_ptr->av_type_);
        return;
    }
 
    insert_recv_queue(pkt_ptr);
}

void Transcode::on_avframe_callback(int stream_index, AVFrame* frame) {
    if (stream_index == VIDEO_STREAM_ID) {
        if (venc_ == nullptr) {
            venc_ = new VideoEncode(this);
            int ret = ((VideoEncode*)venc_)->init_video("libx264", frame->width, frame->height,
                                                              "baseline", "veryfast", 1000, 15);
            if (ret < 0) {
                LOG_E("video encode init error");
                delete venc_;
                venc_ = nullptr;
                return;
            }
        }
        venc_->send_frame(frame);
    } else if (stream_index == AUDIO_STREAM_ID) {
        if (aenc_ == nullptr) {
            aenc_ = new AudioEncode(this);
            int ret =  ((AudioEncode*)aenc_)->init_audio(output_audio_fmt_, audio_samplerate_, 2, 64);
            if (ret < 0) {
                LOG_E("audio encode init error");
                delete aenc_;
                aenc_ = nullptr;
                return;
            }
        }
        aenc_->send_frame(frame);
    } else {
        LOG_E("unkown avtype index:%d", stream_index);
    }
}

AVPacket* Transcode::get_avpacket(MediaPkt::Ptr pkt_ptr, int pos) {
    uint8_t* data = (uint8_t*)pkt_ptr->buffer_ptr_->data() + pos;
    size_t data_size = pkt_ptr->buffer_ptr_->data_len() - pos;
    AVPacket* pkt = av_packet_alloc();
    av_init_packet(pkt);
    int ret = av_new_packet(pkt, data_size);
    if (ret < 0) {
        av_packet_free(&pkt);
        LOG_E("av_new_packet error");
        return nullptr;
    }
    memcpy(pkt->data, data, data_size);

    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        pkt->stream_index = VIDEO_STREAM_ID;
    } else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        pkt->stream_index = AUDIO_STREAM_ID;
    } else {
        av_packet_free(&pkt);
        LOG_E("unkown media type:%d", pkt_ptr->av_type_);
        return nullptr;
    }

    pkt->dts = pkt_ptr->dts_;
    pkt->pts = pkt_ptr->pts_;

    return pkt;
}

MediaPkt::Ptr Transcode::get_media_packet(AVPacket* pkt, MEDIA_CODEC_TYPE codec_type) {
    auto pkt_ptr = std::make_shared<MediaPkt>();
    if (pkt->stream_index == VIDEO_STREAM_ID) {
        pkt_ptr->av_type_ = MEDIA_VIDEO_TYPE;
    } else if (pkt->stream_index == AUDIO_STREAM_ID) {
        pkt_ptr->av_type_ = MEDIA_AUDIO_TYPE;
    } else {
        MediaPkt::Ptr null_pkt_ptr;
        return null_pkt_ptr;
    }

    pkt_ptr->codec_type_ = codec_type;
    pkt_ptr->dts_        = pkt->dts;
    pkt_ptr->pts_        = pkt->pts;
    pkt_ptr->fmt_type_   = MEDIA_FORMAT_RAW;

    pkt_ptr->buffer_ptr_->append_data((char*)pkt->data, pkt->size);
    return pkt_ptr;
}

int Transcode::send_transcode(MediaPkt::Ptr pkt_ptr, int pos) {
    AVPacket* pkt = nullptr;
    if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        pkt = get_avpacket(pkt_ptr, pos);
    } else if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        pkt = get_avpacket(pkt_ptr, pos);
    }
    if (pkt == nullptr) {
        return -1;
    }
    RtpPacketInfo info;
    info.pkt = pkt;
    info.codec_type = pkt_ptr->codec_type_;
    insert_send_queue(info);
    return 0;
}

MediaPkt::Ptr Transcode::recv_transcode() {
    return get_recv_queue();
}
}
}

