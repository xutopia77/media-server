#ifndef WS_FRAME_HPP
#define WS_FRAME_HPP
#include "DataBuffer.hpp"
#include "WsPub.hpp"

#include <stddef.h>
#include <stdint.h>

namespace nsMedia {

// incremental websocket frame parser: buffers received bytes and decodes
// one full frame payload per successful parse
class WsFrame
{
public:
    WsFrame();
    ~WsFrame();

public:
    // append received bytes and try to decode the next frame,
    // returns 0 when a full frame is ready, 1 when more data is needed
    int parse(const uint8_t* data, size_t len);
    int get_payload_start();
    int64_t get_payload_len();
    uint8_t* get_payload_data();
    size_t get_buffer_len();
    bool payload_is_ready();
    uint8_t* consume(size_t len);
    uint8_t get_oper_code();
    bool get_fin();
    bool is_header_ready();
    void reset();

private:
    DataBuffer m_buffer;
    int m_payload_start = 0;
    int64_t m_payload_len = 0;
    uint8_t m_opcode = 0;
    bool m_mask_enable = false;
    bool m_fin = false;
    bool m_header_ready = false;
    uint8_t m_masking_key[4];
};
}
#endif
