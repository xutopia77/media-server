#include <gtest/gtest.h>
#include "TsPub.h"
#include <cstring>

using namespace nsMedia::nsFormat;

class TsPesHdrTest : public ::testing::Test {
protected:
    // Append a 5-byte PTS/DTS field per ISO/IEC 13818-1:
    // 'xxxx' + ts[32..30] + '1' | ts[29..22] | ts[21..15] + '1' | ts[14..7] | ts[6..0] + '1'
    static void AppendTsBytes(std::vector<uint8_t>& pes, uint8_t prefix, uint64_t ts) {
        pes.push_back(prefix | (((ts >> 30) & 0x07) << 1) | 1);
        pes.push_back((ts >> 22) & 0xFF);
        pes.push_back(((ts >> 15) & 0x7F) << 1 | 1);
        pes.push_back((ts >> 7) & 0xFF);
        pes.push_back(((ts & 0x7F) << 1) | 1);
    }

    // Create a minimal valid PES header for video with PTS only
    std::vector<uint8_t> CreateVideoPesWithPts(uint64_t pts) {
        std::vector<uint8_t> pes;
        // Start code
        pes.push_back(0x00);
        pes.push_back(0x00);
        pes.push_back(0x01);

        // Stream ID (video 0xE0)
        pes.push_back(0xE0);

        // PES packet length (will be filled later)
        pes.push_back(0x00);
        pes.push_back(0x00);

        // First byte: '10' + scrambling + priority + alignment + copyright + original
        pes.push_back(0x80);

        // Second byte: PTS_DTS_flags(2) + ESCR(1) + ES_rate(1) + DSM(1) + additional(1) + CRC(1) + extension(1)
        pes.push_back(0x80);  // PTS_DTS_flags = 10 (PTS only)

        // PES header data length
        pes.push_back(0x05);

        AppendTsBytes(pes, 0x20, pts);  // PTS

        return pes;
    }

    // Create a PES header with both PTS and DTS
    std::vector<uint8_t> CreateVideoPesWithPtsDts(uint64_t pts, uint64_t dts) {
        std::vector<uint8_t> pes;
        pes.push_back(0x00);
        pes.push_back(0x00);
        pes.push_back(0x01);
        pes.push_back(0xE0);  // video stream
        pes.push_back(0x00);
        pes.push_back(0x00);
        pes.push_back(0x80);
        pes.push_back(0xC0);  // PTS_DTS_flags = 11 (both PTS and DTS)
        pes.push_back(0x0A);   // PES header data length

        AppendTsBytes(pes, 0x30, pts);  // PTS
        AppendTsBytes(pes, 0x10, dts);  // DTS

        return pes;
    }
};

TEST_F(TsPesHdrTest, ParseValidVideoPesWithPts) {
    uint64_t expectedPts = 3003000;  // Example PTS value
    auto pes = CreateVideoPesWithPts(expectedPts);

    TsPesHdr hdr;
    int32_t parsed = hdr.parse(pes.data(), pes.size());

    EXPECT_GT(parsed, 0);
    EXPECT_EQ(hdr.m_packet_start_code_prefix, 0x000001);
    EXPECT_EQ(hdr.m_stream_id, 0xE0);
    EXPECT_EQ(hdr.m_PTS_DTS_flags, 2);  // PTS only
    EXPECT_EQ(hdr.m_pts, expectedPts);
    EXPECT_EQ(hdr.m_dts, 0);  // DTS not present
}

TEST_F(TsPesHdrTest, ParseValidVideoPesWithPtsDts) {
    uint64_t expectedPts = 3003000;
    uint64_t expectedDts = 3000000;
    auto pes = CreateVideoPesWithPtsDts(expectedPts, expectedDts);

    TsPesHdr hdr;
    int32_t parsed = hdr.parse(pes.data(), pes.size());

    EXPECT_GT(parsed, 0);
    EXPECT_EQ(hdr.m_packet_start_code_prefix, 0x000001);
    EXPECT_EQ(hdr.m_stream_id, 0xE0);
    EXPECT_EQ(hdr.m_PTS_DTS_flags, 3);  // Both PTS and DTS
    EXPECT_EQ(hdr.m_pts, expectedPts);
    EXPECT_EQ(hdr.m_dts, expectedDts);
}

TEST_F(TsPesHdrTest, ParseInvalidStartCode) {
    std::vector<uint8_t> pes;
    pes.push_back(0x00);
    pes.push_back(0x00);
    pes.push_back(0x02);  // Invalid start code
    pes.push_back(0xE0);
    pes.push_back(0x00);
    pes.push_back(0x00);

    TsPesHdr hdr;
    int32_t parsed = hdr.parse(pes.data(), pes.size());

    EXPECT_EQ(parsed, 255);  // Error code
}

