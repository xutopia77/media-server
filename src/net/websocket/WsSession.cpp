#include "WsSession.hpp"
#include "logger.hpp"
#include "stringex.hpp"
#include "timeex.hpp"

#include <openssl/evp.h>
#include <openssl/sha.h>

#include <cstring>
#include <sstream>
#include <vector>

namespace nsMedia {

namespace {

void str_to_lower(std::string& value) {
    for (auto& ch : value) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = ch - 'A' + 'a';
        }
    }
}

void str_trim(std::string& value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) {
        value.erase(value.begin());
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' || value.back() == '\r')) {
        value.pop_back();
    }
}

} // namespace

WsSession::WsSession(std::weak_ptr<uv::TcpCon> conn_ptr, const std::string& session_key,
                     EnvironmentBase* env, WsSessionCallbackI* callback)
    : TimerInterface(env, 200), m_callback(callback), m_session_key(session_key) {
    m_tcp_session = std::make_shared<TcpSession>(conn_ptr,
        std::bind(&WsSession::on_read, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3),
        std::bind(&WsSession::on_write, this, std::placeholders::_1, std::placeholders::_2));
    m_is_connected = true;
    m_last_recv_pong_ms = now_millisec();
    start_timer();
}

WsSession::~WsSession() {
    close();
}

void WsSession::close() {
    if (m_closed_flag) {
        return;
    }
    m_closed_flag = true;
    m_is_connected = false;
    stop_timer();
    if (m_tcp_session) {
        m_tcp_session->close();
    }
}

void WsSession::on_timer() {
    if (!m_is_connected || !m_ws_ready) {
        return;
    }
    int64_t now_ms = now_millisec();

    if (now_ms - m_last_send_ping_ms > 2000) {
        m_last_send_ping_ms = now_ms;
        send_ping_frame(now_ms);
    }
}

void WsSession::on_write(int ret_code, size_t sent_size) {
    (void)sent_size;
    if (ret_code < 0) {
        m_is_connected = false;
        LOG_I("websocket session write return:%d, key:%s", ret_code, m_session_key.c_str());
    }
}

void WsSession::on_read(int ret_code, const char* data, size_t data_size) {
    if (ret_code < 0) {
        m_is_connected = false;
        LOG_I("websocket session read return:%d, key:%s", ret_code, m_session_key.c_str());
        return;
    }

    if (!m_ws_ready) {
        m_http_recv_buffer.append_data(data, data_size);
        int ret = on_handle_http_request();
        if (ret == 1) {
            return;
        } else if (ret == 0) {
            m_http_recv_buffer.reset();
            send_http_response();
            m_ws_ready = true;
            if (m_callback) {
                m_callback->on_ws_request(this, m_path);
            }
        } else {
            send_error_response();
            close();
        }
        return;
    }

    m_ws_recv_buffer.append_data(data, data_size);
    handle_frame(m_ws_recv_buffer);
}

void WsSession::send_http_response() {
    std::stringstream ss;

    ss << "HTTP/1.1 101 Switching Protocols" << "\r\n";
    ss << "Upgrade: websocket" << "\r\n";
    ss << "Connection: Upgrade" << "\r\n";
    ss << "Sec-WebSocket-Accept: " << gen_accept_key() << "\r\n";
    ss << "\r\n";

    LOG_I("websocket session send upgrade response, key:%s, path:%s", m_session_key.c_str(), m_path.c_str());
    m_tcp_session->async_write(ss.str().c_str(), ss.str().length());
}

void WsSession::send_error_response() {
    std::string resp_msg = "HTTP/1.1 400 Bad Request\r\n\r\n";

    LOG_W("websocket session send error response, key:%s", m_session_key.c_str());
    m_tcp_session->async_write(resp_msg.c_str(), resp_msg.length());
}

