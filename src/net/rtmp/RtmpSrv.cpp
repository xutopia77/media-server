#include "RtmpSrv.hpp"
#include "TimerInterf.hpp"
namespace nsMedia {
namespace nsRtmp {

bool RtmpSrv::stop(){
    stop_timer();
    server_->stop();
    return true;
}

RtmpSrv::RtmpSrv(EnvironmentBase *_env, uint16_t port) : TimerInterface(_env, 5000) {
    server_ = std::make_shared<TcpSrv>(_env, port,
        std::bind(&RtmpSrv::on_accept, this, std::placeholders::_1));
    server_->set_close_callback(std::bind(&RtmpSrv::on_conn_close, this, std::placeholders::_1));
    start_timer();
    LOG_I("rtmp server is starting, port:%d", port);
}

RtmpSrv::RtmpSrv(EnvironmentBase *_env, uint16_t port, RtmpServerAcceptCallback accept_cb)
    : TimerInterface(_env, 5000) {
    server_ = std::make_shared<TcpSrv>(_env, port, std::move(accept_cb));
    server_->set_close_callback(std::bind(&RtmpSrv::on_conn_close, this, std::placeholders::_1));
    start_timer();
    LOG_I("rtmp server is starting, port:%d", port);
}

RtmpSrv::~RtmpSrv() {
}

void RtmpSrv::on_close(std::string session_key) {
    const auto iter = session_ptr_map_.find(session_key);
    if (iter != session_ptr_map_.end()) {
        LOG_I("tcp close key:%s", session_key.c_str());
        session_ptr_map_.erase(iter);
    }
}

void RtmpSrv::on_accept(std::weak_ptr<uv::TcpCon> _conn) {
        auto conn = _conn.lock();
        if (!conn) {
            return;
        }
        std::string key = conn->Name();
        if (session_ptr_map_.count(key) > 0) {
            LOG_W("tcp accept but session key exists, reject:%s", key.c_str());
            conn->close(nullptr);
            return;
        }
        LOG_I("tcp accept key:%s", key.c_str());
        std::shared_ptr<RtmpServerSession> session_ptr = std::make_shared<RtmpServerSession>(_conn, this, key);
        session_ptr_map_.insert(std::make_pair(key, session_ptr));
}

void RtmpSrv::on_conn_close(std::weak_ptr<uv::TcpCon> _conn) {
    auto conn = _conn.lock();
    if (conn) {
        on_close(conn->Name());
    }
}

void RtmpSrv::on_timer() {
    on_check_alive();
}

void RtmpSrv::on_check_alive() {
    std::vector<std::shared_ptr<RtmpServerSession>> session_vec;

    for (auto item : session_ptr_map_) {
        std::shared_ptr<RtmpServerSession> session_ptr = item.second;
        if (!session_ptr->is_alive()) {
            session_vec.push_back(session_ptr);
        }
    }
    for (auto item : session_vec) {
        item->close();
    }
}}
}
