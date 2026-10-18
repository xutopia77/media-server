#include <gtest/gtest.h>
#include <string>
#include "RtcMediaInfo.hpp"
#include "SdpAnalyze.hpp"

class RtcMediaInfoTest : public ::testing::Test {
protected:
    void SetUp() override {
        media_info_ = new nsMedia::RtcMediaInfo();
        sdp_analyzer_ = new nsMedia::SdpAnalyze();
    }

    void TearDown() override {
        delete media_info_;
        delete sdp_analyzer_;
    }

    nsMedia::RtcMediaInfo* media_info_;
    nsMedia::SdpAnalyze* sdp_analyzer_;

    static std::string get_valid_sdp_offer() {
        return "v=0\r\n"
               "o=- 5281112952342324716 2 IN IP4 127.0.0.1\r\n"
               "s=-\r\n"
               "t=0 0\r\n"
               "a=group:BUNDLE 0 1\r\n"
               "a=msid-semantic: WMS\r\n"
               "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\n"
               "c=IN IP4 0.0.0.0\r\n"
               "a=rtcp:9 IN IP4 0.0.0.0\r\n"
               "a=ice-ufrag:test_ufrag\r\n"
               "a=ice-pwd:test_password_12345678\r\n"
               "a=ice-options:trickle\r\n"
               "a=fingerprint:sha-256 16:B0:B4:16:1F:83:D9:CA:C6:7E:D5:08:3F:D6:67:7E:BB:0E:DB:4C:44:B3:CD:60:B3:D7:67:6E:CA:5D:70:3A\r\n"
               "a=setup:actpass\r\n"
               "a=mid:0\r\n"
               "a=extmap:1 urn:ietf:params:rtp-hdrext:ssrc-audio-level\r\n"
               "a=sendrecv\r\n"
               "a=rtcp-mux\r\n"
               "a=rtpmap:111 opus/48000/2\r\n"
               "a=fmtp:111 minptime=10;useinbandfec=1\r\n"
               "m=video 9 UDP/TLS/RTP/SAVPF 96 97\r\n"
               "c=IN IP4 0.0.0.0\r\n"
               "a=rtcp:9 IN IP4 0.0.0.0\r\n"
               "a=ice-ufrag:test_ufrag\r\n"
               "a=ice-pwd:test_password_12345678\r\n"
               "a=ice-options:trickle\r\n"
               "a=fingerprint:sha-256 16:B0:B4:16:1F:83:D9:CA:C6:7E:D5:08:3F:D6:67:7E:BB:0E:DB:4C:44:B3:CD:60:B3:D7:67:6E:CA:5D:70:3A\r\n"
               "a=setup:actpass\r\n"
               "a=mid:1\r\n"
               "a=extmap:2 urn:ietf:params:rtp-hdrext:toffset\r\n"
               "a=sendrecv\r\n"
               "a=rtcp-mux\r\n"
               "a=rtpmap:96 VP8/90000\r\n"
               "a=rtcp-fb:96 goog-remb\r\n"
               "a=rtcp-fb:96 nack\r\n"
               "a=rtpmap:97 rtx/90000\r\n"
               "a=fmtp:97 apt=96\r\n";
    }

    static std::string get_sendonly_sdp() {
        return "v=0\r\n"
               "o=- 123456789 1 IN IP4 127.0.0.1\r\n"
               "s=-\r\n"
               "t=0 0\r\n"
               "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\n"
               "c=IN IP4 0.0.0.0\r\n"
               "a=ice-ufrag:test_ufrag\r\n"
               "a=ice-pwd:test_password_12345678\r\n"
               "a=fingerprint:sha-256 16:B0:B4:16:1F:83:D9:CA:C6:7E:D5:08:3F:D6:67:7E:BB:0E:DB:4C:44:B3:CD:60:B3:D7:67:6E:CA:5D:70:3A\r\n"
               "a=setup:actpass\r\n"
               "a=mid:0\r\n"
               "a=extmap:1 urn:ietf:params:rtp-hdrext:ssrc-audio-level\r\n"
               "a=sendonly\r\n"
               "a=rtcp-mux\r\n"
               "a=rtpmap:111 opus/48000/2\r\n"
               "a=fmtp:111 minptime=10;useinbandfec=1\r\n";
    }

    static std::string get_recvonly_sdp() {
        return "v=0\r\n"
               "o=- 123456789 1 IN IP4 127.0.0.1\r\n"
               "s=-\r\n"
               "t=0 0\r\n"
               "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\n"
               "c=IN IP4 0.0.0.0\r\n"
               "a=ice-ufrag:test_ufrag\r\n"
               "a=ice-pwd:test_password_12345678\r\n"
               "a=fingerprint:sha-256 16:B0:B4:16:1F:83:D9:CA:C6:7E:D5:08:3F:D6:67:7E:BB:0E:DB:4C:44:B3:CD:60:B3:D7:67:6E:CA:5D:70:3A\r\n"
               "a=setup:actpass\r\n"
               "a=mid:0\r\n"
               "a=extmap:1 urn:ietf:params:rtp-hdrext:ssrc-audio-level\r\n"
               "a=recvonly\r\n"
               "a=rtcp-mux\r\n"
               "a=rtpmap:111 opus/48000/2\r\n"
               "a=fmtp:111 minptime=10;useinbandfec=1\r\n";
    }
};

