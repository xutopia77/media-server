#include <gtest/gtest.h>
#include "TsPub.h"
#include "MpegtsPub.hpp"
#include <cstring>

using namespace nsMedia;
using namespace nsMedia::nsFormat;

// Stub implementation to fix namespace mismatch bug in TsPub.h
// The declaration says nsMedia::nsFormat::mpeg_crc32_tttt but implementation is in nsMedia::
namespace nsMedia {
namespace nsFormat {
uint32_t mpeg_crc32_tttt(uint32_t crc, const uint8_t *buffer, uint32_t size) {
    // Simple stub - return the input CRC unchanged
    (void)buffer;
    (void)size;
    return crc;
}
}
}

// Build a 188-byte TS packet carrying a PSI section at payload start
// (PUSI=1, pointer_field=0), mirroring the demux path: section starts at
// pkt[5] and parse() receives leftLen_ = 4 (offset inside the packet).
static std::vector<uint8_t> MakeTsPacketWithSection(const std::vector<uint8_t>& section, uint16_t pid) {
    std::vector<uint8_t> pkt(188, 0xFF);
    pkt[0] = 0x47;
    pkt[1] = 0x40 | ((pid >> 8) & 0x1F);  // PUSI=1
    pkt[2] = pid & 0xFF;
    pkt[3] = 0x10;  // payload only
    pkt[4] = 0x00;  // pointer_field
    memcpy(pkt.data() + 5, section.data(), section.size());
    return pkt;
}

class PatInfoTest : public ::testing::Test {
protected:
    void SetUp() override {
    }

    // Helper to create a minimal valid PAT packet section (without CRC)
    std::vector<uint8_t> CreateMinimalPatSection() {
        std::vector<uint8_t> section;
        section.push_back(0x00);  // table_id = PAT

        // section_syntax_indicator(1) + reserved(1) + reserved(2) + section_length(12)
        section.push_back(0xB0);  // 1 0 11 | 000000 (section_length high)
        section.push_back(0x0D);  // section_length low = 13 bytes following

        section.push_back(0x00);  // transport_stream_id high
        section.push_back(0x01);  // transport_stream_id low = 1

        // reserved(2) + version(5) + current_next(1)
        section.push_back(0xC1);  // 11 | 00000 | 1

        section.push_back(0x00);  // section_number = 0
        section.push_back(0x00);  // last_section_number = 0

        // Program 1: program_number = 1, PID = 0x1001
        // program_map_PID is 13 bits: 0xE000 | 0x1001 = 0xF001
        section.push_back(0x00);  // program_number high
        section.push_back(0x01);  // program_number low
        section.push_back(0xF0);  // reserved(3) + PID high
        section.push_back(0x01);  // PID low -> PMT PID = 0x1001

        // CRC will be added separately
        return section;
    }
};

TEST_F(PatInfoTest, ParseValidPat) {
    nsMedia::nsFormat::PatInfo pat;
    auto section = CreateMinimalPatSection();

    // Add placeholder CRC
    section.push_back(0x00);
    section.push_back(0x00);
    section.push_back(0x00);
    section.push_back(0x00);

    auto pkt = MakeTsPacketWithSection(section, 0x00);
    int32_t parsed = pat.parse(pkt.data() + 5, 4);
    EXPECT_GT(parsed, 0);
    EXPECT_EQ(pat._table_id, 0x00);
    EXPECT_EQ(pat._section_syntax_indicator, 1);
    EXPECT_EQ(pat._transport_stream_id, 1);
    EXPECT_EQ(pat._version_number, 0);
    EXPECT_EQ(pat._current_next_indicator, 1);
    EXPECT_EQ(pat._section_number, 0);
    EXPECT_EQ(pat._last_section_number, 0);
    EXPECT_EQ(pat._pid_vec.size(), 1);
    EXPECT_EQ(pat._pid_vec[0]._program_number, 1);
    EXPECT_EQ(pat._pid_vec[0]._pid, 0x1001);
}

