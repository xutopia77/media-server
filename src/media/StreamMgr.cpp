#include "StreamMgr.hpp"
#include "MediaPkt.hpp"
#include "logger.hpp"
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace nsMedia {

// static member definitions (all zero-initialized)
std::unordered_map<std::string, MediaStream::Ptr> StreamMgr::m_streams;
std::vector<StreamMgrCallbackI *> StreamMgr::m_cb_vec;
std::shared_ptr<AvWriterBase> StreamMgr::m_hlsWriter;
std::shared_ptr<AvWriterBase> StreamMgr::m_rtcBridgeWriter;
std::function<void(const std::string &key)> StreamMgr::m_play_cb;

bool StreamMgr::get_app_streamname(const std::string &stream_key, std::string &app, std::string &streamname) {
    size_t pos = stream_key.find("/");
    if (pos == stream_key.npos) {
        return false;
    }
    app = stream_key.substr(0, pos);
    streamname = stream_key.substr(pos + 1);
    return true;
}

int StreamMgr::add_player(std::shared_ptr<AvWriterBase> writer_p) {
    std::string key_str = writer_p->get_key();
    std::string writerid = writer_p->get_writerid();
    const bool rtc_sink = writer_p->is_rtc_sink();

    auto iter = m_streams.find(key_str);
    if (iter == m_streams.end()) {
        auto new_stream_ptr = std::make_shared<MediaStream>();

        new_stream_ptr->m_writers.insert(std::make_pair(writerid, writer_p));
        if (rtc_sink) {
            new_stream_ptr->m_viewers++;
            new_stream_ptr->m_subscribe_total++;
        }
        m_streams.insert(std::make_pair(key_str, new_stream_ptr));

        LOG_I("add player request:%s(%s) in new writer list", key_str.c_str(), writerid.c_str());

        if (m_play_cb) {
            m_play_cb(key_str);
        }
        return 1;
    }

    LOG_I("add player request:%s, stream_p:%p",
        key_str.c_str(), (void*)iter->second.get());
    iter->second->m_writers.insert(std::make_pair(writerid, writer_p));
    if (rtc_sink) {
        iter->second->m_viewers++;
        iter->second->m_subscribe_total++;
        LOG_I("rtc sink attached stream:%s, viewers:%u, subscribe total:%lu",
            key_str.c_str(), iter->second->m_viewers,
            (unsigned long)iter->second->m_subscribe_total);
    }
    return iter->second->m_writers.size();
}

void StreamMgr::remove_player(std::string _id) {
    for (auto &s_iter_x : m_streams) {
        auto &wr_map = s_iter_x.second->m_writers;
        auto wr_iter = wr_map.find(_id);
        if (wr_iter == wr_map.end()) {
            continue;
        }

        const bool rtc_sink = wr_iter->second->is_rtc_sink();
        wr_map.erase(wr_iter);
        if (rtc_sink && s_iter_x.second->m_viewers > 0) {
            s_iter_x.second->m_viewers--;
            LOG_I("rtc sink detached stream:%s, viewers:%u",
                s_iter_x.first.c_str(), s_iter_x.second->m_viewers);
        }
        LOG_I("remove player id:%s in stream:%s", _id.c_str(),
                s_iter_x.first.c_str());
        if (wr_map.empty() && !s_iter_x.second->m_publisher_exist) {
            // no publisher and no player left, delete the stream
            LOG_I("delete stream %s for the publisher and players are empty.",
                    s_iter_x.first.c_str());
            m_streams.erase(s_iter_x.first);
        }
        return;
    }

    LOG_W(" rm wr not find id=%s", _id.c_str());
}

MediaStream::Ptr StreamMgr::add_publisher(const std::string& stream_key) {
    MediaStream::Ptr ret_stream_ptr;
    auto iter = m_streams.find(stream_key);
    if (iter == m_streams.end()) {
        ret_stream_ptr = std::make_shared<MediaStream>();
        ret_stream_ptr->m_publisher_exist = true;
        ret_stream_ptr->m_stream_key = stream_key;
        LOG_I("add new publisher stream key:%s, stream_p:%p",
            stream_key.c_str(), (void*)ret_stream_ptr.get());
        m_streams.insert(std::make_pair(stream_key, ret_stream_ptr));

        std::string app;
        std::string streamname;
        if (get_app_streamname(stream_key, app, streamname)) {
            for(auto cb : m_cb_vec) {
                cb->on_publish(app, streamname);
            }
        }

        return ret_stream_ptr;
    }
    ret_stream_ptr = iter->second;
    ret_stream_ptr->m_publisher_exist = true;
    return ret_stream_ptr;
}

bool StreamMgr::has_publisher(const std::string& stream_key) {
    auto iter = m_streams.find(stream_key);
    return iter != m_streams.end() && iter->second->m_publisher_exist;
}

void StreamMgr::remove_publisher(const std::string& stream_key) {

    auto iter = m_streams.find(stream_key);
    if (iter == m_streams.end()) {
        LOG_W("There is not publish key:%s", stream_key.c_str());
        return;
    }

    LOG_I("remove publisher in media stream:%s", stream_key.c_str());
    iter->second->m_publisher_exist = false;

    if (!iter->second->m_writers.empty()) {
        // Publisher is gone: actively close every attached player so its
        // connection is torn down instead of hanging until client timeout.
        // Snapshot the writers first because close_writer() reentrantly
        // erases entries from m_writers (and may delete the stream when
        // the close chain empties it).
        std::vector<std::shared_ptr<AvWriterBase>> writers;
        writers.reserve(iter->second->m_writers.size());
        for (auto &item : iter->second->m_writers) {
            writers.push_back(item.second);
        }
        for (auto &writer : writers) {
            LOG_I("close player writer:%s id:%s for publisher removed",
                    writer->get_key().c_str(), writer->get_writerid().c_str());
            writer->close_writer();
        }
        // The close chain normally removes each writer via remove_player();
        // drop the stream entry too if no writer removed itself.
        auto remain = m_streams.find(stream_key);
        if (remain != m_streams.end() && remain->second->m_writers.empty()) {
            m_streams.erase(remain);
        }
    } else {
        LOG_I("delete stream %s for the publisher and players are empty.", stream_key.c_str());
        m_streams.erase(iter);
    }

    std::string app;
    std::string streamname;
    if (get_app_streamname(stream_key, app, streamname)) {
        for(auto cb : m_cb_vec) {
            cb->on_unpublish(app, streamname);
        }
    }
    return;
}


int StreamMgr::writer_media_packet(MediaPkt::Ptr pkt_ptr) {
    if( pkt_ptr->app_.empty() || pkt_ptr->streamname_.empty() ){
        LOG_W("stream no app or name, cant into mng");
        return -1;
    }

    auto stream_ptr = add_publisher(pkt_ptr->key_);
    int player_cnt = 0;

    if (!stream_ptr) {
        LOG_E("fail to get stream key:%s", pkt_ptr->key_.c_str());
        return -1;
    }

    stream_ptr->m_cache.insert_packet(pkt_ptr);
    std::vector<std::shared_ptr<AvWriterBase>> remove_list;

    // Snapshot the writer list before dispatching: write_packet() may
    // reentrantly close a dead writer, whose on_wr_close callback erases
    // from m_writers while this loop is iterating it (iterator
    // invalidation / use-after-free). Iterating a local copy keeps the
    // loop safe; the remove_list pass below does the actual cleanup.
    std::vector<std::shared_ptr<AvWriterBase>> writers;
    writers.reserve(stream_ptr->m_writers.size());
    for (auto &item : stream_ptr->m_writers) {
        writers.push_back(item.second);
    }

    for (auto &writer : writers) {
        if (!writer->is_inited()) {
            writer->set_init_flag(true);
            if (stream_ptr->m_cache.writer_gop(writer.get()) < 0) {
                remove_list.push_back(writer);
            } else {
                player_cnt++;
            }
        } else {
            if (writer->write_packet(pkt_ptr) < 0) {
                std::string key_str = writer->get_key();
                std::string writerid = writer->get_writerid();
                LOG_W("writer send packet error, key:%s, id:%s",
                        key_str.c_str(), writerid.c_str());
                remove_list.push_back(writer);
            } else {
                player_cnt++;
            }
        }
    }

    if (m_rtcBridgeWriter) {
        auto new_pkt_ptr = pkt_ptr->copy();
        m_rtcBridgeWriter->write_packet(new_pkt_ptr);
    }

    if (m_hlsWriter) {
        auto new_pkt_ptr = pkt_ptr->copy();
        m_hlsWriter->write_packet(new_pkt_ptr);
    }

    for (auto write_p : remove_list) {
        remove_player(write_p->get_writerid());
    }

    return player_cnt;
}

void StreamMgr::set_hls_writer(std::shared_ptr<AvWriterBase> writer) {
    m_hlsWriter = writer;
}
void StreamMgr::set_rtc_writer(std::shared_ptr<AvWriterBase> writer) {
    m_rtcBridgeWriter = writer;
}
std::function<void(const std::string &key)> StreamMgr::get_play_callback() {
    return m_play_cb;
}
void StreamMgr::set_play_callback(std::function<void(const std::string &key)> cb) {
    m_play_cb = cb;
}
}
