#include <gtest/gtest.h>
#include "MpegtsPub.hpp"
#include "TsPub.h"
#include <cstring>

using namespace nsMedia;
using namespace nsMedia::nsFormat;

TEST(MpegtsPubTest, GetMediaInfoByStreamtypeH264) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(STREAM_TYPE_VIDEO_H264, media_type, codec_type);

    EXPECT_EQ(ret, 0);
    EXPECT_EQ(media_type, MEDIA_VIDEO_TYPE);
    EXPECT_EQ(codec_type, MEDIA_CODEC_H264);
}

TEST(MpegtsPubTest, GetMediaInfoByStreamtypeH265) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(STREAM_TYPE_VIDEO_HEVC, media_type, codec_type);

    EXPECT_EQ(ret, 0);
    EXPECT_EQ(media_type, MEDIA_VIDEO_TYPE);
    EXPECT_EQ(codec_type, MEDIA_CODEC_H265);
}

TEST(MpegtsPubTest, GetMediaInfoByStreamtypeAAC) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(STREAM_TYPE_AUDIO_AAC, media_type, codec_type);

    EXPECT_EQ(ret, 0);
    EXPECT_EQ(media_type, MEDIA_AUDIO_TYPE);
    EXPECT_EQ(codec_type, MEDIA_CODEC_AAC);
}

TEST(MpegtsPubTest, GetMediaInfoByStreamtypeMPEG1Video) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(STREAM_TYPE_VIDEO_MPEG1, media_type, codec_type);

    EXPECT_EQ(ret, -1);  // Not supported
}

TEST(MpegtsPubTest, GetMediaInfoByStreamtypeMPEG2Video) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(STREAM_TYPE_VIDEO_MPEG2, media_type, codec_type);

    EXPECT_EQ(ret, -1);
}

TEST(MpegtsPubTest, GetMediaInfoByStreamtypeMPEG1Audio) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(STREAM_TYPE_AUDIO_MPEG1, media_type, codec_type);

    EXPECT_EQ(ret, -1);
}

TEST(MpegtsPubTest, GetMediaInfoByStreamtypeMPEG2Audio) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(STREAM_TYPE_AUDIO_MPEG2, media_type, codec_type);

    EXPECT_EQ(ret, -1);
}

TEST(MpegtsPubTest, GetMediaInfoByStreamtypeAC3) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(STREAM_TYPE_AUDIO_AC3, media_type, codec_type);

    EXPECT_EQ(ret, -1);  // Not supported
}

TEST(MpegtsPubTest, GetMediaInfoByStreamtypeDTS) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(STREAM_TYPE_AUDIO_DTS, media_type, codec_type);

    EXPECT_EQ(ret, -1);
}

TEST(MpegtsPubTest, GetMediaInfoByStreamtypeEAC3) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(STREAM_TYPE_AUDIO_EAC3, media_type, codec_type);

    EXPECT_EQ(ret, -1);
}

TEST(MpegtsPubTest, GetMediaInfoByStreamtypeInvalid) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(0xFF, media_type, codec_type);

    EXPECT_EQ(ret, -1);
}

TEST(MpegtsPubTest, GetMediaInfoByStreamtypePrivateData) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(STREAM_TYPE_PRIVATE_DATA, media_type, codec_type);

    EXPECT_EQ(ret, -1);
}

TEST(MpegtsPubTest, GetMediaInfoByStreamtypeAAC_LATM) {
    MEDIA_PKT_TYPE media_type;
    MEDIA_CODEC_TYPE codec_type;

    int ret = get_media_info_by_streamtype(STREAM_TYPE_AUDIO_AAC_LATM, media_type, codec_type);

    EXPECT_EQ(ret, -1);
}

// Test GetNaluTypePos function
TEST(MpegtsPubTest, GetNaluTypePosWithStartCode3) {
    uint8_t data[] = {0x00, 0x00, 0x01, 0x67};  // SPS NAL

    int pos = GetNaluTypePos(data);

    EXPECT_EQ(pos, 3);
}

TEST(MpegtsPubTest, GetNaluTypePosWithStartCode4) {
    uint8_t data[] = {0x00, 0x00, 0x00, 0x01, 0x67};  // SPS NAL with 4-byte start

    int pos = GetNaluTypePos(data);

    EXPECT_EQ(pos, 4);
}