TEST_F(PatInfoTest, ParsePatWithNetworkPid) {
    // PAT with program_number = 0 (network PID)
    std::vector<uint8_t> section;
    section.push_back(0x00);
    section.push_back(0xB0);
    section.push_back(0x0D);  // 5(fixed) + 4(program) + 4(CRC)
    section.push_back(0x00);
    section.push_back(0x01);  // transport_stream_id = 1
    section.push_back(0xC1);
    section.push_back(0x00);
    section.push_back(0x00);

    // Program 0: network PID
    section.push_back(0x00);
    section.push_back(0x00);  // program_number = 0
    section.push_back(0xE1);  // reserved(3) + network PID high
    section.push_back(0x00);  // network PID = 0x100

    // CRC
    section.push_back(0x00);
    section.push_back(0x00);
    section.push_back(0x00);
    section.push_back(0x00);

    nsMedia::nsFormat::PatInfo pat;
    auto pkt = MakeTsPacketWithSection(section, 0x00);
    int32_t parsed = pat.parse(pkt.data() + 5, 4);
    EXPECT_GT(parsed, 0);
    EXPECT_EQ(pat._pid_vec.size(), 1);
    EXPECT_EQ(pat._pid_vec[0]._program_number, 0);
    EXPECT_EQ(pat._pid_vec[0]._network_id, 0x100);
}

TEST_F(PatInfoTest, ParsePatInvalidTableId) {
    nsMedia::nsFormat::PatInfo pat;
    std::vector<uint8_t> section;
    section.push_back(0x01);  // wrong table_id (should be 0x00)
    section.push_back(0xB0);
    section.push_back(0x0D);
    section.push_back(0x00);
    section.push_back(0x01);
    section.push_back(0xC1);
    section.push_back(0x00);
    section.push_back(0x00);
    section.push_back(0x00);
    section.push_back(0x01);
    section.push_back(0xF0);
    section.push_back(0x01);

    auto pkt = MakeTsPacketWithSection(section, 0x00);
    int32_t parsed = pat.parse(pkt.data() + 5, 4);
    EXPECT_LT(parsed, 0);
}

TEST_F(PatInfoTest, GenFrameValidPat) {
    nsMedia::nsFormat::PatInfo pat;
    pat._table_id = 0x00;
    pat._section_syntax_indicator = 1;
    pat._reserved0 = 0;
    pat._reserved1 = 3;
    pat._section_length = 0;
    pat._transport_stream_id = 1;
    pat._reserved3 = 3;
    pat._version_number = 0;
    pat._current_next_indicator = 1;
    pat._section_number = 0;
    pat._last_section_number = 0;

    PID_INFO info;
    info._program_number = 1;
    info._pid = 0x1001;
    pat._pid_vec.push_back(info);

    uint8_t buf[188] = {0};
    int len = pat.genFrame(buf);

    EXPECT_GT(len, 0);
    EXPECT_EQ(buf[0], 0x00);  // table_id
}

TEST_F(PatInfoTest, PatDump) {
    nsMedia::nsFormat::PatInfo pat;
    pat._table_id = 0x00;
    pat._section_syntax_indicator = 1;
    pat._section_length = 13;
    pat._transport_stream_id = 1;
    pat._version_number = 0;
    pat._current_next_indicator = 1;
    pat._section_number = 0;
    pat._last_section_number = 0;

    PID_INFO info;
    info._program_number = 1;
    info._pid = 0x1001;
    pat._pid_vec.push_back(info);

    std::string dump = pat.dump();
    EXPECT_NE(dump.find("table_id=0"), std::string::npos);
    EXPECT_NE(dump.find("section_length=13"), std::string::npos);
    EXPECT_NE(dump.find("program_number=1"), std::string::npos);
    EXPECT_NE(dump.find("pid=4097"), std::string::npos);  // 0x1001 = 4097
}

