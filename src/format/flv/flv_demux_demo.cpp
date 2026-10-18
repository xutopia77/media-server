#include "Dvr.h"
#include "AudioPub.hpp"
#include "av.hpp"
#include "FlvDemux.hpp"
#include "H264Header.hpp"
#include "MediaPkt.hpp"
#include "logger.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <stdio.h>
#include <sstream>

namespace nsMedia {
namespace {

int get_sei_buffer(unsigned char *data, uint32_t size, unsigned char *buffer, int *count, int *nType) {
    unsigned char *sei = data;
    int sei_type = 0;
    unsigned sei_size = 0;
    do {
        sei_type += *sei;
        *nType = sei_type;
    } while (*sei++ == 255);
    do {
        sei_size += *sei;
        
    } while (*sei++ == 255);
    LOG_I("==============sei=%d", sei_size);
    LOG_HEX_I(data+sei_size+5, 64, "=1231=");
    if (sei_size <= (data + size - sei)) {
        if (buffer && count) {
            if (*count > (int)sei_size) {
                memcpy(buffer, sei, sei_size);
            }
        }
        *count = sei_size;

        LOG_HEX_I(buffer, sei_size, "seiiiiiiii");

        return sei_size;
    }
    return -1;
}

// [todo] 整理一下这个函数
int get_sei_nalu(unsigned char *data, uint32_t size, unsigned char *buffer, int buf_size, int *nType) {
    unsigned char *sei = data+1;
    int sei_type = 0;
    unsigned sei_size = 0;
    do {
        sei_type += *sei;
        *nType = sei_type;
    } while (*sei++ == 255);
    do {
        sei_size += *sei;
        
    } while (*sei++ == 255);
    size_t sei_nalu_size=sei-data;
    // LOG_I("==============sei=%d,%d", sei_size, sei_nalu_size);
    // LOG_HEX_I(data+sei_size+5, 64, "=1231=");
    if (sei_size <= (data + size - sei)) {
        if (buffer && buf_size) {
            if (buf_size > (int)sei_size) {
                memcpy(buffer, data, sei_size+sei_nalu_size+1);
                // memcpy(buffer, sei, sei_size);
            }
        }
        return sei_size+sei_nalu_size+1;
    }
    return -1;
}




}

class AvOutputer : public AvFormatCallback {
private:
    void handle_video(MediaPkt::Ptr _pkt) {
        LOG_I("flv pkt:%s", _pkt->dump().c_str());
        std::string filename = "flv_demux.h264";
        if (_pkt->is_seq_hdr_) {
            uint8_t *buf = (uint8_t *)_pkt->data();
            uint32_t buf_len = _pkt->data_len();
            uint8_t pps[256] = {0};
            uint8_t sps[256] = {0};
            size_t sps_len = 0, pps_len = 0;
            int ret = get_sps_pps_from_extradata(pps, pps_len, sps, sps_len, buf, buf_len);
            if (ret < 0) {
                LOG_E("live user receive wrong h264 extra data");
                log_info_data((uint8_t *)_pkt->buffer_ptr_->data(), _pkt->buffer_ptr_->data_len(),
                              "wrong video h264 seq data");
                return ;
            }
            uint8_t startCode[] = {0, 0, 0, 1};
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), startCode, 4);
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), (uint8_t *)sps, sps_len);
            LOG_HEX_I(sps, sps_len, "sps");
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), startCode, 4);
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), (uint8_t *)pps, pps_len);
            LOG_HEX_I(pps, pps_len, "pps");
            return ;
        }
        else {
            if (_pkt->data_len() <= 4) {
                FATAL("tooooooooo small\n");
            }
            uint8_t *buf = (uint8_t *)_pkt->data() + 4;
            uint32_t buf_len = _pkt->data_len() - 4;
            uint8_t start_code[4] = {0, 0, 0, 1};
            if (buf[0] == 6) {
                // // 假设'data'是指向NAL单元数据的指针，'size'是数据的大小
                // unsigned char sei_buffer[1602] = {0};
                // int sei_count = sizeof(sei_buffer);
                // int sei_type = 0;
                // int nsize = get_sei_buffer(buf+1, buf_len-1, sei_buffer, &sei_count, &sei_type);
                // if (sei_type == 5) { // 用户未注册数据
                //     // 处理sei_buffer中的数据
                // }
                unsigned char sei_nalu[1602] = {0};
                int sei_type = 0;
                int sei_size = get_sei_nalu(buf, buf_len, sei_nalu, sizeof(sei_nalu), &sei_type);
                if (sei_size > 0) {
                    Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), start_code, 4);
                    Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), sei_nalu, sei_size);
                    if (buf_len - sei_size - 4 > 0) {
                        Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), start_code, 4);
                        Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), buf + sei_size + 4, buf_len - sei_size - 4);
                    }
                }
            }
            else {
                Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), start_code, 4);
                Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), buf, buf_len);
            }
        }
    }
    void handle_audio(MediaPkt::Ptr _pkt) {
        LOG_I("flv pkt:%s", _pkt->dump().c_str());
        std::string filename = "flv_demux.aac";
        uint8_t *buf = (uint8_t *)_pkt->data();
        uint32_t buf_len = _pkt->data_len();
        if( buf_len == 2 ){
            if(buf[0]==0 && buf[1] == 0){
                return;
            }
        }
        uint8_t adts_buf[32] = {0};
        uint32_t adts_len = make_adts(adts_buf, 2, 4100, 2, buf_len);
        Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), adts_buf, adts_len);
        Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), buf, buf_len);
    }

public:
    virtual int output_packet(MediaPkt::Ptr _pkt) override {

        if (_pkt->av_type_ == MEDIA_VIDEO_TYPE) {
            handle_video(_pkt);
        }
        if(_pkt->av_type_ == MEDIA_AUDIO_TYPE){
            handle_audio(_pkt);
        }

        return 0;
    }
};
}

using namespace nsMedia;
int main(int argn, char** argv) {
    std::string filename = "./data/in/h264.640x360_aac_31s.flv";
    if (argn == 2) {
        filename = (argv[1]);
    }
    LOG_SET_FILE("log_flv_demux.log");
    LOG_I("input flv file:%s", filename.c_str());
    FILE* fh_p = fopen(filename.c_str(), "r");

    if (!fh_p) {
        LOG_E("fail to open filename:%s\r\n", filename.c_str());
        return -1;
    }

    AvOutputer outputer;
    FlvDemuxer demuxer(&outputer);

    char buffer[2048];
    int n = 0;

    do
    {
        n = fread(buffer, 1, sizeof(buffer), fh_p);
        auto _pkt = std::make_shared<MediaPkt>();
        _pkt->fmt_type_ = MEDIA_FORMAT_FLV;
        _pkt->key_ = "live/1000";
        _pkt->buffer_ptr_->append_data(buffer, n);

        demuxer.input_packet(_pkt);
    } while (n > 0);

    fclose(fh_p);

    LOG_I("file info:%s", demuxer.m_file_hdr.dump().c_str());

    return 0;
}