TEST(MpegtsPubTest, GetNaluTypePosNoStartCode) {
    uint8_t data[] = {0x00, 0x00, 0x02, 0x67};  // No start code

    int pos = GetNaluTypePos(data);

    EXPECT_EQ(pos, -1);
}

TEST(MpegtsPubTest, GetNaluTypePosPartialMatch) {
    uint8_t data1[] = {0x00, 0x00, 0x02, 0x01};  // Not a start code
    EXPECT_EQ(GetNaluTypePos(data1), -1);

    uint8_t data2[] = {0x00, 0x00, 0x00};  // Incomplete
    EXPECT_EQ(GetNaluTypePos(data2), -1);
}

// Test stream type constants
TEST(MpegtsPubTest, StreamTypeConstants) {
    EXPECT_EQ(STREAM_TYPE_VIDEO_MPEG1, 0x01);
    EXPECT_EQ(STREAM_TYPE_VIDEO_MPEG2, 0x02);
    EXPECT_EQ(STREAM_TYPE_AUDIO_MPEG1, 0x03);
    EXPECT_EQ(STREAM_TYPE_AUDIO_MPEG2, 0x04);
    EXPECT_EQ(STREAM_TYPE_PRIVATE_SECTION, 0x05);
    EXPECT_EQ(STREAM_TYPE_PRIVATE_DATA, 0x06);
    EXPECT_EQ(STREAM_TYPE_AUDIO_AAC, 0x0F);
    EXPECT_EQ(STREAM_TYPE_VIDEO_MPEG4, 0x10);
    EXPECT_EQ(STREAM_TYPE_AUDIO_AAC_LATM, 0x11);
    EXPECT_EQ(STREAM_TYPE_VIDEO_H264, 0x1B);
    EXPECT_EQ(STREAM_TYPE_VIDEO_HEVC, 0x24);
    EXPECT_EQ(STREAM_TYPE_VIDEO_CAVS, 0x42);
    EXPECT_EQ(STREAM_TYPE_VIDEO_VC1, 0xEA);
    EXPECT_EQ(STREAM_TYPE_VIDEO_DIRAC, 0xD1);
    EXPECT_EQ(STREAM_TYPE_AUDIO_AC3, 0x81);
    EXPECT_EQ(STREAM_TYPE_AUDIO_DTS, 0x82);
    EXPECT_EQ(STREAM_TYPE_AUDIO_TRUEHD, 0x83);
    EXPECT_EQ(STREAM_TYPE_AUDIO_EAC3, 0x87);
}

// Test PAT table ID constants
TEST(MpegtsPubTest, PATTableIdConstants) {
    EXPECT_EQ(PAT_TID_PAS, 0x00);
    EXPECT_EQ(PAT_TID_CAS, 0x01);
    EXPECT_EQ(PAT_TID_PMS, 0x02);
    EXPECT_EQ(PAT_TID_SDS, 0x03);
    EXPECT_EQ(PAT_TID_MPEG4_scene, 0x04);
    EXPECT_EQ(PAT_TID_MPEG4_object, 0x05);
    EXPECT_EQ(PAT_TID_META, 0x06);
    EXPECT_EQ(PAT_TID_IPMP, 0x07);
    EXPECT_EQ(PAT_TID_H222, 0x08);
    EXPECT_EQ(PAT_TID_USER, 0x40);
    EXPECT_EQ(PAT_TID_SDT, 0x42);
    EXPECT_EQ(PAT_TID_Forbidden, 0xFF);
}

