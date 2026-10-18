#include <gtest/gtest.h>
#include "TsPub.h"
#include "MpegtsPub.hpp"
#include <cstring>

using namespace nsMedia::nsFormat;

class AdaptationFieldTest : public ::testing::Test {
protected:
    // Create adaptation field bytes with PCR
    std::vector<uint8_t> CreateAdaptationFieldWithPcr(uint64_t pcrBase, uint16_t pcrExt) {
        std::vector<uint8_t> af;
        af.push_back(7);  // adaptation_field_length = 7 (1 byte flags + 6 bytes PCR)

        // Flags
        af.push_back(0x10);  // PCR_flag = 1, others = 0

        // PCR: 6 bytes per ISO/IEC 13818-1:
        // 33 bits base + 6 reserved bits + 9 bits extension
        uint8_t pcrBuf[6] = {0};
        pcrBuf[0] = static_cast<uint8_t>((pcrBase >> 25));
        pcrBuf[1] = static_cast<uint8_t>((pcrBase >> 17));
        pcrBuf[2] = static_cast<uint8_t>((pcrBase >> 9));
        pcrBuf[3] = static_cast<uint8_t>((pcrBase >> 1));
        pcrBuf[4] = static_cast<uint8_t>(((pcrBase & 0x01) << 7) | ((pcrExt >> 8) & 0x01));
        pcrBuf[5] = static_cast<uint8_t>(pcrExt & 0xFF);

        af.insert(af.end(), pcrBuf, pcrBuf + 6);

        return af;
    }

    std::vector<uint8_t> CreateAdaptationFieldEmpty() {
        std::vector<uint8_t> af;
        af.push_back(0);  // adaptation_field_length = 0
        return af;
    }

    std::vector<uint8_t> CreateAdaptationFieldWithFlags(
        bool discontinuity = false,
        bool randomAccess = false,
        bool priority = false,
        bool pcr = false,
        bool opcr = false,
        bool splicing = false,
        bool privateData = false,
        bool extension = false) {
        std::vector<uint8_t> af;
        uint8_t length = 1;  // At least the flags byte
        if (pcr) length += 6;
        if (opcr) length += 6;
        if (splicing) length += 1;
        if (privateData) length += 1 + 10;  // length byte + 10 bytes
        if (extension) length += 2;  // extension length byte + at least 1 byte

        af.push_back(length);

        uint8_t flags = 0;
        flags |= (discontinuity ? 1 : 0) << 7;
        flags |= (randomAccess ? 1 : 0) << 6;
        flags |= (priority ? 1 : 0) << 5;
        flags |= (pcr ? 1 : 0) << 4;
        flags |= (opcr ? 1 : 0) << 3;
        flags |= (splicing ? 1 : 0) << 2;
        flags |= (privateData ? 1 : 0) << 1;
        flags |= (extension ? 1 : 0) << 0;
        af.push_back(flags);

        return af;
    }
};

TEST_F(AdaptationFieldTest, ParseEmptyAdaptationField) {
    auto afData = CreateAdaptationFieldEmpty();

    AdaptationField af;
    int32_t parsed = af.parse(afData.data());

    EXPECT_EQ(parsed, 1);
    EXPECT_EQ(af._adaptation_field_length, 0);
    EXPECT_EQ(af._discontinuity_indicator, 0);
    EXPECT_EQ(af._random_access_indicator, 0);
    EXPECT_EQ(af._PCR_flag, 0);
}

TEST_F(AdaptationFieldTest, ParseWithPCR) {
    uint64_t expectedPcrBase = 0x0E1008;
    uint16_t expectedPcrExt = 0x123;
    auto afData = CreateAdaptationFieldWithPcr(expectedPcrBase, expectedPcrExt);

    AdaptationField af;
    int32_t parsed = af.parse(afData.data());

    EXPECT_EQ(parsed, 8);  // 1 byte length + 1 byte flags + 6 bytes PCR
    EXPECT_EQ(af._adaptation_field_length, 7);
    EXPECT_EQ(af._PCR_flag, 1);
    EXPECT_EQ(af._program_clock_reference_base, expectedPcrBase);
    EXPECT_EQ(af._program_clock_reference_extension, expectedPcrExt);
}

