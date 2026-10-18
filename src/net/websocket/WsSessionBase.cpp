#include "WsSessionBase.hpp"
#include "logger.hpp"
#include "timeex.hpp"

#include <cstdint>
#include <cstring>

namespace nsMedia {

WsSessionBase::WsSessionBase() {
    m_frame.reset(new WsFrame());
}

WsSessionBase::~WsSessionBase() {
}

void WsSessionBase::async_write_text(const std::string& text) {
    send_ws_frame((const uint8_t*)text.c_str(), text.length(), WS_OP_TEXT_TYPE);
}

void WsSessionBase::async_write_data(const uint8_t* data, size_t len) {
    send_ws_frame(data, len, WS_OP_BIN_TYPE);
}

int WsSessionBase::handle_frame(DataBuffer& data) {
    int ret = 0;
    int i = 0;

    do {
        if (i == 0) {
            ret = m_frame->parse((uint8_t*)data.data(), data.data_len());
            if (ret != 0) {
                return ret;
            }
        } else {
            ret = m_frame->parse(nullptr, 0);
            if (ret != 0) {
                return ret;
            }
        }
        i++;
        if (m_frame->get_oper_code() == WS_OP_TEXT_TYPE || m_frame->get_oper_code() == WS_OP_BIN_TYPE) {
            m_last_op_code = m_frame->get_oper_code();
        }

        if (!m_frame->payload_is_ready()) {
            return 1;
        }
        std::shared_ptr<DataBuffer> buffer_ptr = std::make_shared<DataBuffer>(m_frame->get_payload_len() + 1024);
        buffer_ptr->append_data((char*)m_frame->get_payload_data(), m_frame->get_payload_len());
        m_recv_buffer_vec.emplace_back(std::move(buffer_ptr));

        m_frame->consume(m_frame->get_payload_start() + m_frame->get_payload_len());
        m_frame->reset();

        if (!m_frame->get_fin()) {
            continue;
        }

        switch (m_frame->get_oper_code()) {
            case WS_OP_PING_TYPE:
            {
                for (auto item : m_recv_buffer_vec) {
                    send_ws_frame((uint8_t*)item->data(), item->data_len(), WS_OP_PONG_TYPE);
                }
                break;
            }
            case WS_OP_PONG_TYPE:
            {
                m_last_recv_pong_ms = now_millisec();
                break;
            }
            case WS_OP_CLOSE_TYPE:
            {
                for (auto item : m_recv_buffer_vec) {
                    handle_ws_close((uint8_t*)item->data(), item->data_len());
                }
                break;
            }
            case WS_OP_CONTINUE_TYPE:
            {
                for (auto item : m_recv_buffer_vec) {
                    handle_ws_data((uint8_t*)item->data(), item->data_len(), m_last_op_code);
                }
                break;
            }
            case WS_OP_TEXT_TYPE:
            case WS_OP_BIN_TYPE:
            {
                for (auto item : m_recv_buffer_vec) {
                    handle_ws_data((uint8_t*)item->data(), item->data_len(), m_frame->get_oper_code());
                }
                break;
            }
            default:
                LOG_E("websocket opcode:%d not handle", m_frame->get_oper_code());
                break;
        }
        m_recv_buffer_vec.clear();
    } while (m_frame->get_buffer_len() > 0);
    return 0;
}

void WsSessionBase::send_close(uint16_t code, const char* reason) {
    uint8_t payload[128];
    size_t len = 0;
    payload[len++] = (uint8_t)(code >> 8);
    payload[len++] = (uint8_t)(code);
    if (reason != nullptr) {
        size_t reason_len = strlen(reason);
        if (reason_len > sizeof(payload) - len - 1) {
            reason_len = sizeof(payload) - len - 1;
        }
        memcpy(payload + len, reason, reason_len);
        len += reason_len;
    }
    send_ws_frame(payload, len, WS_OP_CLOSE_TYPE);
}

void WsSessionBase::send_ping_frame(int64_t now_ms) {
    uint32_t now_sec = (uint32_t)(now_ms / 1000);
    uint8_t data[4];
    data[0] = (uint8_t)(now_sec >> 24);
    data[1] = (uint8_t)(now_sec >> 16);
    data[2] = (uint8_t)(now_sec >> 8);
    data[3] = (uint8_t)(now_sec);
    send_ws_frame(data, sizeof(data), WS_OP_PING_TYPE);
}
}
