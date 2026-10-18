
#ifndef Fileplay_H
#define Fileplay_H
#include "EnvironmentBase.h"
#include "FileDemux.h"
#include "Timer.hpp"
#include "MediaPkt.hpp"
#include <cstdint>
#include <ctime>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
namespace nsMedia {
class FileSourceCbkI{
    private:
    public:
        virtual ~FileSourceCbkI(){};
        virtual void handle_media_pkt(MediaPkt::Ptr _pkt) = 0;
};

class FileSource {
private:
    EnvironmentBase* m_env;
    std::shared_ptr<uv::Timer> m_timer;
    std::shared_ptr<FileDemuxFf> m_demuxer;
    FileSourceCbkI* m_cbk = nullptr;
    int64_t m_last_dts = 0;
    int64_t m_first_dts = -1;
    int64_t m_start_time_ms = -1;
    int64_t m_end_time_ms = 0;
    int64_t fetch_frame();
    void on_timer(uv::Timer* _timer);
public:
    std::string m_filename;
    // app/streamname of the published key ("app/stream"); callers must set
    // them before start(), the defaults are empty on purpose
    std::string m_app;
    std::string m_streamname;
    // set by the owner: fired once when the source terminates by itself
    // (file EOF or demux error). The callback may destroy this FileSource,
    // so it must be the last thing the callback does.
    std::function<void()> m_eof_cb;
public:
    using Ptr = std::shared_ptr<FileSource>;
    bool m_b_runing=false;
    int get_cost(){
        return (m_end_time_ms - m_start_time_ms)/1000;
    }
    // fetch frame real time
    FileSource(EnvironmentBase* _env, FileSourceCbkI* _cbk = nullptr);
    // fetch frame directly
    FileSource(FileSourceCbkI* _cbk = nullptr);
    bool start();
    bool close();
};

class Fileplay : public FileSourceCbkI {
private:
    EnvironmentBase *m_env = nullptr;
    FileSource::Ptr m_file_src;
    std::string m_stream_key;
    // RAW -> FLV ingestion conversion state: FileDemuxFf emits annex-b h264
    // (one NALU per packet, with start code) and ADTS aac, while rtmp/httpflv
    // consumers need FLV tag bodies. SPS/PPS are cached here and packed into
    // an AVCDecoderConfigurationRecord seq hdr tag before the first slice.
    std::vector<uint8_t> m_sps;
    std::vector<uint8_t> m_pps;
    bool m_v_cfg_sent = false;
    bool m_a_hdr_sent = false;
    MediaPkt::Ptr make_seq_hdr_pkt(MediaPkt::Ptr _tpl);
    MediaPkt::Ptr raw_video_to_flv(MediaPkt::Ptr _pkt);
    MediaPkt::Ptr raw_audio_to_flv(MediaPkt::Ptr _pkt);
    void on_source_eof();
    virtual void handle_media_pkt(MediaPkt::Ptr _pkt) override;
public:
    using Ptr = std::shared_ptr<Fileplay>;
    Fileplay(EnvironmentBase *_env) { m_env = _env; }
    ~Fileplay(){};
    bool start();
    bool stop();
    bool m_exit = false;
    // publish key is "app/streamname"; filename is the local media file
    bool start_play(const std::string &app, const std::string &streamname, const std::string &filename);
    // set by FileplayMgr: called when the play ends by itself (EOF/error);
    // the callback may destroy this Fileplay, keep it last in on_source_eof
    std::function<void(const std::string &key)> m_on_stopped_cb;
};

// Registry of active on-demand file plays. The map key is "app/streamname"
// where streamname is a media file name under ./data/in (e.g.
// "2001/test_file.mp4"), so one file is played at most once at a time and
// concurrent pulls of the same key reuse the running play. The whole server
// runs on a single uv loop thread, so no locking is needed.
class FileplayMgr {
public:
    // true when the stream name looks like a media file (has a known media
    // extension); such keys are owned by the fileplay domain
    static bool is_media_stream_name(const std::string &streamname) {
        auto pos = streamname.rfind('.');
        if (pos == std::string::npos || pos == 0) {
            return false;
        }
        std::string ext = streamname.substr(pos + 1);
        for (auto &c : ext) {
            c = (char)tolower((unsigned char)c);
        }
        return ext == "mp4" || ext == "flv" || ext == "mkv" || ext == "ts";
    }
    explicit FileplayMgr(EnvironmentBase *_env) { m_env = _env; }
    // start (or reuse the running) play of app/streamname from filename;
    // returns false only on start failure
    bool start(const std::string &app, const std::string &streamname, const std::string &filename);
    void stop(const std::string &key);
    void stop_all();
    bool has(const std::string &key) const { return m_plays.count(key) != 0; }

private:
    EnvironmentBase *m_env = nullptr;
    std::map<std::string, Fileplay::Ptr> m_plays;
};
}
#endif
