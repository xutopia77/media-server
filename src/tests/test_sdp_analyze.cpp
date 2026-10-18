#include <gtest/gtest.h>
#include <string>
#include "SdpAnalyze.hpp"

class SdpAnalyzeTest : public ::testing::Test {
protected:
    void SetUp() override {
        sdp_analyzer_ = new nsMedia::SdpAnalyze();
    }

    void TearDown() override {
        delete sdp_analyzer_;
    }

    nsMedia::SdpAnalyze* sdp_analyzer_;

    static std::string get_valid_sdp_offer() {
        return "v=0\r\n"
               "o=- 5281112952342324716 2 IN IP4 127.0.0.1\r\n"
               "s=-\r\n"
               "t=0 0\r\n"
               "a=group:BUNDLE 0 1\r\n"
               "a=msid-semantic: WMS\r\n"
               "m=audio 9 UDP/TLS/RTP/SAVPF 111 103 104 9 0 8 106 105 13 110 112 113 126\r\n"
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
               "a=rtcp-fb:111 transport-cc\r\n"
               "a=fmtp:111 minptime=10;useinbandfec=1\r\n"
               "m=video 9 UDP/TLS/RTP/SAVPF 96 97 98 99 100 101 102 121 127 120 125 107 108 109 124 119 123 118 114 115 116\r\n"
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
               "a=rtcp-fb:96 transport-cc\r\n"
               "a=rtcp-fb:96 ccm fir\r\n"
               "a=rtcp-fb:96 nack\r\n"
               "a=rtcp-fb:96 nack pli\r\n";
    }

    static std::string get_minimal_sdp() {
        return "v=0\r\n"
               "o=- 123456789 1 IN IP4 127.0.0.1\r\n"
               "s=-\r\n"
               "t=0 0\r\n"
               "m=audio 9 UDP/TLS/RTP/SAVPF 111\r\n"
               "c=IN IP4 0.0.0.0\r\n"
               "a=mid:0\r\n"
               "a=rtpmap:111 opus/48000/2\r\n";
    }
};

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_ReturnsJson) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_FALSE(result.is_null());
    EXPECT_TRUE(result.is_object());
}

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_ContainsVersion) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result.contains("version"));
    EXPECT_EQ(result["version"], 0);
}

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_ContainsOrigin) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result.contains("origin"));
    EXPECT_TRUE(result["origin"].is_object());
    EXPECT_EQ(result["origin"]["sessionId"], 5281112952342324716);
    EXPECT_EQ(result["origin"]["sessionVersion"], 2);
}

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_ContainsMedia) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result.contains("media"));
    EXPECT_TRUE(result["media"].is_array());
    EXPECT_EQ(result["media"].size(), 2);
}

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_MediaHasCorrectType) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_EQ(result["media"][0]["type"], "audio");
    EXPECT_EQ(result["media"][1]["type"], "video");
}

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_MediaHasMid) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_EQ(result["media"][0]["mid"], "0");
    EXPECT_EQ(result["media"][1]["mid"], "1");
}

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_MediaHasPort) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_EQ(result["media"][0]["port"], 9);
    EXPECT_EQ(result["media"][1]["port"], 9);
}

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_MediaHasProtocol) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_EQ(result["media"][0]["protocol"], "UDP/TLS/RTP/SAVPF");
    EXPECT_EQ(result["media"][1]["protocol"], "UDP/TLS/RTP/SAVPF");
}

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_MediaHasPayloads) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result["media"][0].contains("payloads"));
    EXPECT_TRUE(result["media"][1].contains("payloads"));
}

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_MediaHasRtpmap) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result["media"][0].contains("rtp"));
    EXPECT_TRUE(result["media"][0]["rtp"].is_array());
}

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_MediaHasIceInfo) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result["media"][0].contains("iceUfrag"));
    EXPECT_TRUE(result["media"][0].contains("icePwd"));
    EXPECT_EQ(result["media"][0]["iceUfrag"], "test_ufrag");
    EXPECT_EQ(result["media"][0]["icePwd"], "test_password_12345678");
}

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_MediaHasFingerprint) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result["media"][0].contains("fingerprint"));
    EXPECT_TRUE(result["media"][0]["fingerprint"].is_object());
    EXPECT_EQ(result["media"][0]["fingerprint"]["type"], "sha-256");
}

TEST_F(SdpAnalyzeTest, Parse_ValidSdp_MediaHasDirection) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result["media"][0].contains("direction"));
    EXPECT_EQ(result["media"][0]["direction"], "sendrecv");
}

TEST_F(SdpAnalyzeTest, Parse_MinimalSdp_ReturnsJson) {
    std::string sdp = get_minimal_sdp();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_FALSE(result.is_null());
    EXPECT_TRUE(result.is_object());
    EXPECT_TRUE(result.contains("media"));
}

TEST_F(SdpAnalyzeTest, Parse_EmptySdp_ReturnsValidJson) {
    std::string sdp = "";
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_FALSE(result.is_null());
}

TEST_F(SdpAnalyzeTest, GetSdpJson_AfterParse_ReturnsSameResult) {
    std::string sdp = get_valid_sdp_offer();
    json parse_result = sdp_analyzer_->parse(sdp);
    
    json stored_result = sdp_analyzer_->get_sdpjson();
    
    EXPECT_EQ(parse_result, stored_result);
}

TEST_F(SdpAnalyzeTest, Encode_ValidJson_ReturnsSdpString) {
    std::string original_sdp = get_valid_sdp_offer();
    json parsed = sdp_analyzer_->parse(original_sdp);
    
    std::string encoded_sdp = sdp_analyzer_->encode(parsed);
    
    EXPECT_FALSE(encoded_sdp.empty());
    EXPECT_TRUE(encoded_sdp.find("v=0") != std::string::npos);
    EXPECT_TRUE(encoded_sdp.find("m=audio") != std::string::npos);
    EXPECT_TRUE(encoded_sdp.find("m=video") != std::string::npos);
}

