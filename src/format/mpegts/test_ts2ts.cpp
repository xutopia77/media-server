

#include "Dvr.h"
#include "MediaPkt.hpp"
#include "mpegts/Ts.h"
#include <cstdlib>
#include <functional>
#include <string>

namespace nsMedia {

namespace nsTs2ts {

using namespace nsFormat;



class TsMuxI {
private:
    TsMux *m_tsMux = nullptr;

public:
    virtual ~TsMuxI() { SAFE_DELETE(m_tsMux); }
    virtual int SourceData(MediaPkt::Ptr pkt_ptr) ;
  
    virtual void OnReport(const std::string &name, const std::string &type,
                          const std::string &value) {
                            LOG_I("%s,%s,%s", name.c_str(), type.c_str(), value.c_str() );
                          }
    int MakeStreamers() {
        m_tsMux = new TsMux();
        LOG_I("bind cbk============");
        m_tsMux->m_pkt_out_cbk = std::bind(&TsMuxI::SourceData, this, std::placeholders::_1 );
        m_tsMux->m_report_cbk = std::bind(&TsMuxI::OnReport, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3 );
        return 0;
    }
    void inMediaDat(MediaPkt::Ptr pkt_ptr) { m_tsMux->handle_pkt(pkt_ptr); }
};
std::shared_ptr<TsMuxI> tsMuxI = nullptr;

static std::string g_filenameOutTsMux = DVR_MAKE_FILE_NAME("ts_2ts.ts");

int TsMuxI::SourceData(MediaPkt::Ptr pkt_ptr) {
    // LOG_I("ts_mux_i handle media data");
    FILE *file_p = fopen(g_filenameOutTsMux.c_str(), "ab+");
    if (file_p) {
#if 0
        static bool isFirst = false;
        if (isFirst) {
            const uint8_t aaArr[] = {
                0x47, 0x40, 0x11, 0x10, 0x00, 0x42, 0xF0, 0x25, 0x00, 0x01,
                0xC1, 0x00, 0x00, 0xFF, 0x01, 0xFF, 0x00, 0x01, 0xFC, 0x80,
                0x14, 0x48, 0x12, 0x01, 0x06, 0x46, 0x46, 0x6D, 0x70, 0x65,
                0x67, 0x09, 0x53, 0x65, 0x72, 0x76, 0x69, 0x63, 0x65, 0x30,
                0x31, 0x77, 0x7C, 0x43, 0xCA,

                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,

                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,

                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,

                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                0xFF, 0xFF, 0xFF, 0xFF, 0xFF,

                0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
      
                fwrite(aaArr, 1, sizeof(aaArr), file_p);
            isFirst = false;
        }
#endif
        fwrite(pkt_ptr->buffer_ptr_->data(), 1, pkt_ptr->buffer_ptr_->data_len(),
               file_p);
        fclose(file_p);
    }
    else {
        LOG_W("open file err %s", g_filenameOutTsMux.c_str() );
    }
    return 0;
}





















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
    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        tsMuxI->inMediaDat(pkt_ptr);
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
        tsMuxI->inMediaDat(pkt_ptr);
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

int main_ts2ts(int argc, char const *argv[]) {

    std::string strcmd = "rm -rf " + g_filenameOutTsMux;
    system(strcmd.c_str());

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
    tsMuxI = std::make_shared<TsMuxI>();

    if (tsMuxI->MakeStreamers() < 0) {
        LOG_E("ts muxI make error");
        return -1;
    }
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

}
int main_ts2ts(int argc, char const *argv[]) {
    return nsMedia::nsTs2ts::main_ts2ts(argc, argv);
}