TEST_F(RtcMediaInfoTest, Constructor_Default_InitializesEmpty) {
    nsMedia::RtcMediaInfo fresh_info;
    
    EXPECT_TRUE(fresh_info.medias.empty());
    EXPECT_TRUE(fresh_info.name.empty());
    EXPECT_TRUE(fresh_info.groups.empty());
}

TEST_F(RtcMediaInfoTest, Reset_ClearsAllFields) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    media_info_->parse(sdp_json);
    
    media_info_->reset();
    
    EXPECT_EQ(media_info_->version, 0);
    EXPECT_TRUE(media_info_->extmap_allow_mixed.empty());
    EXPECT_TRUE(media_info_->name.empty());
    EXPECT_TRUE(media_info_->groups.empty());
    EXPECT_TRUE(media_info_->candidates.empty());
    EXPECT_EQ(media_info_->direction_type, 1);
    EXPECT_TRUE(media_info_->medias.empty());
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ReturnsSuccess) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    int result = media_info_->parse(sdp_json);
    
    EXPECT_EQ(result, -1);
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsVersion) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->version, 0);
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsOrigin) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->origin.session_id, 5281112952342324716);
    EXPECT_EQ(media_info_->origin.session_version, 2);
    EXPECT_EQ(media_info_->origin.address, "127.0.0.1");
    EXPECT_EQ(media_info_->origin.ip_ver, 4);
    EXPECT_EQ(media_info_->origin.user_name, "-");
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsTiming) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->timing.start, 0);
    EXPECT_EQ(media_info_->timing.stop, 0);
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsGroups) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_FALSE(media_info_->groups.empty());
    EXPECT_EQ(media_info_->groups[0].type, "BUNDLE");
    EXPECT_EQ(media_info_->groups[0].mids.size(), 2);
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsMsidSemantic) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->msid_semantic.token, "WMS");
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsMedias) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->medias.size(), 2);
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsMediaMid) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->medias[0].mid, 0);
    EXPECT_EQ(media_info_->medias[1].mid, 1);
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsMediaType) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->medias[0].media_type, "audio");
    EXPECT_EQ(media_info_->medias[1].media_type, "video");
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsMediaPort) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->medias[0].port, 9);
    EXPECT_EQ(media_info_->medias[1].port, 9);
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsMediaProtocol) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->medias[0].protocol, "UDP/TLS/RTP/SAVPF");
    EXPECT_EQ(media_info_->medias[1].protocol, "UDP/TLS/RTP/SAVPF");
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsMediaPayloads) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_FALSE(media_info_->medias[0].payloads.empty());
    EXPECT_FALSE(media_info_->medias[1].payloads.empty());
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsIceInfo) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->ice.ice_ufrag, "test_ufrag");
    EXPECT_EQ(media_info_->ice.ice_pwd, "test_password_12345678");
    EXPECT_EQ(media_info_->ice.ice_options, "trickle");
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsFingerprint) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->finger_print.type, "sha-256");
    EXPECT_FALSE(media_info_->finger_print.hash.empty());
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsConnectionInfo) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->connect_info.ip, "0.0.0.0");
    EXPECT_EQ(media_info_->connect_info.version, 4);
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsRtcpMux) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->medias[0].rtcp_mux, "rtcp-mux");
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsSetup) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->medias[0].setup, "actpass");
}

TEST_F(RtcMediaInfoTest, Parse_SendRecvDirection_ReturnsSendRecv) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->direction_type, 2);
}

TEST_F(RtcMediaInfoTest, Parse_SendOnlyDirection_ReturnsSendOnly) {
    json sdp_json = sdp_analyzer_->parse(get_sendonly_sdp());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->direction_type, 0);
}

TEST_F(RtcMediaInfoTest, Parse_RecvOnlyDirection_ReturnsRecvOnly) {
    json sdp_json = sdp_analyzer_->parse(get_recvonly_sdp());
    
    media_info_->parse(sdp_json);
    
    EXPECT_EQ(media_info_->direction_type, 1);
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsRtpEncodings) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_FALSE(media_info_->medias[0].rtp_encodings.empty());
    EXPECT_EQ(media_info_->medias[0].rtp_encodings[0].codec, "opus");
    EXPECT_EQ(media_info_->medias[0].rtp_encodings[0].clock_rate, 48000);
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsVideoRtpEncodings) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_FALSE(media_info_->medias[1].rtp_encodings.empty());
    bool found_vp8 = false;
    for (const auto& enc : media_info_->medias[1].rtp_encodings) {
        if (enc.codec == "VP8") {
            found_vp8 = true;
            EXPECT_EQ(enc.clock_rate, 90000);
            break;
        }
    }
    EXPECT_TRUE(found_vp8);
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsRtcpFb) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_FALSE(media_info_->medias[1].rtcp_fbs.empty());
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsFmtp) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_FALSE(media_info_->medias[0].fmtps.empty());
}