int WsSession::on_handle_http_request() {
    std::string content(m_http_recv_buffer.data(), m_http_recv_buffer.data_len());

    size_t pos = content.find("\r\n\r\n");
    if (pos == std::string::npos) {
        return 1;
    }
    content = content.substr(0, pos);
    m_http_request_ready = true;

    std::vector<std::string> lines;
    string_split(content, "\r\n", lines);
    if (lines.empty()) {
        LOG_E("websocket http header error, key:%s", m_session_key.c_str());
        return -1;
    }

    std::vector<std::string> http_items;
    string_split(lines[0], " ", http_items);
    if (http_items.size() != 3) {
        LOG_E("websocket http request line error:%s", lines[0].c_str());
        return -1;
    }
    m_method = http_items[0];
    m_path = http_items[1];
    str_to_lower(m_method);
    if (m_method != "get") {
        LOG_E("websocket http method not GET:%s", http_items[0].c_str());
        return -1;
    }

    for (size_t i = 1; i < lines.size(); i++) {
        size_t colon = lines[i].find(':');
        if (colon == std::string::npos) {
            continue;
        }
        std::string key = lines[i].substr(0, colon);
        std::string value = lines[i].substr(colon + 1);
        str_to_lower(key);
        str_trim(value);
        m_headers[key] = value;
    }

    // token header values are case-insensitive per RFC 6455 section 4.2.1
    auto connection_iter = m_headers.find("connection");
    if (connection_iter == m_headers.end()) {
        LOG_E("websocket http header error: connection is not exist");
        return -1;
    }
    std::string connection_value = connection_iter->second;
    str_to_lower(connection_value);
    if (connection_value.find("upgrade") == std::string::npos) {
        LOG_E("websocket http header error: connection is not upgrade");
        return -1;
    }

    auto upgrade_iter = m_headers.find("upgrade");
    if (upgrade_iter == m_headers.end()) {
        LOG_E("websocket http header error: upgrade is not exist");
        return -1;
    }
    std::string upgrade_value = upgrade_iter->second;
    str_to_lower(upgrade_value);
    if (upgrade_value.find("websocket") == std::string::npos) {
        LOG_E("websocket http header error: upgrade is not websocket");
        return -1;
    }

    auto key_iter = m_headers.find("sec-websocket-key");
    if (key_iter == m_headers.end() || key_iter->second.empty()) {
        LOG_E("websocket http header error: sec-websocket-key not exist");
        return -1;
    }
    m_sec_ws_key = key_iter->second;

    // drop the query part, keep the plain path for the server layer
    size_t q_pos = m_path.find('?');
    if (q_pos != std::string::npos) {
        m_path = m_path.substr(0, q_pos);
    }
    return 0;
}

std::string WsSession::gen_accept_key() {
    static const char* WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    std::string sec_key = m_sec_ws_key + WS_GUID;

    unsigned char sha1_hash[SHA_DIGEST_LENGTH] = {0};
    SHA1((const unsigned char*)sec_key.data(), sec_key.size(), sha1_hash);

    char b64_buf[64] = {0};
    int b64_len = EVP_EncodeBlock((unsigned char*)b64_buf, sha1_hash, SHA_DIGEST_LENGTH);
    return std::string(b64_buf, b64_len);
}

void WsSession::handle_ws_data(uint8_t* data, size_t len, int op_code) {
    // ws-flv pull is one way (server to client), ignore client payload
    (void)data;
    (void)len;
    (void)op_code;
}

void WsSession::send_ws_frame(const uint8_t* data, size_t len, uint8_t op_code) {
    if (m_closed_flag || !m_tcp_session) {
        return;
    }
    uint8_t header_start[WS_MAX_HEADER_LEN];
    size_t header_len = 2;

    memset(header_start, 0, sizeof(header_start));
    WS_PACKET_HEADER* ws_header = (WS_PACKET_HEADER*)header_start;
    ws_header->fin = 1;
    ws_header->opcode = op_code;

    if (len >= 126) {
        if (len > UINT16_MAX) {
            ws_header->payload_len = 127;
            header_start[2] = (uint8_t)((len >> 56) & 0xFF);
            header_start[3] = (uint8_t)((len >> 48) & 0xFF);
            header_start[4] = (uint8_t)((len >> 40) & 0xFF);
            header_start[5] = (uint8_t)((len >> 32) & 0xFF);
            header_start[6] = (uint8_t)((len >> 24) & 0xFF);
            header_start[7] = (uint8_t)((len >> 16) & 0xFF);
            header_start[8] = (uint8_t)((len >> 8) & 0xFF);
            header_start[9] = (uint8_t)((len >> 0) & 0xFF);
            header_len = WS_MAX_HEADER_LEN;
        } else {
            ws_header->payload_len = 126;
            header_start[2] = (uint8_t)((len >> 8) & 0xFF);
            header_start[3] = (uint8_t)(len & 0xFF);
            header_len = 4;
        }
    } else {
        ws_header->payload_len = (uint8_t)len;
    }
    // server-to-client frames are never masked (RFC 6455 section 5.1)
    m_tcp_session->async_write((char*)header_start, header_len);
    m_tcp_session->async_write((const char*)data, len);
}

void WsSession::handle_ws_close(uint8_t* data, size_t len) {
    if (m_close_flag) {
        return;
    }

    uint16_t code = 1000;
    if (len >= 2) {
        code = (uint16_t)((data[0] << 8) | data[1]);
    }
    send_close(code, "");
    close();
}
}
