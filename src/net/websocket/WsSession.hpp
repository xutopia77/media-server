#ifndef WS_SESSION_HPP
#define WS_SESSION_HPP
#include "DataBuffer.hpp"
#include "TcpSession.hpp"
#include "TimerInterf.hpp"
#include "WsPub.hpp"
#include "WsSessionBase.hpp"

#include <map>
#include <memory>
#include <stdint.h>
#include <string>

namespace nsMedia {

// server side websocket session: standalone tcp + own upgrade handshake,
// then binary/text frames through WsSessionBase
class WsSession : public WsSessionBase, public TimerInterface, public std::enable_shared_from_this<WsSession>
{
public:
    using Ptr = std::shared_ptr<WsSession>;

    WsSession(std::weak_ptr<uv::TcpCon> conn_ptr, const std::string& session_key,
              EnvironmentBase* env, WsSessionCallbackI* callback);
    virtual ~WsSession();

public:
    void close();
    const std::string& get_session_key() { return m_session_key; }
    bool is_ws_ready() { return m_ws_ready; }

protected:
    virtual void on_timer() override;

private:
    void on_read(int ret_code, const char* data, size_t data_size);
    void on_write(int ret_code, size_t sent_size);
    // parse the buffered upgrade request, return 0 when ready to answer,
    // 1 when more data is needed, -1 on a malformed request
    int on_handle_http_request();
    void send_http_response();
    void send_error_response();
    std::string gen_accept_key();
    void handle_ws_data(uint8_t* data, size_t len, int op_code) override;
    void send_ws_frame(const uint8_t* data, size_t len, uint8_t op_code) override;
    void handle_ws_close(uint8_t* data, size_t len) override;

private:
    std::shared_ptr<TcpSession> m_tcp_session;
    WsSessionCallbackI* m_callback = nullptr;
    std::string m_session_key;

private:
    bool m_ws_ready = false;
    bool m_http_request_ready = false;
    bool m_closed_flag = false;
    DataBuffer m_http_recv_buffer;
    DataBuffer m_ws_recv_buffer;

private:
    std::string m_method;
    std::string m_path;
    std::map<std::string, std::string> m_headers;
    std::string m_sec_ws_key;
};
}
#endif
