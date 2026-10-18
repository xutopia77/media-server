
#include "Fileplay.h"
#include "FileDemux.h"
#include "Timer.hpp"
#include "timeex.hpp"
#include "logger.hpp"
#include "StreamMgr.hpp"
#include "Dvr.h"
#include "Aac.h"
#include "ByteStream.hpp"
#include "FlvPub.hpp"
#include "H264Header.hpp"

#include <cstdint>
#include <ctime>
#include <memory>

#ifndef WIN32
#include <unistd.h>
#endif

namespace nsMedia {
using namespace std;

// 0 not find frame, -1 err, -2 eof
int64_t FileSource::fetch_frame() {
    int64_t dts = 0;
    if (m_start_time_ms == -1) {
        m_start_time_ms = now_millisec();
    }
    auto re = m_demuxer->get_frame();
    if (re != FileDemuxFf::Status::Ok) {
        m_end_time_ms = now_millisec();
        if (re == FileDemuxFf::Status::Eof) {
            LOG_W("get file frame eof, stop, cost=%d sec", get_cost());
            return -2;
        }
        else {
            LOG_W("get file frame err");
        }
        return -1;
    }
    for (auto &f : m_demuxer->m_cur_pkt_vec) {
        dts = f->dts_;
        f->app_ = m_app;
        f->streamname_ = m_streamname;
        f->key_ = m_app + "/" + m_streamname;
        if (m_cbk) {
            LOG_T("file source fetch pkt %s\n", f->dump().c_str());
            m_cbk->handle_media_pkt(f);
        }
    }
    return dts;
}

void FileSource::on_timer(uv::Timer *_timer) {
    int64_t dts = 0;
RE_GET:
    dts = fetch_frame();
    if (dts < 0) {
        LOG_I("not fetch frame %d close timer", dts);
        m_timer->close(nullptr);
        if (m_eof_cb) {
            // Terminal end (eof or demux error): let the owner clean up. The
            // callback may destroy this FileSource (uv::Timer handles
            // destruction while a close is pending), so it must be the last
            // statement touching this object.
            auto cb = m_eof_cb;
            m_eof_cb = nullptr;
            cb();
        }
        return;
    }
    if (m_first_dts == -1) {
        m_first_dts = dts;
    }
    auto cur_ms = now_millisec();

    auto already_subt = dts - m_first_dts;
    auto cur_subt = cur_ms - m_start_time_ms;

    auto subt = cur_subt - already_subt;
    m_last_dts = dts;
    if (subt > -5) {
        goto RE_GET;
    }
    return;
}

bool FileSource::start() {
    m_b_runing = true;
    m_demuxer = make_shared<FileDemuxFf>();

    m_demuxer->m_isBitrateCtrl = true;
    m_demuxer->m_filename = m_filename;
    // m_demuxer->m_pkt_out_cbk = m_pkt_out_cbk;

    if (m_timer) {
        m_timer->start();
    }
    else {
        auto dts = -1;
        do {
            dts = fetch_frame();
        } while (dts >= 0);
        LOG_I("fetch frame over, cost %d sec,%d", get_cost(), dts);
    }

    return true;
}

bool FileSource::close() {
    if (m_timer) {
        m_timer->close(nullptr);
    }
    m_b_runing = false;
    return true;
}

FileSource::FileSource(FileSourceCbkI *_cbk) {
    m_cbk = _cbk;
    m_timer = nullptr;
}

FileSource::FileSource(EnvironmentBase *_env, FileSourceCbkI *_cbk) {
    m_env = _env;
    m_cbk = _cbk;
    if (m_env) {
        m_timer = make_shared<uv::Timer>(m_env->getCtx(), 0, 18, [&](uv::Timer *_timer) {
            this->on_timer(_timer);
        });
    }
}

// ---- RAW -> FLV ingestion conversion ----
// FileDemuxFf emits MEDIA_FORMAT_RAW packets (annex-b h264, one NALU per
// packet with start code; ADTS aac), but rtmp/httpflv consumers require
// MEDIA_FORMAT_FLV tag bodies ([0x17|0x27][..][avcc] / [0xAF][..][aac]).
// Convert once here so every consumer domain sees the same FLV layout.

MediaPkt::Ptr Fileplay::make_seq_hdr_pkt(MediaPkt::Ptr _tpl) {
    AVCDecoderConfigurationRecord avc_cfg;
    avc_cfg.profile = m_sps[1];
    avc_cfg.compatibility = m_sps[2];
    avc_cfg.level = m_sps[3];
    avc_cfg.nalu = 4;
    avc_cfg.sps_lst.push_back(m_sps);
    avc_cfg.pps_lst.push_back(m_pps);
    uint8_t cfg_buf[256] = {0};
    int cfg_len = avc_cfg.gen(cfg_buf, sizeof(cfg_buf));
    if (cfg_len <= 0) {
        LOG_E("fileplay gen avc decoder configuration record fail");
        return nullptr;
    }
    auto out = std::make_shared<MediaPkt>();
    out->copy_properties(_tpl);
    out->fmt_type_ = MEDIA_FORMAT_FLV;
    out->is_seq_hdr_ = true;
    out->is_key_frame_ = true;
    out->dts_ = out->pts_ = 0;
    const uint8_t hdr[5] = {0x17, 0x00, 0x00, 0x00, 0x00}; // key | AVC seq hdr | cts=0
    out->append_data((char *)hdr, sizeof(hdr));
    out->append_data((char *)cfg_buf, cfg_len);
    return out;
}

MediaPkt::Ptr Fileplay::raw_video_to_flv(MediaPkt::Ptr _pkt) {
    const uint8_t *data = (const uint8_t *)_pkt->data();
    size_t len = _pkt->data_len();
    int pos = Nalu_Header_pos(data, len);
    if (pos < 0) {
        LOG_W("fileplay video pkt has no start code, len=%u", len);
        return nullptr;
    }
    const uint8_t *nalu = data + pos;
    size_t nalu_len = len - pos;
    uint8_t nalu_type = nalu[0] & 0x1f;

    if (nalu_type == kSps || nalu_type == kPps) {
        auto &cache = (nalu_type == kSps) ? m_sps : m_pps;
        if (cache.size() != nalu_len || memcmp(cache.data(), nalu, nalu_len) != 0) {
            cache.assign(nalu, nalu + nalu_len);
            m_v_cfg_sent = false; // params changed, regenerate the seq hdr
        }
        return nullptr; // sps/pps travel inside the seq hdr tag
    }
    if (nalu_type != kIdr && nalu_type != kSlice) {
        return nullptr; // drop sei/aud/filler etc.
    }

    if (!m_v_cfg_sent) {
        if (m_sps.empty() || m_pps.empty()) {
            return nullptr; // wait for both sps and pps before any slice
        }
        auto cfg_pkt = make_seq_hdr_pkt(_pkt);
        if (!cfg_pkt) {
            return nullptr;
        }
        StreamMgr::writer_media_packet(cfg_pkt);
        m_v_cfg_sent = true;
    }

    auto out = std::make_shared<MediaPkt>();
    out->copy_properties(_pkt);
    out->fmt_type_ = MEDIA_FORMAT_FLV;
    out->is_key_frame_ = (nalu_type == kIdr);
    int64_t cts = (_pkt->pts_ > _pkt->dts_) ? (_pkt->pts_ - _pkt->dts_) : 0;
    // frame type/codec(1) | avc packet type(1) | cts(3) | nalu len(4)
    uint8_t hdr[9];
    hdr[0] = out->is_key_frame_ ? 0x17 : 0x27; // key/inter | AVC NALU
    hdr[1] = 0x01;
    write_3bytes(hdr + 2, (uint32_t)cts);
    write_4bytes(hdr + 5, (uint32_t)nalu_len);
    out->append_data((char *)hdr, sizeof(hdr));
    out->append_data((const char *)nalu, nalu_len);
    return out;
}

MediaPkt::Ptr Fileplay::raw_audio_to_flv(MediaPkt::Ptr _pkt) {
    AdtsHeader adts;
    if (_pkt->data_len() < 7 || !adts.parse((const uint8_t *)_pkt->data())) {
        LOG_W("fileplay audio pkt has no adts header, len=%u", _pkt->data_len());
        return nullptr;
    }
    size_t hdr_len = adts.protectionAbsent ? 7 : 9;
    if (_pkt->data_len() < hdr_len || adts.aacFrameLength <= hdr_len) {
        return nullptr;
    }
    if (!m_a_hdr_sent) {
        FlvAudioSpecificConfig asc;
        asc.profile = adts.profile;
        asc.sampling_frequency_index = adts.samplingFreqIndex;
        asc.channel_configuration = adts.channelCfg;
        uint8_t asc_buf[8] = {0};
        int asc_len = asc.gen(asc_buf, sizeof(asc_buf));
        if (asc_len <= 0) {
            return nullptr;
        }
        auto cfg_pkt = std::make_shared<MediaPkt>();
        cfg_pkt->copy_properties(_pkt);
        cfg_pkt->fmt_type_ = MEDIA_FORMAT_FLV;
        cfg_pkt->is_seq_hdr_ = true;
        cfg_pkt->dts_ = cfg_pkt->pts_ = 0;
        const uint8_t hdr[2] = {0xAF, 0x00}; // AAC | seq hdr
        cfg_pkt->append_data((char *)hdr, sizeof(hdr));
        cfg_pkt->append_data((char *)asc_buf, asc_len);
        StreamMgr::writer_media_packet(cfg_pkt);
        m_a_hdr_sent = true;
    }

    size_t payload_len = adts.aacFrameLength - hdr_len;
    if (hdr_len + payload_len > _pkt->data_len()) {
        LOG_W("fileplay adts frame length %u exceeds pkt len %u",
              (unsigned)adts.aacFrameLength, _pkt->data_len());
        return nullptr;
    }
    auto out = std::make_shared<MediaPkt>();
    out->copy_properties(_pkt);
    out->fmt_type_ = MEDIA_FORMAT_FLV;
    out->is_seq_hdr_ = false;
    const uint8_t hdr[2] = {0xAF, 0x01}; // AAC | raw data
    out->append_data((char *)hdr, sizeof(hdr));
    out->append_data((const char *)_pkt->data() + hdr_len, payload_len);
    return out;
}

void Fileplay::handle_media_pkt(MediaPkt::Ptr _pkt) {
    // LOG_I("fileplayHandleDat:%s", _pkt->dump().c_str() );
    string typeSTr = _pkt->av_type_ == MEDIA_VIDEO_TYPE ? "video.264" : "audio.aac";
    string filename = "fileplay.process_ffmpeg_" + typeSTr;
    Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), (uint8_t *)_pkt->buffer_ptr_->data(),
                        _pkt->buffer_ptr_->data_len());
    if (_pkt->fmt_type_ != MEDIA_FORMAT_RAW) {
        StreamMgr::writer_media_packet(_pkt);
        return;
    }
    auto out = (_pkt->av_type_ == MEDIA_VIDEO_TYPE) ? raw_video_to_flv(_pkt)
                                                    : raw_audio_to_flv(_pkt);
    if (out) {
        StreamMgr::writer_media_packet(out);
    }
}

