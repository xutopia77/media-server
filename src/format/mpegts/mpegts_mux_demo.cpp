#include "MediaPkt.hpp"
#include "MpegtsMux.hpp"
#include "format/flv/FlvPub.hpp"
#include "format/flv/FlvDemux.hpp"
#include "format/H264Header.hpp"
#include "format/AudioPub.hpp"
#include "logger.hpp"
#include "timeex.hpp"
#include <string>
#include <memory>
#include <queue>
#include <assert.h>
namespace nsMedia {
class MuxerCallback;

std::string flv_filename;
std::string ts_filename;
MuxerCallback* muxer_cb_p = nullptr;


class MuxerCallback : public AvFormatCallback
{
public:
    MuxerCallback(const std::string& filename):filename_(filename)
            , muxer_(this) {
    }
    virtual ~MuxerCallback(){}

public:
    int insert_packet(MediaPkt::Ptr pkt_ptr) {
        if (!ready_ && (!video_ready_ || !audio_ready_) && (wait_queue_.size() < 30)) {
            if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
                video_ready_ = true;
                muxer_.set_video_codec(pkt_ptr->codec_type_);
                LOG_I("set video codec type:%s", codectype_tostring(pkt_ptr->codec_type_).c_str());
            } else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
                audio_ready_ = true;
                LOG_I("set opus codec type:%s", codectype_tostring(pkt_ptr->codec_type_).c_str());
                muxer_.set_audio_codec(pkt_ptr->codec_type_);
            }
            wait_queue_.push(pkt_ptr);
            return 0;
        }

        ready_ = true;
        
        if ((last_patpmt_ts_ < 0) || ((pkt_ptr->dts_ - last_patpmt_ts_) > 3000)) {
            last_patpmt_ts_ = pkt_ptr->dts_;
            muxer_.write_pat();
            muxer_.write_pmt();
        }
        while (wait_queue_.size() > 0) {
            auto current_pkt_ptr = wait_queue_.front();
            wait_queue_.pop();
            handle_packet(current_pkt_ptr);
        }
        handle_packet(pkt_ptr);

        return 0;
    }

