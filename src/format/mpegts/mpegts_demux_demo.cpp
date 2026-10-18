#include "Dvr.h"
#include "av.hpp"
#include "logger.hpp"
#include "MediaPkt.hpp"
#include "MpegtsDemux.hpp"
#include <cstdint>
#include <functional>
#include <string>
#include <memory>
#include <sstream>

#include "Ts.h"

namespace nsMedia {

namespace nsTsNew {

using namespace nsFormat;

class TsDemuxI  {
private:
public:
    TsDemuxI() {}
    virtual ~TsDemuxI() { SAFE_DELETE(m_tsDemux); }
    int MakeStreamers() {
        if (!(m_tsDemux = new TsDemux())) {
            LINE_LOG_E("make streamer flvdemux error");
            return -1;
        }
              m_tsDemux->m_report_cbk = std::bind(&TsDemuxI::OnReport,  this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
            m_tsDemux->m_pkt_out_cbk = std::bind(&TsDemuxI::SourceData, this, std::placeholders::_1);
        return 0;
    }
    int InputTsData(uint8_t *_buf, size_t _len) {
        if (!m_tsDemux) {
            LINE_LOG_E("ts demux streamer is not ready");
            return -1;
        }
        // MediaPkt::Ptr pkt_ptr = std::make_shared<MediaPkt>();
        // pkt_ptr->buffer_ptr_->append_data((char *)_buf, _len);
        m_tsDemux->handle_data((char *)_buf, _len);
        return 0;
    }
    virtual void OnReport(const std::string &name, const std::string &type,
                          const std::string &value) {
        LOG_W("report name:%s, type:%s, value:%s", name.c_str(), type.c_str(), value.c_str());
    }

public:
    virtual int SourceData(MediaPkt::Ptr pkt_ptr);
private:
    TsDemux *m_tsDemux = nullptr;
    int HandleH264(MediaPkt::Ptr pkt_ptr);
    void HandleAudioAac(MediaPkt::Ptr pkt_ptr);
    int HandleAudioOpus(MediaPkt::Ptr pkt_ptr);
    void handleAudioOpus(const uint8_t *_buf, int _len);
};

int TsDemuxI::SourceData(MediaPkt::Ptr pkt_ptr) {
    LOG_I("media_packet:%s", pkt_ptr->dump().c_str());
    // // LOG_HEX((uint8_t*)pkt_ptr->buffer_ptr_->Data(), pkt_ptr->buffer_ptr_->DataLen(), "media_data:");
    // tsMuxI->inMediaDat(pkt_ptr);
    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        if (pkt_ptr->codec_type_ == MEDIA_CODEC_H264) { return HandleH264(pkt_ptr); }
        else if (pkt_ptr->codec_type_ == MEDIA_CODEC_VP8) {}
        else if (pkt_ptr->codec_type_ == MEDIA_CODEC_H265) {}
        else {
            char error_sz[128];
            snprintf(error_sz, sizeof(error_sz),
                     "handle video can't handle codec type:%d", pkt_ptr->codec_type_);
            // ReportEvent("error", error_sz);
            LOG_E("handle video can't handle codec type:%d", pkt_ptr->codec_type_);
        }
    }
    else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        if (pkt_ptr->codec_type_ == MEDIA_CODEC_AAC) {
            HandleAudioAac(pkt_ptr);return 0;
        }
        else if (pkt_ptr->codec_type_ == MEDIA_CODEC_OPUS) {
            return HandleAudioOpus(pkt_ptr);
        }
        else {
            LOG_E("handle audio can't handle codec type:%d", pkt_ptr->codec_type_);
        }
        // char error_sz[128];
        // snprintf(error_sz, sizeof(error_sz), "not support audio codec type:%s",
        // codectype_tostring(pkt_ptr->codec_type_).c_str()); ReportEvent("error",
        // error_sz);
        return -1;
    }
    // else if(pkt_ptr->av_type_ == MEDIA_TS_PKT_TYPE ) {
    //     // TsHeader tsHdr;
    //     // tsHdr.parse(pkt_ptr->data());
    //     // LOG_I("===================ts_pkt=%s", tsHdr.dump().c_str() );
        
    //     TsHeader tsHdr;
    //     tsHdr.parse(pkt_ptr->data());
    //      if(tsHdr._PID == 17){return 0;}
    //     static int cnt = 0;
    //     if (cnt++ > 3) {
    //         if (tsHdr._PID == 4096 || tsHdr._PID == 0 || tsHdr._PID == 17) { return 0; }
    //     }

    //     static int outCnt=0;
    //     char tmpBuf[1024]={0};
    //     snprintf(tmpBuf, sizeof(tmpBuf),"ts_hdr=cnt=%d %s\n", outCnt++, tsHdr.dump().c_str());
    //     writeDbgBuf(g_filenameOutParseTsDbg, pkt_ptr->data(), pkt_ptr->data_len(), tmpBuf );

    //     Dvr::wr(g_filenameOutParseTs, pkt_ptr->data(), pkt_ptr->data_len());
    // }
    else {
        char error_sz[128];
        snprintf(error_sz, sizeof(error_sz), "packet av type(%d) is unkown",
                 pkt_ptr->av_type_);
        // ReportEvent("error", error_sz);
        LINE_LOG_E("packet av type(%d) is unkown", pkt_ptr->av_type_);
    }
    return 0;
}

int TsDemuxI::HandleH264(MediaPkt::Ptr pkt_ptr) {
    Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME("ts_demux.h264"), (uint8_t *)pkt_ptr->buffer_ptr_->data(),
            pkt_ptr->buffer_ptr_->data_len());
    return 0;
}

