#include "RtpPacket.hpp"
#include "RtprtcpPub.hpp"
#include "logger.hpp"
#include "timeex.hpp"
#include "ByteStream.hpp"
#include <arpa/inet.h>
#include <sstream>
#include <cstring>
namespace nsMedia {
RtpPkt* RtpPkt::parse(uint8_t* data, size_t len) {
    RtpCommonHeader* header = (RtpCommonHeader*)data;
    HeaderExtension* ext = nullptr;
    uint8_t* p = (uint8_t*)(header + 1);

    if (len > RTP_PACKET_MAX_SIZE) {
        MS_THROW_ERROR("rtp len(%lu) is to large", len);
    }

    if (header->csrc_count > 0) {
        p += 4 * header->csrc_count;
    }

    if (header->extension) {
        if (len < (size_t)(p - data + 4)) {
            MS_THROW_ERROR("rtp len(%lu) is to small", len);
        }
        ext = (HeaderExtension*)p;
        size_t extension_byte = (size_t)(_x_ntohs(ext->length) * 4);
        if (len < (size_t)(p - data + 4 + extension_byte)) {
            MS_THROW_ERROR("rtp len(%lu) is to small", len);
        }
        p += 4 + extension_byte;//4bytes(externsion header) + extersion bytes
    }

    if (len <= (size_t)(p - data)) {
        MS_THROW_ERROR("rtp len(%lu) is to small, has no payload", len);
    }
    uint8_t* payload = p;
    size_t payload_len = len - (size_t)(p - data);
    uint8_t pad_len = 0;

    
    if (header->padding) {
        pad_len = data[len - 1];
        if (pad_len > 0) {
            if (payload_len <= pad_len) {
                MS_THROW_ERROR("rtp payload length(%lu), pad length(%d) error",
                        payload_len, pad_len);
            }
            payload_len -= pad_len;
        }
    }

    RtpPkt* pkt = new RtpPkt(header, ext, payload, payload_len, pad_len, len);

    return pkt;
}

RtpPkt::RtpPkt(RtpCommonHeader* header, HeaderExtension* ext,
                uint8_t* payload, size_t payload_len,
                uint8_t pad_len, size_t data_len) {
    if (data_len > RTP_PACKET_MAX_SIZE) {
        MS_THROW_ERROR("rtp len(%lu) is to large", data_len);
    }
    this->header      = header;
    this->ext         = ext;
    this->payload     = payload;
    this->payload_len = payload_len;
    this->pad_len     = pad_len;

    this->data_len    = data_len;

    this->local_ms    = (int64_t)now_millisec();

    this->parse_ext();
    this->need_delete = false;
}

RtpPkt::~RtpPkt() {
    uint8_t* data = (uint8_t*)this->header;
    if (this->need_delete && data) {
        delete[] data;
    }
}

RtpPkt* RtpPkt::clone() {
    uint8_t* new_data = new uint8_t[RTP_PACKET_MAX_SIZE];
    memcpy(new_data, this->get_data(), this->get_data_length());

    RtpPkt* new_pkt = RtpPkt::parse(new_data, this->get_data_length());

    new_pkt->need_delete = true;
    new_pkt->m_mid_extension_id = this->m_mid_extension_id;
    new_pkt->m_abs_time_extension_id = this->m_abs_time_extension_id;

    return new_pkt;
}

std::string RtpPkt::dump(bool _b_line) {
    if(_b_line){
        return dumpLine();
    }

    std::stringstream ss;
    char desc[128];

    snprintf(desc, sizeof(desc), "%p", this->get_data());

    ss << "rtp packet data:" << desc << ", data length:" << this->data_len << "\r\n";
    ss << "  version:" << (int)this->version() << ", padding:" << this->has_padding();
    ss << ", extension:" << this->has_extension() << ", csrc count:" << (int)this->csrc_count() << "\r\n";
    ss << "  marker:" << (int)this->get_marker() << ", payload type:" << (int)this->get_payload_type() << "\r\n";
    ss << "  sequence:" << (int)this->get_seq() << ", timestamp:" << this->get_timestamp();
    ss << ", ssrc:" << this->get_ssrc() << "\r\n";

    snprintf(desc, sizeof(desc), "%p", this->get_payload());
    ss << "  payload:" << desc << ", payload length:" << this->get_payload_length() << "\r\n";

    if (this->has_padding()) {
        uint8_t* media_data = this->get_data();
        ss << "  padding len:" << media_data[this->data_len - 1] << "\r\n";
    }

    if (this->has_extension()) {
        if (!this->onebyte_ext_map_.empty()) {
            ss <<  "  rtp onebyte extension:" << "\r\n";
            for (auto item : this->onebyte_ext_map_) {
                OnebyteExtension* item_ext = item.second;
                ss << "    id:" << (int)item.first << ", length:" << (int)(item_ext->len) << "\r\n";
                if (item.first == m_mid_extension_id) {
                    std::string mid_str((char*)(item_ext->value), (int)item_ext->len + 1);
                    ss << "      mid:" << mid_str << "\r\n";
                } else if (item.first == m_abs_time_extension_id) {
                    uint32_t abs_time_24bits = read_3bytes(item_ext->value);
                    double send_ms = abs_time_to_ms(abs_time_24bits);
                    ss << "      abs time:" << send_ms << "\r\n";
                }
            }
        }

        if (!this->twobytes_ext_map_.empty()) {
            ss << "  rtp twobytes extension:" << "\r\n";
            for ( auto item : this->twobytes_ext_map_) {
                TwobytesExtension* item_ext = item.second;
                ss << "    id:" << (int)item.first << ", length:" << (int)item_ext->len << "\r\n";
                if (item.first == m_mid_extension_id) {
                    std::string mid_str((char*)(item_ext->value), (int)item_ext->len + 1);
                    ss << "      mid:" << mid_str << "\r\n";
                }
            }
        }
    }
    return ss.str();
}

std::string RtpPkt::dumpLine() {
    std::stringstream ss;
    char desc[128];

    snprintf(desc, sizeof(desc), "%p", this->get_data());
    // ss << "rtp packet:" << desc << ", ";

    ss << "pkt len:" << this->data_len;
    ss << ", v:" << (int)this->version() << ", padding:" << this->has_padding();
    ss << ", extension:" << this->has_extension() << ", csrc count:" << (int)this->csrc_count();
    ss << ", marker:" << (int)this->get_marker() << ", payload type:" << (int)this->get_payload_type();
    ss << ", sequence:" << (int)this->get_seq() << ", timestamp:" << this->get_timestamp();
    ss << ", ssrc:" << this->get_ssrc() << ", ";

    snprintf(desc, sizeof(desc), "%p", this->get_payload());
    // ss << "payload:" << desc << ", ";
    ss << "payload length:" << this->get_payload_length();

    if (this->has_padding()) {
        uint8_t* media_data = this->get_data();
        ss << " padding len:" << media_data[this->data_len - 1];
    }

    if (this->has_extension()) {
        if (!this->onebyte_ext_map_.empty()) {
            ss <<  ", rtp onebyte extension:" << "[";
            for (auto item : this->onebyte_ext_map_) {
                OnebyteExtension* item_ext = item.second;
                ss << "{";
                ss << "id:" << (int)item.first << ", length:" << (int)(item_ext->len);
                if (item.first == m_mid_extension_id) {
                    std::string mid_str((char*)(item_ext->value), (int)item_ext->len + 1);
                    ss << ", mid:" << mid_str;
                } else if (item.first == m_abs_time_extension_id) {
                    uint32_t abs_time_24bits = read_3bytes(item_ext->value);
                    double send_ms = abs_time_to_ms(abs_time_24bits);
                    ss << ", abs time:" << send_ms;
                }
                ss << "},";
            }
        }

        if (!this->twobytes_ext_map_.empty()) {
            ss << ", rtp twobytes extension:" << "[";
            for ( auto item : this->twobytes_ext_map_) {
                TwobytesExtension* item_ext = item.second;
                ss << "{";
                ss << ",id:" << (int)item.first << ", length:" << (int)item_ext->len;
                if (item.first == m_mid_extension_id) {
                    std::string mid_str((char*)(item_ext->value), (int)item_ext->len + 1);
                    ss << ",mid:" << mid_str;
                }
                ss << "},";
            }
        }
    }
    return ss.str();
}

uint16_t RtpPkt::get_ext_id(HeaderExtension* rtp_ext) {
    if (rtp_ext == nullptr) {
        return 0;
    }
    
    return _x_ntohs(rtp_ext->id);
}

uint16_t RtpPkt::get_ext_length(HeaderExtension* rtp_ext) {
    if (rtp_ext == nullptr) {
        return 0;
    }
    
    return _x_ntohs(rtp_ext->length) * 4;
}

uint8_t* RtpPkt::get_ext_value(HeaderExtension* rtp_ext) {
    if (rtp_ext == nullptr) {
        return 0;
    }
    
    return rtp_ext->value;
}

void RtpPkt::parse_ext() {
    if ((this->header->extension == 0) || (this->ext == nullptr)) {
        return;
    }

    //base on rfc5285
    if (has_onebyte_ext(this->ext)) {
        parse_onebyte_ext();
    } else if (has_twebytes_ext(this->ext)) {
        parse_twobytes_ext();
    } else {
        MS_THROW_ERROR("the rtp extension id(%02x) error", this->ext->id);
    }
}

void RtpPkt::parse_onebyte_ext() {
    onebyte_ext_map_.clear();

    uint8_t* ext_start = (uint8_t*)(this->ext) + 4;//skip id(16bits) + length(16bits)
    uint8_t* ext_end   = ext_start + get_ext_length(this->ext);
    uint8_t* p = ext_start;

/*
       0                   1                   2                   3
       0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
      +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
      |       0xBE    |    0xDE       |           length=3            |
      +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
      |  ID   | L=0   |     data      |  ID   |  L=1  |   data...
      +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
            ...data   |    0 (pad)    |    0 (pad)    |  ID   | L=3   |
      +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
      |                          data                                 |
      +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
*/
    while (p < ext_end) {
        uint8_t id = (*p & 0xF0) >> 4;
        size_t len = (size_t)(*p & 0x0F) + 1;

        if (id == 0x0f)
            break;

        if (id != 0) {
            if (p + 1 + len > ext_end) {
                MS_THROW_ERROR("rtp extension length(%d) is not enough in one byte extension mode.",
                    get_ext_length(this->ext));
                break;
            }

            onebyte_ext_map_[id] = (OnebyteExtension*)p;
            p += (1 + len);
        }
        else {
            p++;
        }

        while ((p < ext_end) && (*p == 0))
        {
            p++;
        }
    }
}

void RtpPkt::parse_twobytes_ext() {
    twobytes_ext_map_.clear();

    uint8_t* ext_start = (uint8_t*)(this->ext) + 4;//skip id(16bits) + length(16bits)
    uint8_t* ext_end   = ext_start + get_ext_length(this->ext);
    uint8_t* p         = ext_start;

/*
       0                   1                   2                   3
       0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
      +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
      |       0x10    |    0x00       |           length=3            |
      +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
      |      ID       |     L=0       |     ID        |     L=1       |
      +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
      |       data    |    0 (pad)    |       ID      |      L=4      |
      +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
      |                          data                                 |
      +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
    The 8-bit length field is the length of extension data in bytes not
    including the ID and length fields.  The value zero indicates there
    is no data following.
*/
    while (p + 1 < ext_end) {
        uint8_t id  = *p;
        uint8_t len = *(p + 1);

        if (id != 0) {
            if (p + 2 + len > ext_end) {
                MS_THROW_ERROR("rtp extension length(%d) is not enough in two bytes extension mode.",
                    get_ext_length(this->ext));
                break;
            }

            // Store the Two-Bytes extension element in the map.
            twobytes_ext_map_[id] = (TwobytesExtension*)p;

            p += (2 + len);
        } else {
            ++p;
        }

        while ((p < ext_end) && (*p == 0)) {
            ++p;
        }
    }
}

bool RtpPkt::has_onebyte_ext(HeaderExtension* rtp_ext) {
    return get_ext_id(rtp_ext) == 0xBEDE;
}

bool RtpPkt::has_twebytes_ext(HeaderExtension* rtp_ext) {
/*
       0                   1
       0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5
      +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
      |         0x100         |appbits|
      +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
*/
    return (get_ext_id(rtp_ext) & 0xfff0) == 0x1000;
}

uint8_t* RtpPkt::get_extension(uint8_t id, uint8_t& len) {
    if (has_onebyte_ext(this->ext)) {
        auto iter = onebyte_ext_map_.find(id);
        if (iter == onebyte_ext_map_.end()) {
            return nullptr;
        }

        OnebyteExtension* ext_data = iter->second;
        len = ext_data->len + 1;
        return ext_data->value;
    } else if (has_twebytes_ext(this->ext)) {
        auto iter = twobytes_ext_map_.find(id);
        if (iter == twobytes_ext_map_.end()) {
            return nullptr;
        }
        TwobytesExtension* ext_data = iter->second;
        len = ext_data->len;
        if (len == 0) {
            return nullptr;
        }
        return ext_data->value;
    } else {
        //LOG_E("the extension bytes type is wrong.")
        return nullptr;
    }
}

bool RtpPkt::update_mid(uint8_t mid) {
    uint8_t extern_len = 0;
    uint8_t* extern_value = get_extension(this->m_mid_extension_id, extern_len);

    if (extern_value == nullptr) {
        LOG_E("The rtp packet has not extern mid:%d", this->m_mid_extension_id);
        return false;
    }

    std::string mid_str = std::to_string(mid);

    memcpy(extern_value, mid_str.c_str(), mid_str.length());

    //update extension length
    return update_extension_length(m_mid_extension_id, mid_str.length());
}

bool RtpPkt::read_mid(uint8_t& mid) {
    uint8_t extern_len = 0;
    uint8_t* extern_value = get_extension(this->m_mid_extension_id, extern_len);

    if (extern_value == nullptr) {
        LOG_E("The rtp packet has not extern mid:%d", this->m_mid_extension_id);
        return false;
    }
    std::string mid_str((char*)extern_value, extern_len);
    mid = (uint8_t)atoi(mid_str.c_str());

    return true;
}

bool RtpPkt::read_abs_time(uint32_t& abs_time_24bits) {
    uint8_t extern_len = 0;
    uint8_t* extern_value = get_extension(this->m_abs_time_extension_id, extern_len);

    if (extern_value == nullptr) {
        //LOG_E("The rtp packet has not extern abs time id:%d", this->m_abs_time_extension_id);
        return false;
    }

    if (extern_len != 3) {
        LOG_W("read abs time length is not 3, extern_len:%d", extern_len);
    }
    abs_time_24bits = read_3bytes(extern_value);

    return true;
}

bool RtpPkt::update_abs_time(uint32_t abs_time_24bits) {
    uint8_t extern_len = 0;
    uint8_t* extern_value = get_extension(this->m_abs_time_extension_id, extern_len);

    if (extern_value == nullptr) {
        LOG_E("The rtp packet has not extern abs time id:%d", this->m_abs_time_extension_id);
        return false;
    }

    if (extern_len != 3) {
        LOG_W("update abs time length is not 3, extern_len:%d", extern_len);
    }
    write_3bytes(extern_value, abs_time_24bits);

    //update extension length
    return update_extension_length(m_abs_time_extension_id, 3);
}

bool RtpPkt::update_extension_length(uint8_t id, uint8_t len) {
    if (len == 0) {
        LOG_E("update extension length error: len must not be zero.");
        return false;
    }
    if (has_onebyte_ext(this->ext)) {
        auto iter = this->onebyte_ext_map_.find(id);
        if (iter == this->onebyte_ext_map_.end()) {
            LOG_E("fail to get id:%d from the onebyte ext map.", id);
            return false;
        }
        auto* extension = iter->second;
        uint8_t current_len = extension->len + 1;
        if (len < current_len) {
            memset(extension->value + len, 0, current_len - len);
        }
        extension->len = len - 1;
    } else if (has_twebytes_ext(this->ext)) {
        auto iter = this->twobytes_ext_map_.find(id);
        if (iter == this->twobytes_ext_map_.end()) {
            LOG_E("fail to get id:%d from the twobytes ext map.", id);
            return false;
        }
        auto* extension = iter->second;
        uint8_t current_len = extension->len;
        if (len < current_len) {
            memset(extension->value + len, 0, current_len - len);
        }
        extension->len = len;
    } else {
        LOG_E("the extension bytes type is wrong.");
        return false;
    }
    return true;
}

void RtpPkt::rtx_demux(uint32_t ssrc, uint8_t payloadtype) {
    if (this->payload_len < 2) {
        MS_THROW_ERROR("rtx payload len(%lu) is less than 2", this->payload_len);
    }

    uint16_t replace_seq = _x_ntohs(*(uint16_t*)(this->payload));
    set_payload_type(payloadtype);
    set_seq(replace_seq);
    set_ssrc(ssrc);

    std::memmove(this->payload, this->payload + 2, this->payload_len - 2);
    this->payload_len -= 2;
    this->data_len    -= 2;

    if (this->has_padding()) {
        set_padding(false);
        this->data_len -= this->pad_len;
        this->pad_len   = 0;
    }
}
}