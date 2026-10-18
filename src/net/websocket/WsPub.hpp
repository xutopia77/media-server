#ifndef WS_PUB_HPP
#define WS_PUB_HPP
#include <stdint.h>
#include <string>

#define WS_MAX_HEADER_LEN 10

#define WS_OP_CONTINUE_TYPE        0x00
#define WS_OP_TEXT_TYPE            0x01
#define WS_OP_BIN_TYPE             0x02
#define WS_OP_FURTHER_NO_CTRL_TYPE 0x03
#define WS_OP_CLOSE_TYPE           0x08
#define WS_OP_PING_TYPE            0x09
#define WS_OP_PONG_TYPE            0x0a
#define WS_OP_FURTHER_CTRL_TYPE    0x0b

namespace nsMedia {

// websocket frame header layout (RFC 6455 section 5.2)
typedef struct S_WS_PACKET_HEADER
{
    uint8_t opcode : 4;
    uint8_t rsv3 : 1;
    uint8_t rsv2 : 1;
    uint8_t rsv1 : 1;
    uint8_t fin : 1;

    uint8_t payload_len : 7;
    uint8_t mask : 1;
} WS_PACKET_HEADER;

class WsSession;

// handshake notifications the session reports to its owner server
class WsSessionCallbackI
{
public:
    virtual ~WsSessionCallbackI() = default;
    // the upgrade handshake finished, uri is the request path (query stripped)
    virtual void on_ws_request(WsSession* session_ptr, const std::string& uri) = 0;
};

}
#endif