TEST_F(TsPesHdrTest, ParseAudioStream) {
    std::vector<uint8_t> pes;
    pes.push_back(0x00);
    pes.push_back(0x00);
    pes.push_back(0x01);
    pes.push_back(0xC0);  // Audio stream ID (0xC0-0xCF)
    pes.push_back(0x00);
    pes.push_back(0x00);
    pes.push_back(0x80);
    pes.push_back(0x80);  // PTS only
    pes.push_back(0x05);

    uint64_t pts = 1500000;
    AppendTsBytes(pes, 0x20, pts);  // PTS

    TsPesHdr hdr;
    int32_t parsed = hdr.parse(pes.data(), pes.size());

    EXPECT_GT(parsed, 0);
    EXPECT_EQ(hdr.m_stream_id, 0xC0);
}

TEST_F(TsPesHdrTest, ParsePrivateStream1) {
    // private_stream_1 (0xBD)
    std::vector<uint8_t> pes;
    pes.push_back(0x00);
    pes.push_back(0x00);
    pes.push_back(0x01);
    pes.push_back(0xBD);  // private_stream_1
    pes.push_back(0x00);
    pes.push_back(0x10);  // PES packet length = 16
    pes.push_back(0x00);

    TsPesHdr hdr;
    int32_t parsed = hdr.parse(pes.data(), pes.size());

    EXPECT_GT(parsed, 0);
    EXPECT_EQ(hdr.m_stream_id, 0xBD);
}

TEST_F(TsPesHdrTest, ParsePaddingStream) {
    // padding_stream (0xBE)
    std::vector<uint8_t> pes;
    pes.push_back(0x00);
    pes.push_back(0x00);
    pes.push_back(0x01);
    pes.push_back(0xBE);  // padding_stream
    pes.push_back(0x00);
    pes.push_back(0x10);

    TsPesHdr hdr;
    int32_t parsed = hdr.parse(pes.data(), pes.size());

    EXPECT_GT(parsed, 0);
    EXPECT_EQ(hdr.m_stream_id, 0xBE);
}

TEST_F(TsPesHdrTest, GenFrameVideoWithPts) {
    TsPesHdr hdr;
    hdr.m_packet_start_code_prefix = 0x000001;
    hdr.m_stream_id = 0xE0;
    hdr.m_PES_packet_length = 0;
    hdr.m_pts = 3003000;
    hdr.m_dts = 0;
    hdr.m_PTS_DTS_flags = 2;  // PTS only

    uint8_t buf[19] = {0};
    int len = hdr.genFrame(true, buf);

    EXPECT_GT(len, 0);
    EXPECT_EQ(buf[0], 0x00);
    EXPECT_EQ(buf[1], 0x00);
    EXPECT_EQ(buf[2], 0x01);
    EXPECT_EQ(buf[3], 0xE0);
}

TEST_F(TsPesHdrTest, GenFrameAudioWithPts) {
    TsPesHdr hdr;
    hdr.m_packet_start_code_prefix = 0x000001;
    hdr.m_stream_id = 0xC0;
    hdr.m_PES_packet_length = 0;
    hdr.m_pts = 1500000;
    hdr.m_dts = 0;
    hdr.m_PTS_DTS_flags = 2;

    uint8_t buf[19] = {0};
    int len = hdr.genFrame(false, buf);  // false = audio

    EXPECT_GT(len, 0);
    EXPECT_EQ(buf[3], 0xC0);
}

TEST_F(TsPesHdrTest, Dump) {
    TsPesHdr hdr;
    hdr.m_packet_start_code_prefix = 0x000001;
    hdr.m_stream_id = 0xE0;
    hdr.m_PES_packet_length = 1000;
    hdr.m_PTS_DTS_flags = 3;
    hdr.m_pts = 3003000;
    hdr.m_dts = 3000000;

    std::string dump = hdr.dump();
    EXPECT_NE(dump.find("packet_start_code_prefix=000001"), std::string::npos);
    EXPECT_NE(dump.find("stream_id=224"), std::string::npos);  // 0xE0 = 224
    EXPECT_NE(dump.find("PTS_DTS_flags=3"), std::string::npos);
    EXPECT_NE(dump.find("pts=3003000"), std::string::npos);
    EXPECT_NE(dump.find("dts=3000000"), std::string::npos);
}