bool Fileplay::start() {
    return true;
}

bool Fileplay::stop() {
    if(m_file_src){
        m_file_src->close();
        m_file_src = nullptr;
        // Drop the stream generation as well: keeping the old MediaStream
        // alive would let its stale gop cache (previous-generation dts) be
        // served to new players, regressing rtmp delta timestamps.
        if (!m_stream_key.empty()) {
            StreamMgr::remove_publisher(m_stream_key);
        }
    }
    // reset the RAW -> FLV conversion state for the next start
    m_sps.clear();
    m_pps.clear();
    m_v_cfg_sent = false;
    m_a_hdr_sent = false;
    return true;
}



bool Fileplay::start_play(const std::string &app, const std::string &streamname, const std::string &filename) {
    LOG_I("file start play %s/%s, file:%s", app.c_str(), streamname.c_str(), filename.c_str());
    stop(); // drop the previous source and stream so a restart starts clean
    m_file_src = std::make_shared<FileSource>(m_env, this);
    m_file_src->m_filename = filename;
    m_file_src->m_app = app;
    m_file_src->m_streamname = streamname;
    m_stream_key = m_file_src->m_app + "/" + m_file_src->m_streamname;
    m_file_src->m_eof_cb = std::bind(&Fileplay::on_source_eof, this);
    m_file_src->start();
    return true;
}