TEST_F(SdpAnalyzeTest, Encode_ContainsVersion) {
    std::string original_sdp = get_valid_sdp_offer();
    json parsed = sdp_analyzer_->parse(original_sdp);
    
    std::string encoded_sdp = sdp_analyzer_->encode(parsed);
    
    EXPECT_TRUE(encoded_sdp.find("v=0") != std::string::npos);
}

TEST_F(SdpAnalyzeTest, Encode_ContainsOrigin) {
    std::string original_sdp = get_valid_sdp_offer();
    json parsed = sdp_analyzer_->parse(original_sdp);
    
    std::string encoded_sdp = sdp_analyzer_->encode(parsed);
    
    EXPECT_TRUE(encoded_sdp.find("o=-") != std::string::npos);
    EXPECT_TRUE(encoded_sdp.find("IN IP4") != std::string::npos);
}

TEST_F(SdpAnalyzeTest, Encode_ContainsMediaLines) {
    std::string original_sdp = get_valid_sdp_offer();
    json parsed = sdp_analyzer_->parse(original_sdp);
    
    std::string encoded_sdp = sdp_analyzer_->encode(parsed);
    
    EXPECT_TRUE(encoded_sdp.find("m=audio") != std::string::npos);
    EXPECT_TRUE(encoded_sdp.find("m=video") != std::string::npos);
}

TEST_F(SdpAnalyzeTest, Encode_ContainsConnectionInfo) {
    std::string original_sdp = get_valid_sdp_offer();
    json parsed = sdp_analyzer_->parse(original_sdp);
    
    std::string encoded_sdp = sdp_analyzer_->encode(parsed);
    
    EXPECT_TRUE(encoded_sdp.find("c=IN IP4") != std::string::npos);
}

TEST_F(SdpAnalyzeTest, Encode_ContainsAttributes) {
    std::string original_sdp = get_valid_sdp_offer();
    json parsed = sdp_analyzer_->parse(original_sdp);
    
    std::string encoded_sdp = sdp_analyzer_->encode(parsed);
    
    EXPECT_TRUE(encoded_sdp.find("a=") != std::string::npos);
}

TEST_F(SdpAnalyzeTest, ParseAndEncode_RoundTrip_ProducesValidSdp) {
    std::string original_sdp = get_valid_sdp_offer();
    json parsed = sdp_analyzer_->parse(original_sdp);
    
    std::string encoded_sdp = sdp_analyzer_->encode(parsed);
    json reparsed = sdp_analyzer_->parse(encoded_sdp);
    
    EXPECT_EQ(parsed["version"], reparsed["version"]);
    EXPECT_EQ(parsed["media"].size(), reparsed["media"].size());
    EXPECT_EQ(parsed["media"][0]["type"], reparsed["media"][0]["type"]);
    EXPECT_EQ(parsed["media"][1]["type"], reparsed["media"][1]["type"]);
}

TEST_F(SdpAnalyzeTest, GetSdpString_AfterEncode_ReturnsEncodedString) {
    std::string original_sdp = get_valid_sdp_offer();
    json parsed = sdp_analyzer_->parse(original_sdp);
    std::string encoded = sdp_analyzer_->encode(parsed);
    
    std::string stored = sdp_analyzer_->get_sdp_string();
    
    EXPECT_NE(encoded, stored);
}

TEST_F(SdpAnalyzeTest, Parse_SdpWithGroups_ContainsGroups) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result.contains("groups"));
    EXPECT_TRUE(result["groups"].is_array());
}

TEST_F(SdpAnalyzeTest, Parse_SdpWithTiming_ContainsTiming) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result.contains("timing"));
    EXPECT_TRUE(result["timing"].is_object());
    EXPECT_EQ(result["timing"]["start"], 0);
    EXPECT_EQ(result["timing"]["stop"], 0);
}

TEST_F(SdpAnalyzeTest, Parse_SdpWithRtpmap_ContainsRtpInfo) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    bool found_opus = false;
    for (const auto& rtp : result["media"][0]["rtp"]) {
        if (rtp["codec"] == "opus") {
            found_opus = true;
            EXPECT_EQ(rtp["rate"], 48000);
            break;
        }
    }
    EXPECT_TRUE(found_opus);
}

TEST_F(SdpAnalyzeTest, Parse_SdpWithExtmap_ContainsExtmap) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result["media"][0].contains("ext"));
}

TEST_F(SdpAnalyzeTest, Parse_SdpWithRtcpFb_ContainsRtcpFb) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result["media"][1].contains("rtcpFb"));
    EXPECT_TRUE(result["media"][1]["rtcpFb"].is_array());
}

TEST_F(SdpAnalyzeTest, Parse_SdpWithFmtp_ContainsFmtp) {
    std::string sdp = get_valid_sdp_offer();
    
    json result = sdp_analyzer_->parse(sdp);
    
    EXPECT_TRUE(result["media"][0].contains("fmtp"));
    EXPECT_TRUE(result["media"][0]["fmtp"].is_array());
}

TEST_F(SdpAnalyzeTest, MultipleParse_OverwritesPrevious) {
    std::string sdp1 = get_minimal_sdp();
    std::string sdp2 = get_valid_sdp_offer();
    
    json result1 = sdp_analyzer_->parse(sdp1);
    json result2 = sdp_analyzer_->parse(sdp2);
    
    EXPECT_EQ(result2["media"].size(), 2);
    EXPECT_EQ(sdp_analyzer_->get_sdpjson()["media"].size(), 2);
}
