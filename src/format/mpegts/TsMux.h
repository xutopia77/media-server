#ifndef _TS_MUX_H
#define _TS_MUX_H
#include "TsPub.h"
#include <functional>
#include <queue>

namespace nsMedia {
namespace nsFormat
{

class TsMux {
public:
    uint32_t m_cur_pkt_cnt=0;
    // one ts pkt
    std::function<void(MediaPkt::Ptr _pkt)> m_pkt_out_cbk ;
    std::function<void(const std::string& _name, const std::string& _t, const std::string& _v)> m_report_cbk ;
    // module name
    std::string m_name;
    TsMux();
    virtual ~TsMux(){};

private:
    static uint8_t* GetH264AudData(size_t& len);
    static uint8_t* GetH265AudData(size_t& len);

public:
    int InputPacket(MediaPkt::Ptr pkt_ptr);
    void SetVideoFlag(bool flag) { has_video_ = flag;}
    bool HasVideo() { return has_video_; }
    void SetAudioFlag(bool flag) { has_audio_ = flag;}
    bool HasAudio() { return has_audio_; }

    void SetVideoCodec(MEDIA_CODEC_TYPE codec) { video_codec_type_ = codec; }
    void SetAudioCodec(MEDIA_CODEC_TYPE codec) { audio_codec_type_ = codec; }
    MEDIA_CODEC_TYPE getVideoCodec() { return video_codec_type_; }
    MEDIA_CODEC_TYPE getAudioCodec() { return audio_codec_type_; }

    void SetAudioParams(uint8_t aac_type, int sample_rate, uint8_t channel) {
        aac_type_ = aac_type;
        sample_rate_ = sample_rate;
        channel_ = channel;
    }

public:
    virtual void handle_pkt(MediaPkt::Ptr pkt_ptr);

private:
    std::stringstream m_muxSsPrt;
    uint8_t m_pmtCnt=0;
    int WritePat();
    int WritePmt();
    int GeneratePat();
    int GeneratePmt();
    int WritePes(MediaPkt::Ptr pkt_ptr);
    int WritePesHeader(int64_t data_size, bool is_video, int64_t dts, int64_t pts);
    int WriteTs(uint8_t* data, uint8_t flag, int64_t ts);
    int WritePcr(uint8_t* data, int64_t ts);
    int AdaptationBufInit(uint8_t* data, uint8_t data_size, uint8_t remain_bytes);

    bool bNeedWratePatPmt();
    uint32_t m_adaptation_field_buf[TS_PACKET_SIZE]={0};
private:
    int HandlePacket(MediaPkt::Ptr pkt_ptr);
    int HandleVideo(MediaPkt::Ptr pkt_ptr);
    int HandleAudio(MediaPkt::Ptr pkt_ptr);
    void TsOutput(MediaPkt::Ptr pkt_ptr, uint8_t* data);
    void do_pkt_out(MediaPkt::Ptr pkt_ptr, uint8_t* data);

    int HandleH264(MediaPkt::Ptr pkt_ptr);
    int HandleH265(MediaPkt::Ptr pkt_ptr);
    int HandleVpx(MediaPkt::Ptr pkt_ptr);

    int HandleAudioAac(MediaPkt::Ptr pkt_ptr);
    int HandleAudioOpus(MediaPkt::Ptr pkt_ptr);

    void ReportEvent(const std::string& type, const std::string& value);

private:
    static uint8_t H264_AUD_DATA[];
    static uint8_t H265_AUD_DATA[];

private:
    uint32_t pmt_count_     = 1;
    // uint8_t pat_data_[TS_PACKET_SIZE];
    uint8_t pmt_data_[TS_PACKET_SIZE];
    uint8_t pes_header_[TS_PACKET_SIZE];

private://about pat
    uint16_t transport_stream_id_ = 1;
    uint8_t  pat_ver_ = 0;
    uint16_t program_number_ = 1;

private://about pmt
    bool has_video_ = true;
    bool has_audio_ = true;
    MEDIA_CODEC_TYPE video_codec_type_ = MEDIA_CODEC_H264;
    MEDIA_CODEC_TYPE audio_codec_type_ = MEDIA_CODEC_AAC;

    uint16_t pmt_pid_    = 0x1001;
    uint16_t pmt_pn      = 0x01;
    uint8_t  pmt_ver_    = 0;
    uint16_t pcr_id_     = 0x100;//256
    uint16_t pminfo_len_ = 0;
    
    uint16_t video_stream_type_ = STREAM_TYPE_VIDEO_H264;
    uint16_t audio_stream_type_ = STREAM_TYPE_AUDIO_AAC;
    uint16_t video_pid_ = 0x100;//256
    uint16_t audio_pid_ = 0x101;//257
    uint8_t video_sid_ = 0;
    uint8_t audio_sid_ = 0;

    int64_t pes_header_size_ = 0;
    uint8_t video_cc_ = 0;
    uint8_t audio_cc_ = 0;
    int64_t last_patpmt_ts_ = -1;
    int64_t patpmt_interval_ = 3000;//3000ms default

private:
    uint8_t pps_[512];
    size_t pps_len_ = 0;
    uint8_t sps_[512];
    size_t sps_len_ = 0;
    uint8_t vps_[512];
    size_t vps_len_ = 0;
    bool is_annexb_ = false;

private:
    uint8_t aac_type_ = 0;
    int sample_rate_  = 0;
    uint8_t channel_  = 0;

private:
    bool video_ready_    = false;
    bool audio_ready_    = false;
    bool ready_          = false;
    bool keyframe_ready_ = false;
    std::queue<MediaPkt::Ptr> wait_queue_;
};

}
}
#endif