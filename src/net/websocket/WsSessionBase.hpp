#ifndef WS_SESSION_BASE_HPP
#define WS_SESSION_BASE_HPP
#include "DataBuffer.hpp"
#include "WsFrame.hpp"
#include "WsPub.hpp"

#include <memory>
#include <stdint.h>
#include <string>
#include <vector>

namespace nsMedia {

// common websocket framing logic shared by ws sessions: splits the byte
// stream into frames, answers pings and tracks the pong liveness stamp
class WsSessionBase
{
public:
    WsSessionBase();
    virtual ~WsSessionBase();

public:
    void async_write_text(const std::string& text);
    void async_write_data(const uint8_t* data, size_t len);
    int64_t last_recv_pong_ms() { return m_last_recv_pong_ms; }
    bool is_connected() { return m_is_connected; }
    void set_connected(bool connected) { m_is_connected = connected; }

protected:
    int handle_frame(DataBuffer& data);
    void send_close(uint16_t code, const char* reason);
    void send_ping_frame(int64_t now_ms);

protected:
    virtual void handle_ws_data(uint8_t* data, size_t len, int op_code) = 0;
    virtual void send_ws_frame(const uint8_t* data, size_t len, uint8_t op_code) = 0;
    virtual void handle_ws_close(uint8_t* data, size_t len) = 0;

protected:
    std::unique_ptr<WsFrame> m_frame;
    std::vector<std::shared_ptr<DataBuffer>> m_recv_buffer_vec;
    int m_last_op_code = 1;
    int64_t m_last_recv_pong_ms = -1;
    int64_t m_last_send_ping_ms = -1;
    bool m_is_connected = false;
    bool m_close_flag = false;
};
}
#endif
