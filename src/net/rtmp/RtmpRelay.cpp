#include "RtmpRelay.hpp"
#include "utils/logger.hpp"
#include "StreamMgr.hpp"
#include <vector>
namespace nsMedia {
namespace nsRtmp {

RtmpRelay::RtmpRelay(const std::string& host, const std::string& key, EnvironmentBase* _env):host_(host)
    , key_(key)
{
    client_ptr_ = std::make_shared<RtmpClientSession>(_env, this);
    alive_cnt_ = 0;
    LOG_I("rtmp relay construct host:%s, key:%s", host_.c_str(), key_.c_str());
}

RtmpRelay::~RtmpRelay() {
    LOG_I("rtmp relay destruct host:%s, key:%s", host_.c_str(), key_.c_str());
    client_ptr_ = nullptr;
    // the relay acted as the local publisher of this stream: release the
    // publisher state so attached players are closed and the stream entry
    // can be removed (a later play request starts a new relay)
    // NB: nsRtmp forward-declares StreamMgr (RtmpClientSession.hpp),
    // so the outer-namespace qualified name is required here
    nsMedia::StreamMgr::remove_publisher(key_);
}

void RtmpRelay::on_message(int ret_code, MediaPkt::Ptr pkt_ptr) {
    if (ret_code != 0) {
        LOG_E("rtmp receive callback error:%d", ret_code);
        return;
    }

    if (pkt_ptr->av_type_ == MEDIA_METADATA_TYPE) {
        LOG_I("discard av type is metadata, key:%s", key_.c_str());
        return;
    }
    if (pkt_ptr->codec_type_ == MEDIA_CODEC_UNKOWN) {
        LOG_I("discard codec type is unkown, key:%s", key_.c_str());
        return;
    }
    // inject the origin stream into the local stream manager, which routes
    // it to the players waiting on this key (and fills the gop cache)
    int ret = nsMedia::StreamMgr::writer_media_packet(pkt_ptr);
    if (ret > 0) {
        alive_cnt_ = 0;
    }
    return;
}

void RtmpRelay::on_close(int ret_code) {
    LOG_I("rtmp play on close:%d", ret_code);
    alive_cnt_ = 4;
    client_ptr_ = nullptr;
}


bool RtmpRelay::is_alive() {
    if (alive_cnt_ > 3) {
        return false;
    }
    alive_cnt_++;
    return true;
}

void RtmpRelay::start() {
    std::string url = "rtmp://";

    url += host_;
    url += "/";
    url += key_;

    LOG_I("rtmp relay start url:%s", url.c_str());
    client_ptr_->start(url, false);

    return;
}

RtmpRelayMgr::RtmpRelayMgr(EnvironmentBase* _env):TimerInterface(_env, 5000)
                                                                            , m_env(_env)
{
    start_timer();
}

RtmpRelayMgr::~RtmpRelayMgr()
{
    stop_timer();
}

int RtmpRelayMgr::add_new_relay(const std::string& host, const std::string& key) {
    auto iter = relay_map_.find(key);
    if (iter != relay_map_.end()) {
        LOG_I("rtmp key(%s) has been in relay list", key.c_str());
        return -1;
    }

    auto relay_ptr = std::make_shared<RtmpRelay>(host, key, m_env);
    relay_ptr->start();

    relay_map_[key] = relay_ptr;

    return 0;
}

void RtmpRelayMgr::on_timer() {
    std::vector<std::string> rm_keys;

    for(auto& item : relay_map_) {
        auto relay_ptr = item.second;
        if (!relay_ptr->is_alive()) {
            rm_keys.push_back(item.first);
        }
    }

    for(auto key : rm_keys) {
        LOG_I("remove rtmp relay(%s)", key.c_str());
        relay_map_.erase(key);
    }
}
}}