// The source terminated by itself (file EOF or demux error): unpublish the
// stream so late players cannot attach to a dead source, and let the
// manager drop this play. After m_on_stopped_cb returns `this` may already
// be freed, so the callback must be the last member access here.
void Fileplay::on_source_eof() {
    stop();
    if (m_on_stopped_cb) {
        auto cb = m_on_stopped_cb;
        m_on_stopped_cb = nullptr;
        cb(m_stream_key);
    }
}

// ---- FileplayMgr ----
bool FileplayMgr::start(const std::string &app, const std::string &streamname, const std::string &filename) {
    std::string key = app + "/" + streamname;
    auto iter = m_plays.find(key);
    if (iter != m_plays.end()) {
        LOG_I("fileplay %s already running, reuse it", key.c_str());
        return true;
    }
    auto play = std::make_shared<Fileplay>(m_env);
    play->m_on_stopped_cb = [this](const std::string &k) {
        m_plays.erase(k);
    };
    m_plays[key] = play;
    if (!play->start_play(app, streamname, filename)) {
        LOG_W("fileplay start fail, key:%s, file:%s", key.c_str(), filename.c_str());
        m_plays.erase(key);
        return false;
    }
    return true;
}

void FileplayMgr::stop(const std::string &key) {
    auto iter = m_plays.find(key);
    if (iter == m_plays.end()) {
        return;
    }
    auto play = iter->second;
    m_plays.erase(iter);
    play->m_on_stopped_cb = nullptr;
    play->stop();
}

void FileplayMgr::stop_all() {
    // copy the entries: stop() -> remove_publisher closes attached players
    // and the eof callback path erases from m_plays
    std::map<std::string, Fileplay::Ptr> plays = m_plays;
    m_plays.clear();
    for (auto &item : plays) {
        item.second->m_on_stopped_cb = nullptr;
        item.second->stop();
    }
}
} // namespace nsMedia