// Test PES stream ID constants
TEST(MpegtsPubTest, PESStreamIdConstants) {
    EXPECT_EQ(PES_SID_SUB, 0x20);
    EXPECT_EQ(PES_SID_AC3, 0x80);
    EXPECT_EQ(PES_SID_DTS, 0x88);
    EXPECT_EQ(PES_SID_LPCM, 0xA0);
    EXPECT_EQ(PES_SID_EXTENSION, 0xB7);
    EXPECT_EQ(PES_SID_END, 0xB9);
    EXPECT_EQ(PES_SID_START, 0xBA);
    EXPECT_EQ(PES_SID_SYS, 0xBB);
    EXPECT_EQ(PES_SID_PSM, 0xBC);
    EXPECT_EQ(PES_SID_PRIVATE_1, 0xBD);
    EXPECT_EQ(PES_SID_PADDING, 0xBE);
    EXPECT_EQ(PES_SID_AUDIO, 0xC0);
    EXPECT_EQ(PES_SID_VIDEO, 0xE0);
    EXPECT_EQ(PES_SID_ECM, 0xF0);
    EXPECT_EQ(PES_SID_EMM, 0xF1);
    EXPECT_EQ(PES_SID_PSD, 0xFF);
}

// Test TS packet size constant
TEST(MpegtsPubTest, TSPacketSize) {
    EXPECT_EQ(TS_PACKET_SIZE, 188);
}

// Test PatInfo structure
TEST(MpegtsPubTest, PatInfoStructure) {
    nsMedia::PatInfo pat;
    pat._table_id = 0x00;
    pat._section_syntax_indicator = 1;
    pat._reserved0 = 0;
    pat._reserved1 = 3;
    pat._section_length = 13;
    pat._transport_stream_id = 1;
    pat._reserved3 = 3;
    pat._version_number = 0;
    pat._current_next_indicator = 1;
    pat._section_number = 0;
    pat._last_section_number = 0;

    PID_INFO info;
    info._program_number = 1;
    info._pid = 0x1001;
    info._network_id = 0;
    pat._pid_vec.push_back(info);

    EXPECT_EQ(pat._pid_vec.size(), 1);
    EXPECT_EQ(pat._pid_vec[0]._program_number, 1);
    EXPECT_EQ(pat._pid_vec[0]._pid, 0x1001);
}

// Test PmtInfo structure
TEST(MpegtsPubTest, PmtInfoStructure) {
    nsMedia::PmtInfo pmt;
    pmt._table_id = 0x02;
    pmt._section_syntax_indicator = 1;
    pmt._reserved1 = 1;
    pmt._reserved2 = 3;
    pmt._section_length = 11;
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

    STREAM_PID_INFO streamInfo;
    streamInfo._stream_type = 0x1B;
    streamInfo._reserved1 = 7;
    streamInfo._elementary_PID = 0x100;
    streamInfo._reserved = 0x0F;
    streamInfo._ES_info_length = 0;
    pmt._stream_pid_vec.push_back(streamInfo);
    pmt._pid2steamtype[0x100] = 0x1B;

    EXPECT_EQ(pmt._stream_pid_vec.size(), 1);
    EXPECT_EQ(pmt._pid2steamtype[0x100], 0x1B);
}

// Test AdaptationField structure
TEST(MpegtsPubTest, AdaptationFieldStructure) {
    nsMedia::AdaptationField af;
    af._adaptation_field_length = 0;
    af._discontinuity_indicator = 0;
    af._random_access_indicator = 1;
    af._elementary_stream_priority_indicator = 0;
    af._PCR_flag = 1;
    af._OPCR_flag = 0;
    af._splicing_point_flag = 0;
    af._transport_private_data_flag = 0;
    af._adaptation_field_extension_flag = 0;
    af._program_clock_reference_base = 935936;
    af._program_clock_reference_extension = 0;

    EXPECT_EQ(af._random_access_indicator, 1);
    EXPECT_EQ(af._PCR_flag, 1);
    EXPECT_EQ(af._program_clock_reference_base, 935936);
}

// Test TsHeader structure
TEST(MpegtsPubTest, TsHeaderStructure) {
    nsMedia::TsHeader hdr;
    hdr._sync_byte = 0x47;
    hdr._transport_error_indicator = 0;
    hdr._payload_unit_start_indicator = 1;
    hdr._transport_priority = 0;
    hdr._PID = 0x100;
    hdr._transport_scrambling_control = 0;
    hdr._adaptation_field_control = 1;
    hdr._continuity_counter = 0;

    EXPECT_EQ(hdr._sync_byte, 0x47);
    EXPECT_EQ(hdr._PID, 0x100);
    EXPECT_EQ(hdr._adaptation_field_control, 1);
}
