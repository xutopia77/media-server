#ifndef OGG_DEMUXER_HPP
#define OGG_DEMUXER_HPP

#include "OggBase.hpp"
#include "OpusParser.hpp"
#include <fcntl.h>
#include <string>
#include <cstring>
#include <vector>
#include <map>

#ifndef WIN32
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace nsMedia {

struct OggPage {
    uint8_t version;
    uint8_t header_type;
    uint64_t granule_pos;
    uint32_t serial_no;
    uint32_t page_seq;
    uint32_t crc32;
    uint8_t num_segments;
    std::vector<uint8_t> segment_table;
    std::vector<uint8_t> payload;
    size_t page_size;
    size_t file_offset;
};

struct OggPacket {
    std::vector<uint8_t> data;
    uint64_t granule_pos;
    bool is_bos;
    bool is_eos;
};

struct OpusPacketInfo {
    std::vector<uint8_t> data;
    int samples;
};

struct OpusStreamInfo {
    int channels = 2;
    int sample_rate = 48000;
    int pre_skip = 0;
    std::vector<OpusPacketInfo> packets;
};

inline std::string ogg_header_type_str(uint8_t ht) {
    std::string s;
    if (ht & 0x01) s += "cont ";
    if (ht & 0x02) s += "bos ";
    if (ht & 0x04) s += "eos ";
    if (s.empty()) s = "data";
    return s;
}

inline std::string ogg_codec_type_str(const std::vector<uint8_t>& payload) {
    if (payload.empty()) return "unknown";
    
    if (payload.size() >= 8) {
        if (memcmp(payload.data(), "OpusHead", 8) == 0) return "opus";
        if (memcmp(payload.data(), "OpusTags", 8) == 0) return "opus";
        if (memcmp(payload.data(), "\x80theora", 7) == 0) return "theora";
        if (memcmp(payload.data(), "\x01vorbis", 7) == 0) return "vorbis";
        if (memcmp(payload.data(), "fishead", 7) == 0) return "skeleton";
        if (memcmp(payload.data(), "fisbone", 7) == 0) return "skeleton";
        if (memcmp(payload.data(), "CELT    ", 8) == 0) return "celt";
        if (memcmp(payload.data(), "PCM     ", 8) == 0) return "pcm";
        if (memcmp(payload.data(), "FLAC", 4) == 0) return "flac";
        if (memcmp(payload.data(), "Speex   ", 8) == 0) return "speex";
        if (memcmp(payload.data(), "YUV4MPEG", 8) == 0) return "yuv4mpeg";
        if (memcmp(payload.data(), "OVPVS", 5) == 0) return "vp8";
        if (memcmp(payload.data(), "BOS", 3) == 0) return "ogm";
        
        if (payload[0] == 0x7F && 
            memcmp(payload.data() + 1, "FLAC", 4) == 0) return "flac";
    }
    
    uint8_t toc = payload[0];
    int config = (toc >> 3) & 0x1f;
    int fc = toc & 0x03;
    if (config >= 0 && config <= 31 && fc >= 0 && fc <= 3) {
        return "opus_data";
    }
    
    return "unknown";
}

class OggOpusDemuxer {
public:
    bool parse(const std::string& filename) {
        int fd = open(filename.c_str(), O_RDONLY);
        if (fd < 0) {
            return false;
        }
        
        struct stat st;
        if (fstat(fd, &st) < 0) {
            close(fd);
            return false;
        }
        
        const size_t kBufSize = 65536;
        uint8_t *buf = new uint8_t[kBufSize];
        size_t buf_pos = 0;
        
        while (true) {
            if (buf_pos < 27) {
                size_t need = 27 - buf_pos;
                ssize_t n = read(fd, buf + buf_pos, need);
                if (n <= 0) break;
                buf_pos += n;
                continue;
            }
            
            if (memcmp(buf, "OggS", 4) != 0) {
                break;
            }
            
            uint8_t num_segs = buf[26];
            size_t header_size = 27 + num_segs;
            
            if (buf_pos < header_size) {
                size_t need = header_size - buf_pos;
                ssize_t n = read(fd, buf + buf_pos, need);
                if (n <= 0) break;
                buf_pos += n;
                continue;
            }
            
            size_t payload_size = 0;
            for (int i = 0; i < num_segs; i++) {
                payload_size += buf[27 + i];
            }
            
            size_t page_size = header_size + payload_size;
            
            if (buf_pos < page_size) {
                size_t need = page_size - buf_pos;
                if (need > kBufSize - buf_pos) {
                    break;
                }
                ssize_t n = read(fd, buf + buf_pos, need);
                if (n <= 0) break;
                buf_pos += n;
                continue;
            }
            
            std::vector<uint8_t> segment_table(buf + 27, buf + 27 + num_segs);
            std::vector<uint8_t> payload(buf + header_size, buf + page_size);
            
            std::vector<size_t> packet_sizes;
            size_t pkt_size = 0;
            for (uint8_t seg : segment_table) {
                pkt_size += seg;
                if (seg < 255) {
                    packet_sizes.push_back(pkt_size);
                    pkt_size = 0;
                }
            }
            if (pkt_size > 0) {
                packet_sizes.push_back(pkt_size);
            }
            
            size_t payload_offset = 0;
            for (size_t ps : packet_sizes) {
                std::vector<uint8_t> pkt_data(payload.begin() + payload_offset,
                                              payload.begin() + payload_offset + ps);
                
                if (!pkt_data.empty() && pkt_data.size() >= 8 &&
                    memcmp(pkt_data.data(), "OpusHead", 8) == 0) {
                    if (pkt_data.size() >= 19) {
                        stream_info_.channels = pkt_data[9];
                        stream_info_.pre_skip = ogg_read_le16(pkt_data.data() + 10);
                        stream_info_.sample_rate = ogg_read_le32(pkt_data.data() + 12);
                    }
                } else if (!pkt_data.empty() && pkt_data.size() >= 8 &&
                           memcmp(pkt_data.data(), "OpusTags", 8) == 0) {
                } else if (!pkt_data.empty()) {
                    int samples = opus_packet_samples(pkt_data.data(), pkt_data.size());
                    OpusPacketInfo info;
                    info.data = std::move(pkt_data);
                    info.samples = samples;
                    stream_info_.packets.push_back(std::move(info));
                }
                
                payload_offset += ps;
            }
            
            memmove(buf, buf + page_size, buf_pos - page_size);
            buf_pos -= page_size;
        }
        
        delete[] buf;
        close(fd);
        
        return true;
    }
    
    const OpusStreamInfo& stream_info() const { return stream_info_; }
    
private:
    OpusStreamInfo stream_info_;
};

}

#endif