TEST_F(AdaptationFieldTest, ParseWithDiscontinuityAndRandomAccess) {
    std::vector<uint8_t> afData;
    afData.push_back(1);  // length = 1
    afData.push_back(0xC0);  // discontinuity=1, random_access=1, others=0

    AdaptationField af;
    int32_t parsed = af.parse(afData.data());

    EXPECT_EQ(parsed, 2);
    EXPECT_EQ(af._discontinuity_indicator, 1);
    EXPECT_EQ(af._random_access_indicator, 1);
    EXPECT_EQ(af._random_access_indicator, 1);
    EXPECT_EQ(af._elementary_stream_priority_indicator, 0);
    EXPECT_EQ(af._PCR_flag, 0);
}

TEST_F(AdaptationFieldTest, GenFrameEmpty) {
    AdaptationField af;
    af._adaptation_field_length = 0;

    uint8_t buf[188] = {0};
    af.genFrame(buf);

    EXPECT_EQ(buf[0], 0);
}

TEST_F(AdaptationFieldTest, GenFrameWithPCR) {
    AdaptationField af;
    af._adaptation_field_length = 7;
    af._PCR_flag = 1;
    af._program_clock_reference_base = 0x0E1008;
    af._program_clock_reference_extension = 0x123;

    uint8_t buf[8] = {0};
    af.genFrame(buf);

    EXPECT_EQ(buf[0], 7);  // length
    EXPECT_EQ(buf[1] & 0x10, 0x10);  // PCR_flag set

    // Verify PCR encoding
    // This is a round-trip test - we parse what we generate
    AdaptationField parsed;
    parsed.parse(buf);

    EXPECT_EQ(parsed._adaptation_field_length, 7);
    EXPECT_EQ(parsed._PCR_flag, 1);
    EXPECT_EQ(parsed._program_clock_reference_base, af._program_clock_reference_base);
    EXPECT_EQ(parsed._program_clock_reference_extension, af._program_clock_reference_extension);
}

TEST_F(AdaptationFieldTest, GenFrameWithFlags) {
    AdaptationField af;
    af._adaptation_field_length = 1;
    af._discontinuity_indicator = 1;
    af._random_access_indicator = 1;
    af._elementary_stream_priority_indicator = 1;

    uint8_t buf[2] = {0};
    af.genFrame(buf);

    EXPECT_EQ(buf[0], 1);  // length
    EXPECT_EQ(buf[1], 0xE0);  // 1110 0000
}

TEST_F(AdaptationFieldTest, Dump) {
    AdaptationField af;
    af._adaptation_field_length = 7;
    af._discontinuity_indicator = 1;
    af._random_access_indicator = 1;
    af._PCR_flag = 1;
    af._program_clock_reference_base = 0x0E1008;
    af._program_clock_reference_extension = 0x100;

    std::string dump = af.dump();
    EXPECT_NE(dump.find("length=7"), std::string::npos);
    EXPECT_NE(dump.find("discontinuity_indicator=1"), std::string::npos);
    EXPECT_NE(dump.find("random_access_indicator=1"), std::string::npos);
    EXPECT_NE(dump.find("PCR_flag=1"), std::string::npos);
}

TEST_F(AdaptationFieldTest, PCREncodingDecoding) {
    // Test that PCR encoding/decoding is correct
    uint64_t originalPcrBase = 935936;  // Example PCR base value
    uint16_t originalPcrExt = 0;        // Example PCR extension

    auto afData = CreateAdaptationFieldWithPcr(originalPcrBase, originalPcrExt);

    AdaptationField af;
    af.parse(afData.data());

    EXPECT_EQ(af._program_clock_reference_base, originalPcrBase);
    EXPECT_EQ(af._program_clock_reference_extension, originalPcrExt);
}

