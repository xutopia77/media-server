#ifndef OGG_MUXER_HPP
#define OGG_MUXER_HPP

#include "OggBase.hpp"
#include <cstdlib>
#include <cstdio>
#include <vector>
#include <functional>

namespace nsMedia {

class OggOpusMuxer {
public:
    using PageCallback = std::function<void(const uint8_t *data, size_t len)>;

    OggOpusMuxer(PageCallback callback, int sample_rate = 48000, int channels = 2)
        : callback_(callback), sample_rate_(sample_rate), channels_(channels) {
        stream_serial_ = static_cast<uint32_t>(std::rand());
    }

    ~OggOpusMuxer() {
        flush();
    }

    void write_opus_packet(const uint8_t *data, size_t len, int samples, int64_t pts_ms) {
        if (!header_written_) {
            header_written_ = true;
            write_id_header();
            write_comment_header();
        }

        pending_packets_.push_back({std::vector<uint8_t>(data, data + len), pts_ms, samples});
        pending_samples_ += samples;
        pending_segments_ += ogg_packet_segments(len);

        if (pending_segments_ >= kMaxSegmentsPerPage) {
            flush();
        }
    }

    void flush() {
        if (pending_packets_.empty()) {
            return;
        }

        size_t pkt_idx = 0;
        uint64_t samples_consumed = 0;

        while (pkt_idx < pending_packets_.size()) {
            size_t seg_count = 0;
            size_t payload_size = 0;
            size_t start_idx = pkt_idx;
            uint64_t page_samples = 0;

            while (pkt_idx < pending_packets_.size()) {
                size_t pkt_segs = ogg_packet_segments(pending_packets_[pkt_idx].data.size());
                if (seg_count + pkt_segs > kMaxSegmentsPerPage && seg_count > 0) {
                    break;
                }
                seg_count += pkt_segs;
                payload_size += pending_packets_[pkt_idx].data.size();
                page_samples += pending_packets_[pkt_idx].samples;
                pkt_idx++;
            }

            uint8_t header_type = 0x00;
            uint64_t granule = granule_pos_ + samples_consumed + page_samples;

            write_data_page(&pending_packets_[start_idx], pkt_idx - start_idx,
                            seg_count, payload_size, granule, header_type);

            samples_consumed += page_samples;
        }

        granule_pos_ += pending_samples_;
        pending_packets_.clear();
        pending_samples_ = 0;
        pending_segments_ = 0;
    }

    uint32_t stream_serial() const { return stream_serial_; }
    int sample_rate() const { return sample_rate_; }
    int channels() const { return channels_; }

private:
    static const int kOggPageHeaderSize = 27;
    static const size_t kMaxSegmentsPerPage = 255;

    struct OpusPacket {
        std::vector<uint8_t> data;
        int64_t pts_ms;
        int samples;
    };

    void write_id_header() {
        uint8_t id_header[19];
        memcpy(id_header, "OpusHead", 8);
        id_header[8] = 1;
        id_header[9] = static_cast<uint8_t>(channels_);
        ogg_write_le16(id_header + 10, 0x0038);
        ogg_write_le32(id_header + 12, static_cast<uint32_t>(sample_rate_));
        ogg_write_le16(id_header + 16, 0);
        id_header[18] = 0;

        uint8_t seg_table[16];
        size_t seg_count;
        ogg_build_segment_table(sizeof(id_header), seg_table, seg_count);

        size_t total_size = kOggPageHeaderSize + seg_count + sizeof(id_header);
        std::vector<uint8_t> page(total_size);
        uint8_t *p = page.data();

        memcpy(p, "OggS", 4);
        p[4] = 0;
        p[5] = 0x02;
        ogg_write_le64(p + 6, 0);
        ogg_write_le32(p + 14, stream_serial_);
        ogg_write_le32(p + 18, page_seq_);
        ogg_write_le32(p + 22, 0);
        p[26] = static_cast<uint8_t>(seg_count);
        memcpy(p + kOggPageHeaderSize, seg_table, seg_count);
        memcpy(p + kOggPageHeaderSize + seg_count, id_header, sizeof(id_header));

        uint32_t crc = ogg_crc32(page.data(), total_size);
        ogg_write_le32(page.data() + 22, crc);

        if (callback_) {
            callback_(page.data(), page.size());
        }
        page_seq_++;
    }