private:
    int handle_packet(MediaPkt::Ptr pkt_ptr) {
        LOG_I("handle pkt:%s", pkt_ptr->dump().c_str() );
        if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
            muxer_.set_video_codec(pkt_ptr->codec_type_);
            handle_video(pkt_ptr);
        } else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
            muxer_.set_audio_codec(pkt_ptr->codec_type_);
            handle_audio(pkt_ptr);
        } else {
            LOG_E("packet av type(%d) is unkown", pkt_ptr->av_type_);
        }
        return 0;
    }

    int handle_vp8(MediaPkt::Ptr pkt_ptr) {
        muxer_.input_packet(pkt_ptr);
        return 0;
    }

    int handle_h264(MediaPkt::Ptr pkt_ptr) {
        if (pkt_ptr->is_seq_hdr_) {
            uint8_t* data   = (uint8_t*)pkt_ptr->buffer_ptr_->data();
            size_t data_len = pkt_ptr->buffer_ptr_->data_len();

            int ret = get_sps_pps_from_extradata(pps_, pps_len_, sps_, sps_len_, 
                                data, data_len);
            if (ret == 0) {
                log_info_data(sps_, sps_len_, "sps data");
                log_info_data(pps_, pps_len_, "pps data");
            }
            return 0;
        }

        std::vector<std::shared_ptr<DataBuffer>> nalus;
        bool ret = annexb_to_nalus((uint8_t*)pkt_ptr->buffer_ptr_->data(),
                        pkt_ptr->buffer_ptr_->data_len(), nalus);
        if (!ret) {
            return -1;
        }

        auto nalu_pkt_ptr = std::make_shared<MediaPkt>();
        for (std::shared_ptr<DataBuffer> item : nalus) {
            uint8_t* data = (uint8_t*)item->data();
            size_t data_len = (size_t)item->data_len();

            uint8_t nalu_type = data[4] & 0x1f;
            if (H264_IS_AUD(nalu_type)) {
                continue;
            }
            if (H264_IS_PPS(nalu_type)) {
                pps_len_ = data_len;
                memcpy(pps_, data, pps_len_);
                continue;
            }
            if (H264_IS_SPS(nalu_type)) {
                sps_len_ = data_len;
                memcpy(sps_, data, sps_len_);
                continue;
            }
            nalu_pkt_ptr->copy_properties(pkt_ptr);
            nalu_pkt_ptr->buffer_ptr_->reset();
            
            size_t aud_data_len = 0;
            uint8_t* aud_data = get_h264_aud_data(aud_data_len);
            nalu_pkt_ptr->buffer_ptr_->append_data((char*)aud_data, aud_data_len);
            if (H264_IS_KEYFRAME(nalu_type)) {
                nalu_pkt_ptr->buffer_ptr_->append_data((char*)sps_, sps_len_);
                nalu_pkt_ptr->buffer_ptr_->append_data((char*)pps_, pps_len_);
            }
            nalu_pkt_ptr->buffer_ptr_->append_data((char*)data, data_len);
            
            muxer_.input_packet(nalu_pkt_ptr);
        }
        
        return 0;
    }

    int handle_h265(MediaPkt::Ptr pkt_ptr) {
        if (pkt_ptr->is_seq_hdr_) {
            uint8_t* data   = (uint8_t*)pkt_ptr->buffer_ptr_->data();
            size_t data_len = pkt_ptr->buffer_ptr_->data_len();
            HEVC_DEC_CONF_RECORD hevc_info;

            int ret = get_hevc_dec_info_from_extradata(&hevc_info, data, data_len);
            if (ret == 0) {
                ret = get_vps_sps_pps_from_hevc_dec_info(&hevc_info,
                                vps_, vps_len_,
                                sps_, sps_len_,
                                pps_, pps_len_);
                if (ret == 0) {
                    log_info_data(vps_, vps_len_, "vps data");
                    log_info_data(sps_, sps_len_, "sps data");
                    log_info_data(pps_, pps_len_, "pps data");
                }
            }
            return 0;
        }

        std::vector<std::shared_ptr<DataBuffer>> nalus;
        bool ret = annexb_to_nalus((uint8_t*)pkt_ptr->buffer_ptr_->data(),
                        pkt_ptr->buffer_ptr_->data_len(), nalus);
        if (!ret) {
            return -1;
        }

        auto nalu_pkt_ptr = std::make_shared<MediaPkt>();
        bool append_vps_pps_sps = false;

        for (std::shared_ptr<DataBuffer> item : nalus) {
            uint8_t* data = (uint8_t*)item->data();
            size_t data_len = (size_t)item->data_len();

            uint8_t nalu_type = GET_HEVC_NALU_TYPE(data[4]);
            if (nalu_type == NAL_UNIT_ACCESS_UNIT_DELIMITER) {
                continue;
            }

            nalu_pkt_ptr->copy_properties(pkt_ptr);
            nalu_pkt_ptr->buffer_ptr_->reset();
            
            size_t aud_data_len = 0;
            uint8_t* aud_data = get_h265_aud_data(aud_data_len);
            nalu_pkt_ptr->buffer_ptr_->append_data((char*)aud_data, aud_data_len);
            if ((nalu_type >= NAL_UNIT_CODED_SLICE_BLA) && (nalu_type <= NAL_UNIT_RESERVED_23) && !append_vps_pps_sps) {
                nalu_pkt_ptr->buffer_ptr_->append_data((char*)H264_START_CODE, sizeof(H264_START_CODE));
                nalu_pkt_ptr->buffer_ptr_->append_data((char*)vps_, vps_len_);
                nalu_pkt_ptr->buffer_ptr_->append_data((char*)H264_START_CODE, sizeof(H264_START_CODE));
                nalu_pkt_ptr->buffer_ptr_->append_data((char*)sps_, sps_len_);
                nalu_pkt_ptr->buffer_ptr_->append_data((char*)H264_START_CODE, sizeof(H264_START_CODE));
                nalu_pkt_ptr->buffer_ptr_->append_data((char*)pps_, pps_len_);
                append_vps_pps_sps = true;
            }
            nalu_pkt_ptr->buffer_ptr_->append_data((char*)H264_START_CODE, sizeof(H264_START_CODE));
            nalu_pkt_ptr->buffer_ptr_->append_data((char*)data + 4, data_len - 4);
            
            muxer_.input_packet(nalu_pkt_ptr);
        }
        
        return 0;
    }

    int handle_video(MediaPkt::Ptr pkt_ptr) {
        if (pkt_ptr->codec_type_ == MEDIA_CODEC_H264) {
            return handle_h264(pkt_ptr);
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_VP8) {
            return handle_vp8(pkt_ptr);
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_H265) {
            return handle_h265(pkt_ptr);
        } else {
            LOG_I("handle video can't handle codec type:%d", pkt_ptr->codec_type_);
        }
        return 0;
    }

    int handle_audio_aac(MediaPkt::Ptr pkt_ptr) {
        if (pkt_ptr->is_seq_hdr_) {
            log_info_data((uint8_t*)pkt_ptr->buffer_ptr_->data(),
                pkt_ptr->buffer_ptr_->data_len(), "audio data");
            bool ret = get_audioinfo_by_asc((uint8_t*)pkt_ptr->buffer_ptr_->data(),
                                        pkt_ptr->buffer_ptr_->data_len(), aac_type_, sample_rate_, channel_);
            if (!ret) {
                LOG_E("audio asc decode error");
                return -1;
            }
            LOG_I("audio asc decode aac type:%d, sample rate:%d, channel:%d",
                    aac_type_, sample_rate_, channel_);
            return 0;
        }
        if ((aac_type_ == 0) || (sample_rate_ == 0) || (channel_ == 0)) {
            LOG_I("audio config is not ready");
            return 0;
        }
        

        uint8_t adts_data[32];
        int adts_len = make_adts(adts_data, aac_type_,
                sample_rate_, channel_, pkt_ptr->buffer_ptr_->data_len());
        assert(adts_len == 7);

        pkt_ptr->buffer_ptr_->consume_data(0 - adts_len);
        uint8_t* p = (uint8_t*)pkt_ptr->buffer_ptr_->data();
        memcpy(p, adts_data, adts_len);

        muxer_.input_packet(pkt_ptr);
        return 0;
    }

    int handle_audio_opus(MediaPkt::Ptr pkt_ptr) {
        muxer_.input_packet(pkt_ptr);
        return 0;
    }

    int handle_audio(MediaPkt::Ptr pkt_ptr) {
        if (pkt_ptr->codec_type_ == MEDIA_CODEC_AAC) {
            return handle_audio_aac(pkt_ptr);
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_OPUS) {
            return handle_audio_opus(pkt_ptr);
        }
        return 0;
    }

