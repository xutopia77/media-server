#include "WsSrv.hpp"
#include "StreamMgr.hpp"
#include "stringex.hpp"
#include "timeex.hpp"

#include <vector>

namespace nsMedia {

WsSrv::WsSrv(EnvironmentBase* env, uint16_t port) : TimerInterface(env, 5000), m_env(env) {
    m_tcp_srv = std::make_shared<TcpSrv>(env, port,
        std::bind(&WsSrv::on_accept, this, std::placeholders::_1));
    m_tcp_srv->set_close_callback(std::bind(&WsSrv::on_conn_close, this, std::placeholders::_1));
    start_timer();
    LOG_I("websocket flv server is starting, port:%d", port);
}

WsSrv::~WsSrv() {
}

bool WsSrv::stop() {
    stop_timer();
    m_tcp_srv->stop();
    return true;
}

void WsSrv::on_accept(std::weak_ptr<uv::TcpCon> conn_ptr) {
    auto conn = conn_ptr.lock();
    if (!conn) {
        return;
    }
    std::string key = conn->Name();
    LOG_I("websocket accept key:%s", key.c_str());
    auto session_ptr = std::make_shared<WsSession>(conn_ptr, key, m_env, this);
    m_session_map.insert(std::make_pair(key, session_ptr));
}

void WsSrv::on_conn_close(std::weak_ptr<uv::TcpCon> conn_ptr) {
    auto conn = conn_ptr.lock();
    if (!conn) {
        return;
    }
    std::string key = conn->Name();
    LOG_I("websocket close key:%s", key.c_str());
    m_session_map.erase(key);
    // drop the writer(s) bound to this connection, if any
    for (auto iter = m_wr_map.begin(); iter != m_wr_map.end();) {
        if (iter->second && iter->second->get_session_key() == key) {
            StreamMgr::remove_player(iter->first);
            iter = m_wr_map.erase(iter);
        } else {
            iter++;
        }
    }
}

void WsSrv::on_ws_request(WsSession* session_ptr, const std::string& uri) {
    std::string app;
    std::string stream;
    if (!parse_flv_uri(uri, app, stream)) {
        LOG_W("websocket flv request url invalid:%s", uri.c_str());
        session_ptr->close();
        return;
    }
    std::string key = app + "/" + stream;
    LOG_I("websocket flv request key:%s", key.c_str());

    auto writer_ptr = std::make_shared<WsFlvWriter>(key, session_ptr->shared_from_this());
    writer_ptr->m_on_close_cbk = std::bind(&WsSrv::on_wr_close, this, std::placeholders::_1);
    m_wr_map.insert(std::make_pair(writer_ptr->get_writerid(), writer_ptr));
    StreamMgr::add_player(writer_ptr);
}

void WsSrv::on_wr_close(std::string writer_id) {
    LOG_I("ws flv wr close id=%s", writer_id.c_str());
    m_wr_map.erase(writer_id);
    StreamMgr::remove_player(writer_id);
}

void WsSrv::on_timer() {
    on_check_alive();
}

void WsSrv::on_check_alive() {
    // prune sessions without pong for a while (covers raw probes too)
    int64_t now_ms = now_millisec();
    std::vector<WsSession::Ptr> timeout_vec;
    for (auto& item : m_session_map) {
        if (now_ms - item.second->last_recv_pong_ms() > 15 * 1000) {
            timeout_vec.push_back(item.second);
        }
    }
    for (auto& item : timeout_vec) {
        LOG_I("websocket ping/pong timeout, close ws session:%s", item->get_session_key().c_str());
        item->close();
    }

    // prune writers whose session is gone or starved of packets
    std::vector<std::string> dead_wr_vec;
    for (auto& item : m_wr_map) {
        if (!item.second->is_alive() || !item.second->is_conn_alive()) {
            dead_wr_vec.push_back(item.first);
        }
    }
    for (auto& writer_id : dead_wr_vec) {
        LOG_I("remove ws flv writer id:%s", writer_id.c_str());
        m_wr_map.erase(writer_id);
        StreamMgr::remove_player(writer_id);
    }
}

bool WsSrv::parse_flv_uri(const std::string& uri, std::string& app, std::string& stream) {
    std::string path = uri;
    auto q_pos = path.find('?');
    if (q_pos != std::string::npos) {
        path = path.substr(0, q_pos);
    }

    std::vector<std::string> url_field;
    string_split(path, "/", url_field);
    // string_split keeps the leading empty field of a "/x/y" path
    if (url_field.size() == 4 && url_field[1] == "flv_real") {
        app = url_field[2];
        stream = url_field[3];
    } else if (url_field.size() == 3 && !url_field[1].empty()) {
        app = url_field[1];
        stream = url_field[2];
    } else if (url_field.size() == 2 && !url_field[0].empty()) {
        app = url_field[0];
        stream = url_field[1];
    } else {
        return false;
    }

    if (app.empty() || stream.empty()) {
        return false;
    }
    auto flv_pos = stream.find(".flv");
    if (flv_pos != std::string::npos && flv_pos + 4 == stream.size()) {
        stream = stream.substr(0, flv_pos);
    }
    return true;
}
}