    void write_comment_header() {
        const char *vendor = "media_server_opus_muxer";
        size_t vendor_len = strlen(vendor);

        size_t comment_size = 8 + 4 + vendor_len + 4;
        std::vector<uint8_t> comment(comment_size);
        uint8_t *p = comment.data();

        memcpy(p, "OpusTags", 8);
        p += 8;
        ogg_write_le32(p, static_cast<uint32_t>(vendor_len));
        p += 4;
        memcpy(p, vendor, vendor_len);
        p += vendor_len;
        ogg_write_le32(p, 0);

        uint8_t seg_table[16];
        size_t seg_count;
        ogg_build_segment_table(comment_size, seg_table, seg_count);

        size_t total_size = kOggPageHeaderSize + seg_count + comment_size;
        std::vector<uint8_t> page(total_size);
        p = page.data();

        memcpy(p, "OggS", 4);
        p[4] = 0;
        p[5] = 0x00;
        ogg_write_le64(p + 6, 0);
        ogg_write_le32(p + 14, stream_serial_);
        ogg_write_le32(p + 18, page_seq_);
        ogg_write_le32(p + 22, 0);
        p[26] = static_cast<uint8_t>(seg_count);
        memcpy(p + kOggPageHeaderSize, seg_table, seg_count);
        memcpy(p + kOggPageHeaderSize + seg_count, comment.data(), comment_size);

        uint32_t crc = ogg_crc32(page.data(), total_size);
        ogg_write_le32(page.data() + 22, crc);

        if (callback_) {
            callback_(page.data(), page.size());
        }
        page_seq_++;
    }

    void write_data_page(const OpusPacket *packets, size_t count,
                         size_t seg_count, size_t payload_size,
                         uint64_t granule, uint8_t header_type) {
        std::vector<uint8_t> seg_table;
        for (size_t i = 0; i < count; i++) {
            uint8_t tmp[16];
            size_t tmp_count;
            ogg_build_segment_table(packets[i].data.size(), tmp, tmp_count);
            for (size_t j = 0; j < tmp_count; j++) {
                seg_table.push_back(tmp[j]);
            }
        }

        size_t total_size = kOggPageHeaderSize + seg_table.size() + payload_size;
        std::vector<uint8_t> page(total_size);
        uint8_t *p = page.data();

        memcpy(p, "OggS", 4);
        p[4] = 0;
        p[5] = header_type;
        ogg_write_le64(p + 6, granule);
        ogg_write_le32(p + 14, stream_serial_);
        ogg_write_le32(p + 18, page_seq_);
        ogg_write_le32(p + 22, 0);
        p[26] = static_cast<uint8_t>(seg_table.size());

        size_t offset = kOggPageHeaderSize;
        memcpy(p + offset, seg_table.data(), seg_table.size());
        offset += seg_table.size();

        for (size_t i = 0; i < count; i++) {
            memcpy(p + offset, packets[i].data.data(), packets[i].data.size());
            offset += packets[i].data.size();
        }

        uint32_t crc = ogg_crc32(page.data(), total_size);
        ogg_write_le32(page.data() + 22, crc);

        if (callback_) {
            callback_(page.data(), page.size());
        }
        page_seq_++;
    }

    PageCallback callback_;
    int sample_rate_;
    int channels_;
    uint32_t stream_serial_;
    uint32_t page_seq_ = 0;
    uint64_t granule_pos_ = 0;
    bool header_written_ = false;

    std::vector<OpusPacket> pending_packets_;
    uint64_t pending_samples_ = 0;
    size_t pending_segments_ = 0;
};

}

#endif