void TsDemuxI::HandleAudioAac(MediaPkt::Ptr pkt_ptr) {
    // static int cnt = 0;
    // std::stringstream ss;
    // ss << "aac_cnt=" << cnt++ << "\n";
    // makeBufLogDat(ss, (uint8_t *)pkt_ptr->buffer_ptr_->Data(), pkt_ptr->buffer_ptr_->DataLen(),
    //               "");
    // ss<<"\n";
    // Dvr::wr(outFilenameAudioAacDbg, (uint8_t *)ss.str().c_str(), ss.str().size());

    Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME("ts_demux.aac"), (uint8_t *)pkt_ptr->buffer_ptr_->data(),
            pkt_ptr->buffer_ptr_->data_len());
}

void TsDemuxI::handleAudioOpus(const uint8_t *_buf, int _len) {
    // if (!m_oggMuxer.m_init) {
    //     if (!m_oggMuxer.init()) { FATAL("init ogg muxer err\n"); }
    // }
    // m_oggMuxer.handleDat(_buf, _len);
}

int TsDemuxI::HandleAudioOpus(MediaPkt::Ptr pkt_ptr) {
    // Dvr::wr(outAudioFilename,
    //         (uint8_t *)pkt_ptr->buffer_ptr_->Data(),
    //         pkt_ptr->buffer_ptr_->DataLen());
    Dvr::wr_block_by_rm_first(DVR_MAKE_FILE_NAME("ts_demux.opus.bin"), (uint8_t *)pkt_ptr->buffer_ptr_->data(),
                     pkt_ptr->buffer_ptr_->data_len());
    handleAudioOpus((uint8_t *)pkt_ptr->buffer_ptr_->data(),
                    pkt_ptr->buffer_ptr_->data_len());
    return 0;
}









int main_new(int argn, char** argv) {
    std::string inTsFilename = "./data/in/h264_640x360_aac_31s.ts";

    LOG_SET_LEVEL_BY_STR("DEBUG");
    LOG_SET_FILE("log_ts_demux.log");
    auto tsDemuxI = std::make_shared<TsDemuxI>();
    FILE *file_p = fopen(inTsFilename.c_str(), "r");
    if (!file_p) {
        LINE_LOG_E("open ts file error:%s", inTsFilename.c_str());
        return -1;
    }
    tsDemuxI->MakeStreamers();
    uint8_t read_data[188 * 10];
    size_t read_n = 0;
    do {
        read_n = fread(read_data, 1, sizeof(read_data), file_p);
        if (read_n > 0) { tsDemuxI->InputTsData(read_data, read_n); }
    } while (read_n > 0);

    LOG_I("mpegts dump done");                                                                                                                                                                                                                                                                                        

    // tsDemuxI->m_oggMuxer.MuxerFlush();

    tsDemuxI = nullptr;
    return 0;
}
}


namespace nsTsOld {
    #define TS_MAX 188
class MediaDataGet : public AvFormatCallback {
public:
    MediaDataGet() {};
    virtual ~MediaDataGet() {};

public:
    void handle_video(MediaPkt::Ptr _pkt){
        std::string filename = "ts_demux.h264";
        uint8_t* buf = (uint8_t*)_pkt->data();
        uint32_t buf_len = _pkt->data_len();

        if(buf_len == 6){
            LOG_HEX_D(buf, buf_len, "=======12312\n");
            return;
        }

        Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), buf, buf_len);
    }
    void handle_audio(MediaPkt::Ptr _pkt){
        std::string filename = "ts_demux.aac";
        uint8_t* buf = (uint8_t*)_pkt->data();
        uint32_t buf_len = _pkt->data_len();
        Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), buf, buf_len);
    }

    virtual int output_packet(MediaPkt::Ptr _pkt) {
        LOG_I("pkt:%s", _pkt->dump().c_str());
        if(_pkt->av_type_ == MEDIA_VIDEO_TYPE){
            handle_video(_pkt);
        }
        if(_pkt->av_type_ == MEDIA_AUDIO_TYPE){
            handle_audio(_pkt);
        }
        return 0;
    }
};

int main_old(int argn, char** argv) {
    unsigned char data[TS_MAX];
    MpegtsDemux demux_obj;
    MediaDataGet cb;
    
    std::string filename = "./data/in/h264_640x360_aac_31s.ts";
    FILE* file_p;
    if (argn == 2) {
        filename = argv[1];
    }

    LOG_SET_FILE("log_mpegts_demux.log");
    LOG_I("input ts name:%s.\r", filename.c_str());

    file_p = fopen(filename.c_str(), "r");
    fseek(file_p, 0L, SEEK_END); /* 定位到文件末尾 */
    size_t flen = ftell(file_p); /* 得到文件大小 */
    fseek(file_p, 0L, SEEK_SET); /* 定位到文件开头 */

    do {
        DATA_BUFFER_PTR data_ptr = std::make_shared<DataBuffer>();
        fread(data, TS_MAX, 1, file_p);
        data_ptr->append_data((char*)data, TS_MAX);
        demux_obj.decode(data_ptr, &cb);
        flen -= TS_MAX;
    } while(flen > 0);

    LOG_I("read file eof....");
    return 1;
}
}



extern int  main_ts2ts(int argc, char const *argv[]);

extern int main_ts_dump(int argc, char const *argv[]);

int main(int argn, char** argv) {
    // return nsTsOld::main_old(argn, argv);
    // return nsTsNew::main_new(argn, argv);
    return main_ts2ts(argn, (char const **)argv);
    // return main_ts_dump(argn, (char const **)argv);

}

}
