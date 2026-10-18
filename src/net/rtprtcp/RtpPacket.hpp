#ifndef RTP_PACKET_HPP
#define RTP_PACKET_HPP
#include "RtprtcpPub.hpp"
#include "utils.h"
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <arpa/inet.h>
#include <map>
namespace nsMedia {
#define RTP_SEQ_MOD (1<<16)

typedef struct header_extension_s
{
    uint16_t id;
    uint16_t length;
    uint8_t  value[1];
} HeaderExtension;

typedef struct onebyte_extension_s {
    uint8_t len : 4;
    uint8_t id  : 4;
    uint8_t value[1];
} OnebyteExtension;

typedef struct twobytes_extension_s {
    uint8_t id  : 8;
    uint8_t len : 8;
    uint8_t value[1];
} TwobytesExtension;

/**
    0                   1                   2                   3
    0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |V=2|P|X|  CC   |M|     PT      |       sequence number         |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |                           timestamp                           |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |           synchronization source (SSRC) identifier            |
   +=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+=+
   |            contributing source (CSRC) identifiers             |
   |                             ....                              |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+

    0                   1                   2                   3
    0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |      defined by profile       |           length              |
   +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
   |                        header extension                       |
   |                             ....                              |
 */

class RtpPkt
{
public:
    RtpPkt(RtpCommonHeader* header, HeaderExtension* ext,
            uint8_t* payload, size_t payload_len,
            uint8_t pad_len, size_t data_len);
    ~RtpPkt();

public:
    uint8_t version() {return this->header->version;}
    bool has_padding() {return (this->header->padding == 1) ? true : false;}
    void set_padding(bool flag) {this->header->padding = flag ? 1 : 0;}
    bool has_extension() {return (this->header->extension == 1) ? true : false;}
    uint8_t csrc_count() {return this->header->csrc_count;}
    uint8_t get_payload_type() {return this->header->payload_type;}
    void set_payload_type(uint8_t type) {this->header->payload_type = type;}
    uint8_t get_mpayload_type() {
        uint8_t marker = this->header->marker;
        return (marker << 7) | this->header->payload_type;
    }
    uint8_t get_marker() {return this->header->marker;}
    void set_marker(uint8_t marker) { this->header->marker = marker; }
    uint16_t get_seq() {return _x_ntohs(this->header->sequence);}
    void set_seq(uint16_t seq) {this->header->sequence = _x_htons(seq);}
    uint32_t get_timestamp() {return _x_ntohl(this->header->timestamp);}
    void set_timestamp(uint32_t ts) { this->header->timestamp = (uint32_t)_x_htonl(ts); }
    uint32_t get_ssrc() {return _x_ntohl(this->header->ssrc);}
    void set_ssrc(uint32_t ssrc) {this->header->ssrc = (uint32_t)_x_htonl(ssrc);}

    uint8_t* get_data() {return (uint8_t*)this->header;}
    size_t get_data_length() {return data_len;}
    BufTuple get_data_buf_tup(){
        BufTuple buf_tup;
        buf_tup.ptr = (uint8_t*)this->header;
        buf_tup.len = data_len;
        return buf_tup;
    }
    uint8_t* get_payload() {return this->payload;}
    size_t get_payload_length() {return this->payload_len;}
    BufTuple get_payload_buf_tup(){
        BufTuple buf_tup;
        buf_tup.ptr = this->payload;
        buf_tup.len = this->payload_len;
        return buf_tup;
    }
    void set_payload_length(size_t len) { this->payload_len = len; }

    void set_mid_extension_id(uint8_t id) { m_mid_extension_id = id; }
    uint8_t get_mid_extension_id() { return m_mid_extension_id; }

    void set_abs_time_extension_id(uint8_t id) { m_abs_time_extension_id = id; }
    uint8_t get_abs_time_extension_id() { return m_abs_time_extension_id; }

    bool update_mid(uint8_t mid);
    bool read_mid(uint8_t& mid);

    bool read_abs_time(uint32_t& abs_time_24bits);
    bool update_abs_time(uint32_t abs_time_24bits);

    void set_need_delete(bool flag) { this->need_delete = flag; }

    int64_t get_local_ms() {return this->local_ms;}

    void rtx_demux(uint32_t ssrc, uint8_t payloadtype);

    std::string dump(bool _b_line=false);
    std::string dumpLine();

public:
    static RtpPkt* parse(uint8_t* data, size_t len);
    RtpPkt* clone();

private:
    void parse_ext();
    void parse_onebyte_ext();
    void parse_twobytes_ext();
    uint16_t get_ext_id(HeaderExtension* rtp_ext);
    uint16_t get_ext_length(HeaderExtension* rtp_ext);
    uint8_t* get_ext_value(HeaderExtension* rtp_ext);
    bool has_onebyte_ext(HeaderExtension* rtp_ext);
    bool has_twebytes_ext(HeaderExtension* rtp_ext);

    uint8_t* get_extension(uint8_t id, uint8_t& len);

    bool update_extension_length(uint8_t id, uint8_t len);
    
private:
    RtpCommonHeader* header = nullptr;
    HeaderExtension* ext     = nullptr;
    uint8_t* payload          = nullptr;
    size_t payload_len        = 0;
    uint8_t pad_len           = 0;
    size_t data_len           = 0;
    int64_t local_ms          = 0;
    bool need_delete          = false;

private:
    uint8_t m_mid_extension_id      = 0;
    uint8_t m_abs_time_extension_id = 0;

private:
    std::map<uint8_t, OnebyteExtension*>  onebyte_ext_map_;
    std::map<uint8_t, TwobytesExtension*> twobytes_ext_map_;
};

}
#endif