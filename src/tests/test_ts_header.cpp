#include <gtest/gtest.h>
#include "TsPub.h"
#include "MpegtsPub.hpp"
#include <cstring>

using namespace nsMedia::nsFormat;

TEST(TsHeaderTest, ParseValidTsHeader) {
    // Construct a valid TS header (sync byte 0x47, PID 0x100, payload start, no adaptation)
    // PID 0x100 = 256 decimal = 0b1 0000 0000
    // PID high 5 bits = 0b00001 = 0x01, PID low 8 bits = 0x00
    // byte[1] = PUSI(0x40) | PID_high(0x01) = 0x41
    // byte[2] = PID_low(0x00)
    uint8_t ts_packet[188] = {0};
    ts_packet[0] = 0x47;  // sync byte
    ts_packet[1] = 0x41;  // PUSI + PID high = 0x40 | 0x01
    ts_packet[2] = 0x00;  // PID low byte
    ts_packet[3] = 0x10;  // adaptation field control (01 = payload only) + CC=0
    ts_packet[4] = 0x00;  // first payload byte

    TsHeader header;
    header.parse(ts_packet);

    EXPECT_EQ(header._sync_byte, 0x47);
    EXPECT_EQ(header._transport_error_indicator, 0);
    EXPECT_EQ(header._payload_unit_start_indicator, 1);
    EXPECT_EQ(header._transport_priority, 0);
    EXPECT_EQ(header._PID, 0x100);
    EXPECT_EQ(header._transport_scrambling_control, 0);
    EXPECT_EQ(header._adaptation_field_control, 1);  // 01 = payload only
    EXPECT_EQ(header._continuity_counter, 0);
}

TEST(TsHeaderTest, ParseWithAdaptationField) {
    // TS packet with adaptation field (adaptation_field_control = 11)
    // PID 0x100 = 256 = 0b1 0000 0000, high 5 bits = 0x01, low 8 bits = 0x00
    uint8_t ts_packet[188] = {0};
    ts_packet[0] = 0x47;
    ts_packet[1] = 0x41;  // PUSI(0x40) + PID high (0x01)
    ts_packet[2] = 0x00;  // PID low byte
    ts_packet[3] = 0x30;  // adaptation field control = 11 (has adaptation + payload)
    ts_packet[4] = 0x00;  // adaptation field length = 0

    TsHeader header;
    header.parse(ts_packet);

    EXPECT_EQ(header._sync_byte, 0x47);
    EXPECT_EQ(header._payload_unit_start_indicator, 1);
    EXPECT_EQ(header._transport_priority, 0);
    EXPECT_EQ(header._PID, 0x100);
    EXPECT_EQ(header._adaptation_field_control, 3);  // 11 = adaptation + payload
    EXPECT_TRUE(header.b_has_adaptation_field());
}

TEST(TsHeaderTest, ParsePATPacket) {
    // PAT packet has PID 0x0000
    uint8_t ts_packet[188] = {0};
    ts_packet[0] = 0x47;
    ts_packet[1] = 0x40;  // payload unit start
    ts_packet[2] = 0x00;  // PID high = 0
    ts_packet[3] = 0x00;  // PID low = 0, adaptation = 01

    TsHeader header;
    header.parse(ts_packet);

    EXPECT_EQ(header._PID, 0x0000);
}

TEST(TsHeaderTest, ParsePMTPacket) {
    // PMT packet has PID 0x1001
    uint8_t ts_packet[188] = {0};
    ts_packet[0] = 0x47;
    // For PID 0x1001 = 4097: high 5 bits = 0x10, so byte[1] = 0x40 | 0x10 = 0x50
    ts_packet[1] = 0x50;  // PUSI + PID high = 0x10
    ts_packet[2] = 0x01;  // PID low byte = 0x01
    ts_packet[3] = 0x01;  // adaptation field control = 01 (payload only)

    TsHeader header;
    header.parse(ts_packet);

    EXPECT_EQ(header._PID, 0x1001);
}

TEST(TsHeaderTest, ParseContinuityCounter) {
    uint8_t ts_packet[188] = {0};
    ts_packet[0] = 0x47;
    ts_packet[1] = 0x00;
    ts_packet[2] = 0x20;
    ts_packet[3] = 0x1F;  // continuity counter = 0xF

    TsHeader header;
    header.parse(ts_packet);

    EXPECT_EQ(header._continuity_counter, 0xF);
}

TEST(TsHeaderTest, GenFrameRoundTrip) {
    TsHeader header;
    header._sync_byte = 0x47;
    header._transport_error_indicator = 0;
    header._payload_unit_start_indicator = 1;
    header._transport_priority = 0;
    header._PID = 0x100;
    header._transport_scrambling_control = 0;
    header._adaptation_field_control = 1;
    header._continuity_counter = 5;

    uint8_t buf[4] = {0};
    header.genFrame(buf);

    TsHeader parsed;
    parsed.parse(buf);

    EXPECT_EQ(parsed._sync_byte, header._sync_byte);
    EXPECT_EQ(parsed._payload_unit_start_indicator, header._payload_unit_start_indicator);
    EXPECT_EQ(parsed._PID, header._PID);
    EXPECT_EQ(parsed._transport_scrambling_control, header._transport_scrambling_control);
    EXPECT_EQ(parsed._adaptation_field_control, header._adaptation_field_control);
    EXPECT_EQ(parsed._continuity_counter, header._continuity_counter);
}

TEST(TsHeaderTest, InlineHelpers) {
    // For PID 0x100: byte[1] = 0x41, byte[2] = 0x00
    // byte[3] = 0x11 means adaptation=01 (has payload only), CC=1
    uint8_t ts_packet[4] = {0x47, 0x41, 0x00, 0x11};

    EXPECT_FALSE(ts_get_transporterror(ts_packet));  // bit 15 of byte 1 is 0
    EXPECT_TRUE(ts_get_unitstart(ts_packet));  // 0x41 & 0x40
    EXPECT_FALSE(ts_get_transportpriority(ts_packet));  // 0x41 & 0x20 = 0
    EXPECT_EQ(ts_get_pid(ts_packet), 0x100);  // (0x41 & 0x1f) << 8 | 0x00 = 0x0100
    EXPECT_EQ(ts_get_scrambling(ts_packet), 0);
    EXPECT_FALSE(ts_has_adaptation(ts_packet));  // 0x11 & 0x20 = 0
    EXPECT_TRUE(ts_has_payload(ts_packet));  // 0x11 & 0x10
}

TEST(TsHeaderTest, Dump) {
    TsHeader header;
    header._sync_byte = 0x47;
    header._transport_error_indicator = 0;
    header._payload_unit_start_indicator = 1;
    header._transport_priority = 0;
    header._PID = 0x100;
    header._transport_scrambling_control = 0;
    header._adaptation_field_control = 1;
    header._continuity_counter = 0;

    std::string dump = header.dump();
    EXPECT_NE(dump.find("sync=47"), std::string::npos);
    EXPECT_NE(dump.find("PID=256"), std::string::npos);  // 0x100 = 256
}
