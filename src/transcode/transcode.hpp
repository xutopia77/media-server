#ifndef TRANSCODE_H
#define TRANSCODE_H

#include "MediaPkt.hpp"
#include "TranscodePub.hpp"
#include "decode.hpp"
#include "encode.hpp"
#include <memory>
#include <queue>
#include <thread>
#include <mutex>
namespace nsMedia { namespace nsTranscode {

class Transcode : public DecodeCallback, public EncodeCallback {
    class RtpPacketInfo {
    public:
        AVPacket *pkt = nullptr;
        MEDIA_CODEC_TYPE codec_type = MEDIA_CODEC_UNKOWN;
    };

public:
    Transcode();
    virtual ~Transcode();

public:
    void set_output_audio_fmt(const std::string &fmt) { output_audio_fmt_ = fmt; }
    void set_output_audio_samplerate(int samplerate) { audio_samplerate_ = samplerate; }
    void set_output_format(MEDIA_FORMAT_TYPE format) { output_format_ = format; }
    void set_video_bitrate(int bitrate) { video_bitrate_ = bitrate; }
    void set_audio_bitrate(int bitrate) { audio_bitrate_ = bitrate; }
    void start();
    void stop();
    int send_transcode(MediaPkt::Ptr pkt_ptr, int pos = 0);
    MediaPkt::Ptr recv_transcode();

private:
    virtual void on_avframe_callback(int stream_index, AVFrame *frame) override;

private:
    virtual void on_avpacket_callback(AVPacket *pkt, MEDIA_CODEC_TYPE codec_type, uint8_t *extra_data,
                                      size_t extra_data_size) override;

private:
    AVPacket *get_avpacket(MediaPkt::Ptr pkt_ptr, int pos = 0);
    MediaPkt::Ptr get_media_packet(AVPacket *pkt, MEDIA_CODEC_TYPE codec_type);

private:
    void insert_send_queue(RtpPacketInfo info);
    AVPacket *get_send_queue(MEDIA_CODEC_TYPE &codec_type);
    void on_work();
    void insert_recv_queue(MediaPkt::Ptr pkt_ptr);
    MediaPkt::Ptr get_recv_queue();
    void clear();

private:
    bool run_ = false;
    MEDIA_FORMAT_TYPE output_format_ = MEDIA_FORMAT_RAW;
    std::string output_audio_fmt_;
    int audio_samplerate_ = 48000;
    int video_bitrate_ = 1000; //1000kbps
    int audio_bitrate_ = 64;   //64kbps
    std::shared_ptr<std::thread> thread_ptr_;
    std::mutex send_mutex_;
    std::mutex recv_mutex_;
    std::queue<RtpPacketInfo> send_queue_;
    std::queue<MediaPkt::Ptr> recv_queue_;

private:
    DecodeOper *dec_ = nullptr;
    EncodeBase *venc_ = nullptr;
    EncodeBase *aenc_ = nullptr;
    bool first_audio_ = true;
    bool first_video_ = true;
};
}} // namespace nsMedia::nsTranscode
#endif