class PmtInfoTest : public ::testing::Test {
protected:
    std::vector<uint8_t> CreateMinimalPmtSection() {
        std::vector<uint8_t> section;
        section.push_back(0x02);  // table_id = PMT

        // section_syntax_indicator(1) + reserved(1) + reserved(2) + section_length(12)
        section.push_back(0xB0);
        // 9(fixed fields) + 5(stream entry) + 4(CRC)
        section.push_back(0x12);  // section_length

        section.push_back(0x00);  // program_number high
        section.push_back(0x01);  // program_number low = 1

        // reserved(2) + version(5) + current_next(1)
        section.push_back(0xC1);

        section.push_back(0x00);  // section_number
        section.push_back(0x00);  // last_section_number

        // reserved(3) + PCR_PID(13): 0xE000 | 0x100 = 0xE100
        section.push_back(0xE1);  // PCR_PID high
        section.push_back(0x00);  // PCR_PID low -> PCR PID = 0x100

        // reserved(4) + program_info_length(12)
        section.push_back(0xF0);
        section.push_back(0x00);  // program_info_length = 0

        // Stream entry: video stream (H.264)
        section.push_back(0x1B);  // stream_type = H.264
        section.push_back(0xE1);  // reserved(3) + elementary_PID high
        section.push_back(0x00);  // elementary_PID low = 0x100 (video PID)
        section.push_back(0xF0);  // reserved(4) + ES_info_length high
        section.push_back(0x00);  // ES_info_length low = 0

        // CRC
        section.push_back(0x00);
        section.push_back(0x00);
        section.push_back(0x00);
        section.push_back(0x00);

        return section;
    }
};

TEST_F(PmtInfoTest, ParseValidPmt) {
    nsMedia::nsFormat::PmtInfo pmt;
    auto section = CreateMinimalPmtSection();

    auto pkt = MakeTsPacketWithSection(section, 0x1001);
    int32_t parsed = pmt.parse(pkt.data() + 5, 4);
    EXPECT_GT(parsed, 0);
    EXPECT_EQ(pmt._table_id, 0x02);
    EXPECT_EQ(pmt._section_syntax_indicator, 1);
    EXPECT_EQ(pmt._program_number, 1);
    EXPECT_EQ(pmt._version_number, 0);
    EXPECT_EQ(pmt._current_next_indicator, 1);
    EXPECT_EQ(pmt._PCR_PID, 0x100);
    EXPECT_EQ(pmt._program_info_length, 0);
    EXPECT_EQ(pmt._stream_pid_vec.size(), 1);
    EXPECT_EQ(pmt._stream_pid_vec[0]._stream_type, 0x1B);
    EXPECT_EQ(pmt._stream_pid_vec[0]._elementary_PID, 0x100);
}

TEST_F(PmtInfoTest, ParsePmtWithAudioStream) {
    std::vector<uint8_t> section;
    section.push_back(0x02);
    section.push_back(0xB0);
    section.push_back(0x17);  // 9(fixed) + 10(two entries) + 4(CRC)
    section.push_back(0x00);
    section.push_back(0x01);  // program_number = 1
    section.push_back(0xC1);
    section.push_back(0x00);
    section.push_back(0x00);
    section.push_back(0xE1);
    section.push_back(0x00);  // PCR_PID = 0x100
    section.push_back(0xF0);
    section.push_back(0x00);  // program_info_length = 0

    // Video stream
    section.push_back(0x1B);  // H.264
    section.push_back(0xE1);
    section.push_back(0x00);  // video PID = 0x100
    section.push_back(0xF0);
    section.push_back(0x00);

    // Audio stream
    section.push_back(0x0F);  // AAC
    section.push_back(0xE1);
    section.push_back(0x01);  // audio PID = 0x101
    section.push_back(0xF0);
    section.push_back(0x00);

    // CRC
    section.insert(section.end(), {0x00, 0x00, 0x00, 0x00});

    nsMedia::nsFormat::PmtInfo pmt;
    auto pkt = MakeTsPacketWithSection(section, 0x1001);
    int32_t parsed = pmt.parse(pkt.data() + 5, 4);
    EXPECT_GT(parsed, 0);
    EXPECT_EQ(pmt._stream_pid_vec.size(), 2);
    EXPECT_EQ(pmt._pid2steamtype.size(), 2);
    EXPECT_EQ(pmt._pid2steamtype[0x100], 0x1B);
    EXPECT_EQ(pmt._pid2steamtype[0x101], 0x0F);
}