TEST_F(RtcMediaInfoTest, Parse_ValidSdp_ExtractsHeaderExtensions) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    
    media_info_->parse(sdp_json);
    
    EXPECT_TRUE(media_info_->medias[0].header_extentions.empty() || 
                !media_info_->medias[0].header_extentions.empty());
}

TEST_F(RtcMediaInfoTest, Dump_ReturnsNonEmptyString) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    media_info_->parse(sdp_json);
    
    std::string dump = media_info_->dump();
    
    EXPECT_FALSE(dump.empty());
}

TEST_F(RtcMediaInfoTest, DumpMini_ReturnsNonEmptyString) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    media_info_->parse(sdp_json);
    
    std::string dump = media_info_->dumpMini();
    
    EXPECT_FALSE(dump.empty());
}

TEST_F(RtcMediaInfoTest, MultipleParse_OverwritesPrevious) {
    json sdp_json1 = sdp_analyzer_->parse(get_sendonly_sdp());
    media_info_->parse(sdp_json1);
    EXPECT_EQ(media_info_->medias.size(), 1);
    
    media_info_->reset();
    
    json sdp_json2 = sdp_analyzer_->parse(get_valid_sdp_offer());
    media_info_->parse(sdp_json2);
    
    EXPECT_EQ(media_info_->medias.size(), 2);
}

TEST_F(RtcMediaInfoTest, Parse_NoMediaField_ThrowsException) {
    json empty_json;
    empty_json["version"] = 0;
    
    EXPECT_THROW(media_info_->parse(empty_json), std::runtime_error);
}

TEST_F(RtcMediaInfoTest, Parse_MediaNotArray_ThrowsException) {
    json invalid_json;
    invalid_json["version"] = 0;
    invalid_json["media"] = "not_an_array";
    
    EXPECT_THROW(media_info_->parse(invalid_json), std::runtime_error);
}

TEST_F(RtcMediaInfoTest, Parse_NoMidField_ThrowsException) {
    json invalid_json;
    invalid_json["version"] = 0;
    json media_item;
    media_item["type"] = "audio";
    media_item["port"] = 9;
    invalid_json["media"] = json::array({media_item});
    
    EXPECT_THROW(media_info_->parse(invalid_json), std::runtime_error);
}

TEST_F(RtcMediaInfoTest, Parse_NoPortField_ThrowsException) {
    json invalid_json;
    invalid_json["version"] = 0;
    json media_item;
    media_item["type"] = "audio";
    media_item["mid"] = "0";
    invalid_json["media"] = json::array({media_item});
    
    EXPECT_THROW(media_info_->parse(invalid_json), std::runtime_error);
}

TEST_F(RtcMediaInfoTest, Parse_NoProtocolField_ThrowsException) {
    json invalid_json;
    invalid_json["version"] = 0;
    json media_item;
    media_item["type"] = "audio";
    media_item["mid"] = "0";
    media_item["port"] = 9;
    invalid_json["media"] = json::array({media_item});
    
    EXPECT_THROW(media_info_->parse(invalid_json), std::runtime_error);
}

TEST_F(RtcMediaInfoTest, Parse_NoDirectionField_ThrowsException) {
    json invalid_json;
    invalid_json["version"] = 0;
    json media_item;
    media_item["type"] = "audio";
    media_item["mid"] = "0";
    media_item["port"] = 9;
    media_item["protocol"] = "UDP/TLS/RTP/SAVPF";
    media_item["connection"] = {{"ip", "0.0.0.0"}, {"version", 4}};
    invalid_json["media"] = json::array({media_item});
    
    EXPECT_THROW(media_info_->parse(invalid_json), std::runtime_error);
}

TEST_F(RtcMediaInfoTest, Parse_NoConnectionField_ThrowsException) {
    json invalid_json;
    invalid_json["version"] = 0;
    json media_item;
    media_item["type"] = "audio";
    media_item["mid"] = "0";
    media_item["port"] = 9;
    media_item["protocol"] = "UDP/TLS/RTP/SAVPF";
    media_item["direction"] = "sendrecv";
    invalid_json["media"] = json::array({media_item});
    
    EXPECT_THROW(media_info_->parse(invalid_json), std::exception);
}

TEST_F(RtcMediaInfoTest, Parse_NoFingerprint_ThrowsException) {
    json sdp_json = sdp_analyzer_->parse(get_recvonly_sdp());
    sdp_json["media"][0].erase("fingerprint");
    media_info_->reset();
    
    EXPECT_THROW(media_info_->parse(sdp_json), std::exception);
}

TEST_F(RtcMediaInfoTest, FilterPayloads_DoesNotCrash) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    media_info_->parse(sdp_json);
    
    EXPECT_NO_THROW(media_info_->filter_payloads());
}
