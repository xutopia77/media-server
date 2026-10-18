#include "WsFrame.hpp"

namespace nsMedia {

WsFrame::WsFrame() {
}

WsFrame::~WsFrame() {
}

int WsFrame::parse(const uint8_t* data, size_t len) {
    if (data != nullptr && len > 0) {
        m_buffer.append_data((const char*)data, len);
    }

    if (m_buffer.data_len() < 2) {
        return 1;
    }

    if (!m_header_ready) {
        WS_PACKET_HEADER* header = (WS_PACKET_HEADER*)m_buffer.data();
        m_payload_len = header->payload_len;
        m_payload_start = 2;

        m_fin = header->fin;
        m_opcode = header->opcode;
        if (header->payload_len == 126 || header->payload_len == 127) {
            if (header->payload_len == 127) {
                int64_t ext_len = 0;

                if (m_buffer.data_len() < 10) {
                    return 1;
                }

                uint8_t* p = (uint8_t*)(header + 1);
                ext_len |= ((int64_t)(*p++)) << 56;
                ext_len |= ((int64_t)(*p++)) << 48;
                ext_len |= ((int64_t)(*p++)) << 40;
                ext_len |= ((int64_t)(*p++)) << 32;
                ext_len |= ((int64_t)(*p++)) << 24;
                ext_len |= ((int64_t)(*p++)) << 16;
                ext_len |= ((int64_t)(*p++)) << 8;
                ext_len |= *p;

                m_payload_len = ext_len;
                m_payload_start += 8;
            } else {
                if (m_buffer.data_len() < 4) {
                    return 1;
                }
                uint8_t* p = (uint8_t*)(m_buffer.data() + m_payload_start);
                m_payload_len = 0;
                m_payload_len |= ((uint16_t)*p) << 8;
                p++;
                m_payload_len |= *p;
                m_payload_start += 2;
            }
        }
        m_mask_enable = header->mask;
        if (m_mask_enable) {
            if ((int)m_buffer.data_len() < (m_payload_start + 4)) {
                return 1;
            }
            uint8_t* p = (uint8_t*)m_buffer.data() + m_payload_start;
            m_payload_start += 4;
            m_masking_key[0] = p[0];
            m_masking_key[1] = p[1];
            m_masking_key[2] = p[2];
            m_masking_key[3] = p[3];
        }
        m_header_ready = true;
    }

    if ((int64_t)m_buffer.data_len() < (m_payload_start + m_payload_len)) {
        return 1;
    }

    if (m_mask_enable) {
        size_t frame_length = (size_t)m_payload_len;
        uint8_t* p = (uint8_t*)m_buffer.data() + m_payload_start;

        size_t temp_len = frame_length & ~3;
        for (size_t i = 0; i < temp_len; i += 4) {
            p[i + 0] ^= m_masking_key[0];
            p[i + 1] ^= m_masking_key[1];
            p[i + 2] ^= m_masking_key[2];
            p[i + 3] ^= m_masking_key[3];
        }

        for (size_t i = temp_len; i < frame_length; ++i) {
            p[i] ^= m_masking_key[i % 4];
        }
    }

    return 0;
}

int WsFrame::get_payload_start() {
    return m_payload_start;
}

int64_t WsFrame::get_payload_len() {
    return m_payload_len;
}

uint8_t* WsFrame::get_payload_data() {
    return (uint8_t*)m_buffer.data() + m_payload_start;
}

size_t WsFrame::get_buffer_len() {
    return m_buffer.data_len();
}

bool WsFrame::payload_is_ready() {
    return m_payload_len <= (int64_t)m_buffer.data_len() - m_payload_start;
}

uint8_t* WsFrame::consume(size_t len) {
    return (uint8_t*)m_buffer.consume_data((int)len);
}

uint8_t WsFrame::get_oper_code() {
    return m_opcode;
}

bool WsFrame::get_fin() {
    return m_fin;
}

bool WsFrame::is_header_ready() {
    return m_header_ready;
}

void WsFrame::reset() {
    m_payload_start = 0;
    m_payload_len = 0;
    m_header_ready = false;
}
}