TEST_F(AdaptationFieldTest, RoundTripWithAllFlags) {
    AdaptationField original;
    original._adaptation_field_length = 1;  // Just flags byte
    original._discontinuity_indicator = 1;
    original._random_access_indicator = 1;
    original._elementary_stream_priority_indicator = 0;
    original._PCR_flag = 0;
    original._OPCR_flag = 0;
    original._splicing_point_flag = 0;
    original._transport_private_data_flag = 0;
    original._adaptation_field_extension_flag = 0;

    uint8_t buf[188] = {0};
    original.genFrame(buf);

    AdaptationField parsed;
    parsed.parse(buf);

    EXPECT_EQ(parsed._discontinuity_indicator, original._discontinuity_indicator);
    EXPECT_EQ(parsed._random_access_indicator, original._random_access_indicator);
    EXPECT_EQ(parsed._elementary_stream_priority_indicator, original._elementary_stream_priority_indicator);
    EXPECT_EQ(parsed._PCR_flag, original._PCR_flag);
}

// Test the inline helper functions from TsPub.h
TEST(TsInlineHelpers, TransportError) {
    uint8_t pkt[4] = {0x47, 0x80, 0x00, 0x00};
    EXPECT_TRUE(ts_get_transporterror(pkt));

    pkt[1] = 0x00;
    EXPECT_FALSE(ts_get_transporterror(pkt));
}

TEST(TsInlineHelpers, UnitStart) {
    uint8_t pkt[4] = {0x47, 0x40, 0x00, 0x00};
    EXPECT_TRUE(ts_get_unitstart(pkt));

    pkt[1] = 0x00;
    EXPECT_FALSE(ts_get_unitstart(pkt));
}

TEST(TsInlineHelpers, TransportPriority) {
    uint8_t pkt[4] = {0x47, 0x20, 0x00, 0x00};
    EXPECT_TRUE(ts_get_transportpriority(pkt));

    pkt[1] = 0x00;
    EXPECT_FALSE(ts_get_transportpriority(pkt));
}

TEST(TsInlineHelpers, PIDExtraction) {
    uint8_t pkt[4] = {0x47, 0x41, 0x00, 0x00};  // PUSI=1, PID = 0x100
    EXPECT_EQ(ts_get_pid(pkt), 0x100);

    pkt[1] = 0x00;
    pkt[2] = 0x00;
    EXPECT_EQ(ts_get_pid(pkt), 0x0000);

    pkt[1] = 0x1F;
    pkt[2] = 0xFF;
    EXPECT_EQ(ts_get_pid(pkt), 0x1FFF);  // Max PID
}

TEST(TsInlineHelpers, ScramblingControl) {
    uint8_t pkt[4] = {0x47, 0x00, 0x00, 0x00};  // Not scrambled
    EXPECT_EQ(ts_get_scrambling(pkt), 0);

    pkt[3] = 0x40;  // Scrambled
    EXPECT_EQ(ts_get_scrambling(pkt), 1);

    pkt[3] = 0x80;
    EXPECT_EQ(ts_get_scrambling(pkt), 2);

    pkt[3] = 0xC0;
    EXPECT_EQ(ts_get_scrambling(pkt), 3);
}

TEST(TsInlineHelpers, HasAdaptation) {
    uint8_t pkt[4] = {0x47, 0x00, 0x00, 0x20};
    EXPECT_TRUE(ts_has_adaptation(pkt));

    pkt[3] = 0x00;
    EXPECT_FALSE(ts_has_adaptation(pkt));

    pkt[3] = 0x30;  // Has both adaptation and payload
    EXPECT_TRUE(ts_has_adaptation(pkt));
}

TEST(TsInlineHelpers, HasPayload) {
    uint8_t pkt[4] = {0x47, 0x00, 0x00, 0x10};
    EXPECT_TRUE(ts_has_payload(pkt));

    pkt[3] = 0x00;
    EXPECT_FALSE(ts_has_payload(pkt));

    pkt[3] = 0x20;  // Adaptation only
    EXPECT_FALSE(ts_has_payload(pkt));

    pkt[3] = 0x30;  // Both
    EXPECT_TRUE(ts_has_payload(pkt));
}
