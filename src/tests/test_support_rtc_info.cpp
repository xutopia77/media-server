#include <gtest/gtest.h>
#include <string>
#include "SupportRtcInfo.hpp"
#include "RtcMediaInfo.hpp"
#include "SdpAnalyze.hpp"

class SupportRtcInfoTest : public ::testing::Test {
protected:
    void SetUp() override {
        input_info_ = new nsMedia::RtcMediaInfo();
        support_info_ = new nsMedia::RtcMediaInfo();
        sdp_analyzer_ = new nsMedia::SdpAnalyze();
    }

    void TearDown() override {
        delete input_info_;
        delete support_info_;
        delete sdp_analyzer_;
    }

    nsMedia::RtcMediaInfo* input_info_;
    nsMedia::RtcMediaInfo* support_info_;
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
               "a=rtcp-fb:111 transport-cc\r\n"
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
               "a=rtcp-fb:96 nack pli\r\n"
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

    static std::string get_h264_sdp() {
        return "v=0\r\n"
               "o=- 123456789 1 IN IP4 127.0.0.1\r\n"
               "s=-\r\n"
               "t=0 0\r\n"
               "m=video 9 UDP/TLS/RTP/SAVPF 96 97\r\n"
               "c=IN IP4 0.0.0.0\r\n"
               "a=ice-ufrag:test_ufrag\r\n"
               "a=ice-pwd:test_password_12345678\r\n"
               "a=fingerprint:sha-256 16:B0:B4:16:1F:83:D9:CA:C6:7E:D5:08:3F:D6:67:7E:BB:0E:DB:4C:44:B3:CD:60:B3:D7:67:6E:CA:5D:70:3A\r\n"
               "a=setup:actpass\r\n"
               "a=mid:0\r\n"
               "a=extmap:2 urn:ietf:params:rtp-hdrext:toffset\r\n"
               "a=sendrecv\r\n"
               "a=rtcp-mux\r\n"
               "a=rtpmap:96 H264/90000\r\n"
               "a=fmtp:96 profile-level-id=42e01f;level-asymmetry-allowed=1;packetization-mode=1\r\n"
               "a=rtcp-fb:96 goog-remb\r\n"
               "a=rtcp-fb:96 nack\r\n"
               "a=rtpmap:97 rtx/90000\r\n"
               "a=fmtp:97 apt=96\r\n";
    }
};

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_CopiesBasicInfo) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->version, input_info_->version);
    EXPECT_EQ(support_info_->name, input_info_->name);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_CopiesOrigin) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->origin.session_id, input_info_->origin.session_id);
    EXPECT_EQ(support_info_->origin.session_version, input_info_->origin.session_version);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_ResetsOriginAddress) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->origin.address, "0.0.0.0");
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_CopiesGroups) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->groups.size(), input_info_->groups.size());
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_CopiesMsidSemantic) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->msid_semantic.token, input_info_->msid_semantic.token);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_CopiesTiming) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->timing.start, input_info_->timing.start);
    EXPECT_EQ(support_info_->timing.stop, input_info_->timing.stop);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_SendOnly_ReversesToRecvOnly) {
    json sdp_json = sdp_analyzer_->parse(get_sendonly_sdp());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->direction_type, 1);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_RecvOnly_ReversesToSendOnly) {
    json sdp_json = sdp_analyzer_->parse(get_recvonly_sdp());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->direction_type, 0);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_SendRecv_KeepsSendRecv) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->direction_type, 2);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_CopiesMedias) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->medias.size(), input_info_->medias.size());
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_CopiesMediaMid) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->medias[0].mid, input_info_->medias[0].mid);
    EXPECT_EQ(support_info_->medias[1].mid, input_info_->medias[1].mid);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_CopiesMediaType) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->medias[0].media_type, input_info_->medias[0].media_type);
    EXPECT_EQ(support_info_->medias[1].media_type, input_info_->medias[1].media_type);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_CopiesMediaProtocol) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->medias[0].protocol, input_info_->medias[0].protocol);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_CopiesMediaPayloads) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->medias[0].payloads, input_info_->medias[0].payloads);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_SetsSetupToActive) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->medias[0].setup, "active");
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ZeroPort_SetsToDefault) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    input_info_->medias[0].port = 0;
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->medias[0].port, 9);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_NonZeroPort_KeepsPort) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->medias[0].port, input_info_->medias[0].port);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_CopiesRtcpMux) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->medias[0].rtcp_mux, input_info_->medias[0].rtcp_mux);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_CopiesRtcp) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->medias[0].rtcp.port, input_info_->medias[0].rtcp.port);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_FiltersRtcpFb) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_TRUE(support_info_->medias[1].rtcp_fbs.size() <= input_info_->medias[1].rtcp_fbs.size());
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_FiltersRtpEncodings) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_TRUE(support_info_->medias[0].rtp_encodings.size() <= input_info_->medias[0].rtp_encodings.size());
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_FiltersFmtp) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_TRUE(support_info_->medias[0].fmtps.size() <= input_info_->medias[0].fmtps.size());
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_H264Sdp_ParsesCorrectly) {
    json sdp_json = sdp_analyzer_->parse(get_h264_sdp());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_EQ(support_info_->medias.size(), 1);
    EXPECT_EQ(support_info_->medias[0].media_type, "video");
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_H264Sdp_FiltersH264Codec) {
    json sdp_json = sdp_analyzer_->parse(get_h264_sdp());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    bool found_h264 = false;
    for (const auto& enc : support_info_->medias[0].rtp_encodings) {
        if (enc.codec == "H264") {
            found_h264 = true;
            break;
        }
    }
    EXPECT_TRUE(found_h264);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_Vp8Sdp_FiltersVp8Codec) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    bool found_vp8 = false;
    for (const auto& enc : support_info_->medias[1].rtp_encodings) {
        if (enc.codec == "VP8") {
            found_vp8 = true;
            break;
        }
    }
    EXPECT_TRUE(found_vp8);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_OpusSdp_FiltersOpusCodec) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    bool found_opus = false;
    for (const auto& enc : support_info_->medias[0].rtp_encodings) {
        if (enc.codec == "opus") {
            found_opus = true;
            break;
        }
    }
    EXPECT_TRUE(found_opus);
}

