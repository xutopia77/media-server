#ifndef OPUS_PARSER_HPP
#define OPUS_PARSER_HPP

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace nsMedia {

inline int opus_frame_samples_by_config(int config) {
    static const int kOpusFrameSamples[32] = {
        480, 960, 1920, 2880,
        480, 960, 1920, 2880,
        480, 960, 1920, 2880,
        480, 960,
        480, 960,
        120, 240, 480, 960,
        120, 240, 480, 960,
        120, 240, 480, 960,
        120, 240, 480, 960
    };
    if (config < 0 || config > 31) return 0;
    return kOpusFrameSamples[config];
}

inline int opus_frame_samples(uint8_t toc) {
    int config = (toc >> 3) & 0x1f;
    int fc = toc & 0x03;
    int base = opus_frame_samples_by_config(config);
    
    if (fc == 0) return base;
    if (fc == 1) return base * 2;
    if (fc == 2) return base * 2;
    return base;
}

inline int opus_packet_samples(const uint8_t *data, size_t len) {
    if (len < 1) return 0;

    uint8_t toc = data[0];
    int fc = toc & 0x03;

    if (fc == 3 && len >= 2) {
        int frame_count = data[1] & 0x3f;
        int base = opus_frame_samples(toc);
        return base * frame_count;
    }

    return opus_frame_samples(toc);
}

inline const uint8_t *opus_parse_control_header(const uint8_t *data, int len, int &ret_len) {
    if (len < 3) {
        ret_len = len;
        return data;
    }

    uint16_t prefix = ((uint16_t)data[0] << 8) | data[1];
    if (0x7fe0 != (prefix & 0xffe0)) {
        ret_len = len;
        return data;
    }

    int start_trim = (prefix >> 4) & 0x01;
    int end_trim = (prefix >> 3) & 0x01;
    int ctrl_ext = (prefix >> 2) & 0x01;
    int unit_size = data[2];

    int i = 3;
    while (i < len && data[i - 1] == 255) {
        unit_size += data[i];
        i++;
    }

    if (start_trim) i += 2;
    if (end_trim) i += 2;
    if (ctrl_ext) i += 1 + data[i];

    if (i + unit_size > len) {
        ret_len = len;
        return data;
    }

    ret_len = unit_size;
    return data + i;
}

struct OpusParsedPacket {
    std::vector<uint8_t> data;
    int samples;
};

inline bool parse_opus_packets_from_ts(const uint8_t *data, size_t len,
                                       std::vector<OpusParsedPacket> &out_packets) {
    const uint8_t *p = data;
    const uint8_t *end = data + len;

    while (p < end) {
        int payload_len = 0;
        const uint8_t *payload = opus_parse_control_header(p, (int)(end - p), payload_len);
        if (!payload || payload_len <= 0) return false;

        p = payload + payload_len;

        int samples = opus_packet_samples(payload, payload_len);
        if (samples <= 0) return false;

        OpusParsedPacket pkt;
        pkt.data.assign(payload, payload + payload_len);
        pkt.samples = samples;
        out_packets.push_back(std::move(pkt));
    }
    return true;
}

inline std::string opus_mode_str(uint8_t toc) {
    int config = (toc >> 3) & 0x1f;
    if (config < 12) return "SILK";
    if (config < 14) return "Hybrid";
    return "CELT";
}

}

#endif
