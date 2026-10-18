

#ifndef _FILE_DEMUX_H
#define _FILE_DEMUX_H

#ifndef WIN32
#include <unistd.h>
#endif

#include <functional>
#include <vector>

#include "FlvDemux.hpp"
#include "MediaPkt.hpp"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}
namespace nsMedia {
class FileDemuxI {
protected:
    struct AvPktInfo{
        int64_t pts_ms = 0;
        int64_t dts_ms = 0;
        int64_t dur_ms = 0;
        AVPacket* pkt = nullptr;
    };
public:
    enum class Status {
        Ok,
        Error,
        Eof,
    } m_cur_status=Status::Error;
    // 得到一帧数据之后，送给外部调用接口
    std::function<void(MediaPkt::Ptr _pkt)> m_pkt_out_cbk = nullptr;
    std::vector<MediaPkt::Ptr> m_cur_pkt_vec;
    FileDemuxI(){};
    virtual ~FileDemuxI(){};

    bool m_isBitrateCtrl = true;
    std::string m_filename;
    virtual Status get_frame() = 0;
};

class FileDemuxFf : public FileDemuxI {
private:
    AVFormatContext *m_avFmtCtx = NULL;
    AVBitStreamFilterContext *m_h264bsfc = NULL;

    int64_t m_startDemuxTimMs = 0;

    // video
    int m_videoStreamIdx = -1;
    bool isGetSpsPps = false;
    // audio
    int m_audio_channels = -1;
    int m_audio_sample_index = 8;
    int m_audioStreamIdx = -1;
    void handle_avPkt(AVPacket *_avPktPtr);
    void processH264MediaPkt(const uint8_t *buf, uint32_t len, uint8_t naluType, const AvPktInfo* _pkt);
    void processH264MediaPkt(const AvPktInfo* _pkt);
    void handle_audioAvPkt(AvPktInfo* _pkt);
    void handle_videoAvPkt(AvPktInfo* _pkt);

    FILE *m_audioFp = NULL;
    FILE *m_videoFp = NULL;
    bool m_b_inited = false;
    bool init();
    void releasse();

public:
    FileDemuxFf() {}
    ~FileDemuxFf();
    Status get_frame() override;
};

class FileDemuxNative : public FileDemuxI {
   private:
    // 解码器的回调类
    class AvFmtProcess : public AvFormatCallback {
       private:
       public:
        AvFmtProcess(){};
        ~AvFmtProcess(){};
        virtual int output_packet(MediaPkt::Ptr pkt_ptr) override {
            m_processPktCbk(pkt_ptr);
            return 0;
        };
        std::function<void(MediaPkt::Ptr pkt_ptr)> m_processPktCbk;
    };
    AvFmtProcess m_fmtDatProcInter;
    // 在解码器的回调类中进行调用
    void processFmtDatInter(MediaPkt::Ptr pkt_ptr);

    // 视频信息
    float    m_videoFps;
    int64_t  m_videoLastDtsMs = 0;
    uint32_t getVideoCycleMs() {
        return m_videoFps != 0 ? 1000 / m_videoFps : 0;
    }
    // 音频信息
    float    m_audioFps;
    int64_t  m_audioLastDtsMs = 0;
    uint32_t getAudioCycleMs() {
        return m_audioFps != 0 ? 1000 / m_audioFps : 0;
    }

    // 包缓存
    std::vector<MediaPkt::Ptr> m_videoPktCache;
    std::vector<MediaPkt::Ptr> m_audioPktCache;

    // 上次消费视频的时间，在消费的地方更新
    int64_t m_lastUpdateVideoMs = 0;
    // 上次消费音频的时间，在消费的地方更新
    int64_t m_lastUpdateAudioMs = 0;
    // 是否需要读取数据
    bool isNeedread();

   public:
    FileDemuxNative(){};
    ~FileDemuxNative(){};
    Status get_frame() override;
};
}
#endif
