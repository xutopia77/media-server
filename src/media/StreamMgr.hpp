#ifndef RTMP_MEDIA_STREAM_HPP
#define RTMP_MEDIA_STREAM_HPP
#include "MediaPkt.hpp"
#include "GopCache.hpp"
#include <stdint.h>
#include <unordered_map>
#include <string>
#include <memory>
#include <vector>
#include <list>
#include <functional>

namespace nsMedia {

class RtmpServerSession;
class RtmpRequest;

class MediaStream {
public:
    using Ptr = std::shared_ptr<MediaStream>;
    std::string m_stream_key; //app/streamname
    bool m_publisher_exist = false;
    GopCache m_cache;
    std::unordered_map<std::string, std::shared_ptr<AvWriterBase>> m_writers; //(session_key, AvWriterBase*)
    // P2-B3: single-source rtc stats of this stream (design doc 5.2). The
    // writer table is authoritative: m_viewers mirrors the attached
    // RtcSinkWriter count, m_subscribe_total accumulates every attach over
    // the stream lifetime. Both are maintained by StreamMgr add_player /
    // remove_player.
    uint32_t m_viewers = 0;
    uint64_t m_subscribe_total = 0;
};

class StreamMgrCallbackI {
public:
    virtual void on_publish(const std::string &app, const std::string &streamname) = 0;
    virtual void on_unpublish(const std::string &app, const std::string &streamname) = 0;
};

// Process-wide stream registry: one MediaStream per "app/stream" key holding
// publisher state, attached player writers and the gop cache. All members and
// methods are static (there is no per-instance state), so callers use
// StreamMgr::xxx() directly.
class StreamMgr {
public:
    //key("app/stream"),
    static std::unordered_map<std::string, MediaStream::Ptr> m_streams;
    static std::vector<StreamMgrCallbackI *> m_cb_vec;
    static std::shared_ptr<AvWriterBase> m_hlsWriter;
    // Global rtmp->rtc bridge writer. It is NOT a per-stream sink: packets of
    // every stream key are forwarded into Room::rtmpStreamIngest(), which
    // keeps one rtc live publisher per key. Any number of concurrent rtmp
    // publishers is fine.
    // @ai:todo 这里就应该叫做m_rtmp2rtcWriter
    static std::shared_ptr<AvWriterBase> m_rtcBridgeWriter;
    static std::function<void(const std::string &key)> m_play_cb;

    static bool get_app_streamname(const std::string &stream_key, std::string &app, std::string &streamname);
    static int add_player(std::shared_ptr<AvWriterBase> writer_p);
    static void remove_player(std::string _id);
    static MediaStream::Ptr add_publisher(const std::string &stream_key);
    static bool has_publisher(const std::string &stream_key);
    static void remove_publisher(const std::string &stream_key);
    static int writer_media_packet(MediaPkt::Ptr pkt_ptr);

    static void set_hls_writer(std::shared_ptr<AvWriterBase> writer);
    static void set_rtc_writer(std::shared_ptr<AvWriterBase> writer);
    static void set_play_callback(std::function<void(const std::string &key)> cb);
    static std::function<void(const std::string &key)> get_play_callback();
    static void add_stream_callback(StreamMgrCallbackI *cb) { m_cb_vec.push_back(cb); }
};
}
#endif