TEST_F(SupportRtcInfoTest, GetSupportRtcMedia_ValidInput_FiltersHeaderExt) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    EXPECT_TRUE(support_info_->medias[0].header_extentions.size() <= 
                input_info_->medias[0].header_extentions.size());
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ReturnsJson) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_FALSE(output_json.is_null());
    EXPECT_TRUE(output_json.is_object());
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ContainsVersion) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_TRUE(output_json.contains("version"));
    EXPECT_EQ(output_json["version"], input_info_->version);
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ContainsOrigin) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_TRUE(output_json.contains("origin"));
    EXPECT_TRUE(output_json["origin"].is_object());
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ContainsTiming) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_TRUE(output_json.contains("timing"));
    EXPECT_TRUE(output_json["timing"].is_object());
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ContainsMedia) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_TRUE(output_json.contains("media"));
    EXPECT_TRUE(output_json["media"].is_array());
    EXPECT_EQ(output_json["media"].size(), input_info_->medias.size());
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ContainsMediaMid) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_TRUE(output_json["media"][0].contains("mid"));
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ContainsMediaType) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_TRUE(output_json["media"][0].contains("type"));
    EXPECT_EQ(output_json["media"][0]["type"], "audio");
    EXPECT_EQ(output_json["media"][1]["type"], "video");
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ContainsMediaPort) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_TRUE(output_json["media"][0].contains("port"));
    EXPECT_EQ(output_json["media"][0]["port"], input_info_->medias[0].port);
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ContainsMediaProtocol) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_TRUE(output_json["media"][0].contains("protocol"));
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ContainsConnection) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_TRUE(output_json["media"][0].contains("connection"));
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ContainsIceInfo) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_TRUE(output_json["media"][0].contains("iceUfrag"));
    EXPECT_TRUE(output_json["media"][0].contains("icePwd"));
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ContainsFingerprint) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_TRUE(output_json["media"][0].contains("fingerprint"));
}

TEST_F(SupportRtcInfoTest, RtcMediaInfoToJson_ValidInput_ContainsDirection) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*input_info_, output_json);
    
    EXPECT_TRUE(output_json["media"][0].contains("direction"));
}

TEST_F(SupportRtcInfoTest, RoundTrip_ParseToSupportToJson_ProducesValidJson) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*support_info_, output_json);
    
    EXPECT_TRUE(output_json.is_object());
    EXPECT_TRUE(output_json.contains("media"));
    EXPECT_EQ(output_json["media"].size(), 2);
}

TEST_F(SupportRtcInfoTest, RoundTrip_JsonToSdp_ProducesValidSdp) {
    json sdp_json = sdp_analyzer_->parse(get_valid_sdp_offer());
    input_info_->parse(sdp_json);
    
    nsMedia::get_support_rtc_media(*input_info_, *support_info_);
    
    json output_json;
    nsMedia::rtc_media_info_to_json(*support_info_, output_json);
    
    std::string sdp_str = sdp_analyzer_->encode(output_json);
    
    EXPECT_FALSE(sdp_str.empty());
    EXPECT_TRUE(sdp_str.find("v=0") != std::string::npos);
    EXPECT_TRUE(sdp_str.find("m=audio") != std::string::npos);
}