public:
    virtual int output_packet(MediaPkt::Ptr pkt_ptr) override {
        FILE* file_p = fopen(ts_filename.c_str(), "ab+");
        if (file_p) {
            fwrite(pkt_ptr->buffer_ptr_->data(),
                1,
                pkt_ptr->buffer_ptr_->data_len(),
                file_p);
            fclose(file_p);
        }
        return 0;
    }

private:
    std::string filename_;
    MpegtsMux muxer_;
    uint8_t vps_[1024];
    uint8_t pps_[1024];
    uint8_t sps_[1024];
    size_t  vps_len_ = 0;
    size_t  pps_len_ = 0;
    size_t  sps_len_ = 0;

    uint8_t aac_type_ = 0;
    int sample_rate_  = 0;
    uint8_t channel_  = 0;

private:
    std::queue<MediaPkt::Ptr> wait_queue_;
    bool video_ready_ = false;
    bool audio_ready_ = false;
    bool ready_       = false;
    int64_t last_patpmt_ts_ = -1;
};

class DemuxerCallback : public AvFormatCallback
{
public:
    DemuxerCallback(MuxerCallback* cb):output_cb_(cb) {
    }
    virtual ~DemuxerCallback() {
    }

public:
    virtual int output_packet(MediaPkt::Ptr pkt_ptr) override {
        return output_cb_->insert_packet(pkt_ptr);
    }

private:
    MuxerCallback* output_cb_ = nullptr;
};

int main(int argn, char** argv) {
    flv_filename.assign("./data/in/h264.640x360_aac_31s.flv");
    ts_filename.assign("./data/out/ts_mux.ts");

    if (argn ==3 ) {
        flv_filename.assign(argv[1]);
        ts_filename.assign(argv[2]);
    }
    LOG_SET_FILE("log_mpegts_mux.log");
    LOG_I("input flv file:%s", flv_filename.c_str());

    FILE* fh_p = fopen(flv_filename.c_str(), "r");

    if (!fh_p) {
        LOG_E("fail to open flv filename:%s\r\n", flv_filename.c_str());
        return -1;
    }

    char buffer[2048];
    int n = 0;

    muxer_cb_p = new MuxerCallback(ts_filename);
    
    DemuxerCallback cb(muxer_cb_p);
    FlvDemuxer demuxer(&cb);
    do
    {
        n = fread(buffer, 1, sizeof(buffer), fh_p);
        auto pkt_ptr = std::make_shared<MediaPkt>();
        pkt_ptr->fmt_type_ = MEDIA_FORMAT_FLV;
        pkt_ptr->key_ = "live/1000";
        pkt_ptr->buffer_ptr_->append_data(buffer, n);

        demuxer.input_packet(pkt_ptr);
    } while (n > 0);

    fclose(fh_p);

    delete muxer_cb_p;
}
}