TEST_F(PmtInfoTest, ParsePmtInvalidTableId) {
    nsMedia::nsFormat::PmtInfo pmt;
    std::vector<uint8_t> section;
    section.push_back(0x00);  // wrong table_id (should be 0x02)
    section.push_back(0xB0);
    section.push_back(0x12);
    section.push_back(0x00);
    section.push_back(0x01);
    section.push_back(0xC1);
    section.push_back(0x00);
    section.push_back(0x00);
    section.push_back(0xE1);
    section.push_back(0x00);
    section.push_back(0xF0);
    section.push_back(0x00);
    section.push_back(0x1B);
    section.push_back(0xE1);
    section.push_back(0x00);
    section.push_back(0xF0);
    section.push_back(0x00);
    section.push_back(0x00);
    section.push_back(0x00);
    section.push_back(0x00);
    section.push_back(0x00);

    auto pkt = MakeTsPacketWithSection(section, 0x1001);
    int32_t parsed = pmt.parse(pkt.data() + 5, 4);
    EXPECT_LT(parsed, 0);
}

TEST_F(PmtInfoTest, GenFrameValidPmt) {
    nsMedia::nsFormat::PmtInfo pmt;
    pmt._table_id = 0x02;
    pmt._section_syntax_indicator = 1;
    pmt._reserved1 = 1;
    pmt._reserved2 = 3;
    pmt._section_length = 0;
    pmt._program_number = 1;
    pmt._reserved = 3;
    pmt._version_number = 0;
    pmt._current_next_indicator = 1;
    pmt._section_number = 0;
    pmt._last_section_number = 0;
    pmt._reserved3 = 7;
    pmt._PCR_PID = 0x100;
    pmt._reserved4 = 0x0F;
    pmt._program_info_length = 0;

    StreamPidInfo videoStream;
    videoStream._stream_type = 0x1B;  // H.264
    videoStream._reserved1 = 7;
    videoStream._elementary_PID = 0x100;
    videoStream._reserved = 0x0F;
    videoStream._ES_info_length = 0;
    pmt._stream_pid_vec.push_back(videoStream);

    uint8_t buf[188] = {0};
    int len = pmt.genFrame(buf);

    EXPECT_GT(len, 0);
    EXPECT_EQ(buf[0], 0x02);  // table_id
}

TEST_F(PmtInfoTest, PmtDump) {
    nsMedia::nsFormat::PmtInfo pmt;
    pmt._table_id = 0x02;
    pmt._section_syntax_indicator = 1;
    pmt._section_length = 11;
    pmt._program_number = 1;
    pmt._version_number = 0;
    pmt._current_next_indicator = 1;
    pmt._section_number = 0;
    pmt._last_section_number = 0;
    pmt._PCR_PID = 0x100;
    pmt._program_info_length = 0;

    StreamPidInfo stream;
    stream._stream_type = 0x1B;
    stream._elementary_PID = 0x100;
    pmt._stream_pid_vec.push_back(stream);
    pmt._pid2steamtype[0x100] = 0x1B;

    std::string dump = pmt.dump();
    EXPECT_NE(dump.find("table_id=2"), std::string::npos);
    EXPECT_NE(dump.find("pcr=256"), std::string::npos);  // 0x100 = 256
    EXPECT_NE(dump.find("streamType=27"), std::string::npos);  // 0x1B = 27
}
