#include "FlvDemux.hpp"
#include "flv_mux.hpp"
#include "logger.hpp"
#include <iostream>
#include <memory>
#include <sstream>
namespace nsMedia {
std::shared_ptr<FlvDemuxer> demuxer_ptr;
std::shared_ptr<FlvMuxer> muxer_ptr;
std::string src_file;
std::string dst_file;

class MediaCallback : public AvFormatCallback
{
public:
    virtual int output_packet(MediaPkt::Ptr pkt_ptr) {
        std::stringstream ss;

        ss << "demux av type:" << pkt_ptr->av_type_ << ", codec type:" << pkt_ptr->codec_type_
           << ", is key:" << pkt_ptr->is_key_frame_ << ", is seqhdr:" << pkt_ptr->is_seq_hdr_
           << ", dts:" << pkt_ptr->dts_ << ", pts:" << pkt_ptr->pts_
           << ", stream key:" << pkt_ptr->key_ << ", data len:" << pkt_ptr->buffer_ptr_->data_len();
        
        LOG_I("%s", ss.str().c_str());

        muxer_ptr->input_packet(pkt_ptr);
        return 0;
    }
};

class FileOutputCallback : public AvFormatCallback
{
public:
    virtual int output_packet(MediaPkt::Ptr pkt_ptr) {
        std::stringstream ss;

        ss << "mux av type:" << pkt_ptr->av_type_ << ", codec type:" << pkt_ptr->codec_type_
           << ", is key:" << pkt_ptr->is_key_frame_ << ", is seqhdr:" << pkt_ptr->is_seq_hdr_
           << ", dts:" << pkt_ptr->dts_ << ", pts:" << pkt_ptr->pts_
           << ", stream key:" << pkt_ptr->key_
           << ", data len:" << pkt_ptr->buffer_ptr_->data_len();
        
        log_info_data((uint8_t*)pkt_ptr->buffer_ptr_->data(), pkt_ptr->buffer_ptr_->data_len(), ss.str().c_str());

        FILE* fh = fopen(dst_file.c_str(), "ab+");
        if (fh) {
            fwrite(pkt_ptr->buffer_ptr_->data(), pkt_ptr->buffer_ptr_->data_len(), 1, fh);
            fclose(fh);
        }
        return 0;
    }
};

int main(int argn, char** argv)
{
    if (argn < 3) {
        std::cout << "please input right parameters" << std::endl;
        return -1;
    }

    src_file = argv[1];
    dst_file = argv[2];

    MediaCallback media_cb;
    FileOutputCallback file_cb;

    demuxer_ptr = std::make_shared<FlvDemuxer>(&media_cb);
    muxer_ptr   = std::make_shared<FlvMuxer>(true, true, &file_cb);
    
    LOG_SET_FILE("log_flv_mux.log");

    LOG_I("input file:%s, output file:%s", src_file.c_str(), dst_file.c_str());
    FILE* fh = fopen(src_file.c_str(), "r");
    char data[4096];
    int n;

    if (fh) {
        do
        {
            n = fread(data, 1, sizeof(data), fh);
            LOG_I("file read n:%d", n);
            if (n > 0) {
                auto pkt_ptr = std::make_shared<MediaPkt>();
                pkt_ptr->buffer_ptr_->append_data(data, n);
                demuxer_ptr->input_packet(pkt_ptr);
            }
        } while (n > 0);
        
        fclose(fh);
    }
    return 0;
}
}