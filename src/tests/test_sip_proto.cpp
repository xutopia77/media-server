
// Unit tests for the native SIP codec (SipProxy): request/response parsing,
// wire generation, digest auth helpers and GB28181 SDP parsing.
#include "sip/SipProxy.h"
#include "sip/SipPub.h"
#include "sip/HTTPDigest.h"

#include <gtest/gtest.h>
#include <map>
#include <string>

namespace {

using namespace nsSip;

// ------- real packet samples (captured from GB28181 devices) -------

const char* kRegister =
    "REGISTER sip:34020000002000000001@3402000000 SIP/2.0\r\n"
    "Via: SIP/2.0/UDP 192.168.6.156:5061;rport;branch=z9hG4bK1845429872\r\n"
    "From: <sip:34020000001320000001@3402000000>;tag=109503364\r\n"
    "To: <sip:34020000002000000001@3402000000>\r\n"
    "Call-ID: 1212600891\r\n"
    "CSeq: 1 REGISTER\r\n"
    "Contact: <sip:34020000001320000001@192.168.6.156:5061>\r\n"
    "Max-Forwards: 70\r\n"
    "User-Agent: Embedded Net DVR/NVR/DVS\r\n"
    "Expires: 3600\r\n"
    "Content-Length: 0\r\n"
    "\r\n";

const char* kRegisterAuth =
    "REGISTER sip:34020000002000000001@3402000000 SIP/2.0\r\n"
    "Via: SIP/2.0/UDP 192.168.6.156:5061;rport;branch=z9hG4bK1845429872\r\n"
    "From: <sip:34020000001320000001@3402000000>;tag=109503364\r\n"
    "To: <sip:34020000002000000001@3402000000>\r\n"
    "Call-ID: 1212600891\r\n"
    "CSeq: 2 REGISTER\r\n"
    "Authorization: Digest username=\"34020000001320000001\", realm=\"3402000000\", "
    "nonce=\"abc123\", uri=\"sip:34020000002000000001@3402000000\", response=\"deadbeef\", algorithm=MD5\r\n"
    "Expires: 3600\r\n"
    "Content-Length: 0\r\n"
    "\r\n";

const char* kResp401 =
    "SIP/2.0 401 Unauthorized\r\n"
    "Via: SIP/2.0/UDP 192.168.6.156:5061;rport=5061;branch=z9hG4bK1845429872\r\n"
    "From: <sip:34020000001320000001@3402000000>;tag=109503364\r\n"
    "To: <sip:34020000002000000001@3402000000>;tag=3015596348\r\n"
    "Call-ID: 1212600891\r\n"
    "CSeq: 1 REGISTER\r\n"
    "WWW-Authenticate: Digest realm=\"3402000000\", nonce=\"6fa148b0\"\r\n"
    "Content-Length: 0\r\n"
    "\r\n";

const char* kKeepalive =
    "MESSAGE sip:34020000002000000001@3402000000 SIP/2.0\r\n"
    "Via: SIP/2.0/UDP 10.11.99.162:36635;rport;branch=z9hG4bK1824655986\r\n"
    "From: <sip:34020000001110000001@3402000000>;tag=109503364\r\n"
    "To: <sip:34020000002000000001@3402000000>\r\n"
    "Call-ID: 1212600892\r\n"
    "CSeq: 20 MESSAGE\r\n"
    "Content-Type: Application/MANSCDP+xml\r\n"
    "Max-Forwards: 70\r\n"
    "Content-Length: 28\r\n"
    "\r\n"
    "<Notify><SN>19</SN></Notify>";

const char* kInvite =
    "INVITE sip:34020000001320000001@3402000000 SIP/2.0\r\n"
    "Via: SIP/2.0/TCP 192.168.6.10:5060;rport;branch=z9hG4bK123\r\n"
    "From: <sip:34020000002000000001@3402000000>;tag=666\r\n"
    "To: <sip:34020000001320000001@3402000000>\r\n"
    "Call-ID: invite-1\r\n"
    "CSeq: 1 INVITE\r\n"
    "Content-Type: application/sdp\r\n"
    "Content-Length: 169\r\n"
    "\r\n"
    "v=0\r\n"
    "o=34020000002000000001 0 0 IN IP4 192.168.6.10\r\n"
    "s=Play\r\n"
    "c=IN IP4 192.168.6.10\r\n"
    "t=0 0\r\n"
    "m=video 9000 TCP/RTP/AVP 96\r\n"
    "a=recvonly\r\n"
    "a=rtpmap:96 PS/90000\r\n"
    "y=0200009823\r\n";

const char* kInvite200 =
    "SIP/2.0 200 OK\r\n"
    "Via: SIP/2.0/TCP 192.168.6.10:5060;rport=5060;branch=z9hG4bK123\r\n"
    "From: <sip:34020000002000000001@3402000000>;tag=666\r\n"
    "To: <sip:34020000001320000001@3402000000>;tag=777\r\n"
    "Call-ID: invite-1\r\n"
    "CSeq: 1 INVITE\r\n"
    "Contact: <sip:34020000001320000001@192.168.6.156:5061>\r\n"
    "Content-Type: application/sdp\r\n"
    "Content-Length: 189\r\n"
    "\r\n"
    "v=0\r\n"
    "o=34020000001320000001 0 0 IN IP4 192.168.6.156\r\n"
    "s=Play\r\n"
    "c=IN IP4 192.168.6.156\r\n"
    "t=0 0\r\n"
    "m=video 15060 UDP/RTP/AVP 96\r\n"
    "a=setup:active\r\n"
    "a=sendonly\r\n"
    "a=rtpmap:96 PS/90000\r\n"
    "y=0200007585\r\n";

}  // namespace

// ---------------- request parsing ----------------

TEST(SipProto, ParseRegister) {
    SipReqProto req;
    ASSERT_TRUE(req.parse(kRegister, strlen(kRegister)));
    EXPECT_EQ(req.m_method, SipMethod::Register);
    EXPECT_EQ(req.m_sip_id, "34020000001320000001");  // from user
    EXPECT_EQ(req.m_from.tag, "109503364");
    EXPECT_EQ(req.m_to.user, "34020000002000000001");
    EXPECT_TRUE(req.m_to.tag.empty());
    EXPECT_EQ(req.m_via.transport, "UDP");
    EXPECT_EQ(req.m_via.host, "192.168.6.156");
    EXPECT_EQ(req.m_via.port, 5061);
    EXPECT_EQ(req.m_via.branch, "z9hG4bK1845429872");
    EXPECT_EQ(req.m_call_id, "1212600891");
    EXPECT_EQ(req.m_seq, 1);
    EXPECT_EQ(req.m_expires, 3600u);
    EXPECT_TRUE(req.m_auth.empty());
    EXPECT_TRUE(req.m_body.empty());
}

TEST(SipProto, ParseRegisterWithAuth) {
    SipReqProto req;
    ASSERT_TRUE(req.parse(kRegisterAuth, strlen(kRegisterAuth)));
    EXPECT_EQ(req.m_seq, 2);
    EXPECT_NE(req.m_auth.find("response=\"deadbeef\""), std::string::npos);
    std::map<std::string, std::string> params;
    sip_parse_auth_params(req.m_auth, params);
    EXPECT_EQ(params["username"], "34020000001320000001");
    EXPECT_EQ(params["realm"], "3402000000");
    EXPECT_EQ(params["nonce"], "abc123");
    EXPECT_EQ(params["response"], "deadbeef");
}

TEST(SipProto, ParseFoldedHeaderAndLowercase) {
    // folded To header (continuation line) + mixed-case header names + LF endings
    std::string msg =
        "MESSAGE sip:x@y SIP/2.0\n"
        "Via: SIP/2.0/UDP 1.2.3.4:5060;rport;branch=z9hG4bK1\n"
        "From: <sip:100@domain>;tag=t1\n"
        "To: <sip:200@domain>,\n"
        "  ;tag=t2\n"
        "cAll-iD: folded-1\n"
        "CSeq: 5 MESSAGE\n"
        "Content-Length: 0\n"
        "\n";
    SipReqProto req;
    ASSERT_TRUE(req.parse(msg.c_str(), msg.size()));
    EXPECT_EQ(req.m_method, SipMethod::Message);
    // folded continuation is joined with a single space
    EXPECT_NE(req.m_to.tag.find("t2"), std::string::npos);
    EXPECT_EQ(req.m_call_id, "folded-1");
    EXPECT_EQ(req.m_seq, 5);
}

TEST(SipProto, ParseKeepaliveBody) {
    SipReqProto req;
    ASSERT_TRUE(req.parse(kKeepalive, strlen(kKeepalive)));
    EXPECT_EQ(req.m_method, SipMethod::Message);
    EXPECT_EQ(req.m_body, "<Notify><SN>19</SN></Notify>");
    EXPECT_EQ(req.m_body.size(), 28u);
}

TEST(SipProto, ParseInviteSdpBody) {
    SipReqProto req;
    ASSERT_TRUE(req.parse(kInvite, strlen(kInvite)));
    EXPECT_EQ(req.m_method, SipMethod::Invite);
    EXPECT_NE(req.m_body.find("m=video 9000 TCP/RTP/AVP 96"), std::string::npos);
}

TEST(SipProto, ParseRejectsGarbage) {
    SipReqProto req;
    const char* junk = "HTTP/1.1 GET / SIP/2.0\r\n";
    EXPECT_FALSE(req.parse(junk, strlen(junk)));
    const char* empty = "";
    EXPECT_FALSE(req.parse(empty, 0));
}

// ---------------- response parsing ----------------

TEST(SipProto, ParseResp401) {
    SipRespProto resp;
    ASSERT_TRUE(resp.parse(kResp401, strlen(kResp401)));
    EXPECT_EQ(resp.m_code, 401);
    EXPECT_EQ(resp.m_status, "Unauthorized");
    EXPECT_EQ(resp.m_method, SipMethod::Register);  // echoed from CSeq
    EXPECT_EQ(resp.m_seq, 1);
    EXPECT_EQ(resp.m_to.tag, "3015596348");
    EXPECT_EQ(resp.m_via.transport, "UDP");
    EXPECT_EQ(resp.m_www_auth, "Digest realm=\"3402000000\", nonce=\"6fa148b0\"");
}

TEST(SipProto, ParseInvite200Body) {
    SipRespProto resp;
    ASSERT_TRUE(resp.parse(kInvite200, strlen(kInvite200)));
    EXPECT_EQ(resp.m_code, 200);
    EXPECT_EQ(resp.m_method, SipMethod::Invite);
    EXPECT_NE(resp.m_body.find("m=video 15060 UDP/RTP/AVP 96"), std::string::npos);
}

// ---------------- wire generation ----------------

TEST(SipProto, GenRegisterUdp) {
    SipProxyInfo info;
    info.type = SipTransportType::Udp;
    info.ip = "192.168.6.156";
    info.port = 5061;
    info.sipId = "34020000001320000001";
    info.sipRealm = "3402000000";
    info.m_name = "ut";

    SipReqProto::GenParam param;
    param.m_info = &info;
    SipReqProto req;
    req.m_method = SipMethod::Register;
    req.m_sip_id = "34020000002000000001";
    req.m_sip_realm = "3402000000";
    req.m_call_id = "ut-call-id";
    req.m_seq = 0;
    auto msg = req.gen(param);
    EXPECT_NE(msg.find("REGISTER sip:34020000002000000001@3402000000 SIP/2.0\r\n"), std::string::npos);
    EXPECT_NE(msg.find("Via: SIP/2.0/UDP 192.168.6.156:5061;rport;branch="), std::string::npos);
    EXPECT_NE(msg.find("Contact: <sip:34020000001320000001@192.168.6.156:5061>"), std::string::npos);
    EXPECT_NE(msg.find("Expires: 3600"), std::string::npos);
    EXPECT_NE(msg.find("CSeq: 1 REGISTER"), std::string::npos);
    EXPECT_NE(msg.find("Content-Length: 0"), std::string::npos);
}

TEST(SipProto, GenUnregisterAndAuth) {
    SipProxyInfo info;
    info.type = SipTransportType::Tcp;
    info.ip = "192.168.6.156";
    info.port = 5061;
    info.sipId = "34020000001320000001";
    info.sipRealm = "3402000000";
    info.m_name = "ut";

    SipReqProto::GenParam param;
    param.m_info = &info;
    SipReqProto req;
    req.m_method = SipMethod::Register;
    req.m_is_unregister = true;
    req.m_sip_id = "34020000002000000001";
    req.m_call_id = "ut-call-id";
    req.m_auth = "Digest username=\"x\", response=\"y\"";
    auto msg = req.gen(param);
    EXPECT_NE(msg.find("Via: SIP/2.0/TCP "), std::string::npos);
    EXPECT_NE(msg.find("Expires: 0"), std::string::npos);
    EXPECT_NE(msg.find("Authorization: Digest username=\"x\", response=\"y\""), std::string::npos);
}

TEST(SipProto, GenRespEchoesViaAndCseq) {
    SipProxyInfo info;
    info.type = SipTransportType::Udp;
    info.ip = "10.0.0.1";
    info.port = 5060;
    info.sipId = "34020000002000000001";
    info.sipRealm = "3402000000";
    info.m_name = "ut";

    SipRespProto::GenParam param;
    param.m_info = &info;
    SipRespProto resp;
    resp.m_code = 401;
    resp.m_status = "Unauthorized";
    resp.m_method = SipMethod::Register;
    resp.m_seq = 1;
    resp.m_call_id = "ut-call-id";
    resp.m_via.transport = "UDP";
    resp.m_via.host = "192.168.6.156:5061";
    resp.m_via.branch = "z9hG4bK1845429872";
    resp.m_peer_port = 5061;
    resp.m_www_auth = "Digest realm=\"3402000000\", nonce=\"6fa148b0\"";
    resp.m_to.tag = "srv-tag";
    auto msg = resp.gen(param);
    EXPECT_NE(msg.find("SIP/2.0 401 Unauthorized"), std::string::npos);
    // response Via echoes the request Via with the received port filled in
    EXPECT_NE(msg.find("Via: SIP/2.0/UDP 192.168.6.156:5061;rport=5061;branch=z9hG4bK1845429872"),
              std::string::npos);
    EXPECT_NE(msg.find("CSeq: 1 REGISTER"), std::string::npos);
    EXPECT_NE(msg.find("WWW-Authenticate: Digest realm=\"3402000000\", nonce=\"6fa148b0\""), std::string::npos);
}

// ---------------- digest auth ----------------

TEST(SipDigest, RoundTrip) {
    std::string auth = sip_make_digest_auth("REGISTER", "34020000001320000001", "3402000000", "123456789",
                                            "6fa148b0", "sip:34020000002000000001@3402000000");
    std::map<std::string, std::string> params;
    sip_parse_auth_params(auth, params);
    EXPECT_EQ(params["username"], "34020000001320000001");
    EXPECT_EQ(params["realm"], "3402000000");
    EXPECT_EQ(params["nonce"], "6fa148b0");
    EXPECT_EQ(params["uri"], "sip:34020000002000000001@3402000000");
    EXPECT_EQ(params["algorithm"], "MD5");
    EXPECT_FALSE(params["response"].empty());

    // recompute the expected response the server side would derive
    HASHHEX ha1 = {0};
    HASHHEX expect = {0};
    DigestCalcHA1("MD5", "34020000001320000001", "3402000000", "123456789", "6fa148b0", "", ha1);
    DigestCalcResponse(ha1, "6fa148b0", "", "", "", 0, "REGISTER", "sip:34020000002000000001@3402000000", "", expect);
    EXPECT_EQ(params["response"], std::string(expect));
}

TEST(SipDigest, WrongPasswordGivesDifferentResponse) {
    std::string good =
        sip_make_digest_auth("REGISTER", "u1", "realm", "right", "n1", "sip:x");
    std::string bad = sip_make_digest_auth("REGISTER", "u1", "realm", "wrong", "n1", "sip:x");
    std::map<std::string, std::string> p1;
    std::map<std::string, std::string> p2;
    sip_parse_auth_params(good, p1);
    sip_parse_auth_params(bad, p2);
    EXPECT_NE(p1["response"], p2["response"]);
}

// RFC 2069 section 3.5 example vectors: guard against the legacy rsa md5
// breaking again (its UINT4 was 64-bit on linux, silently corrupting every
// digest computed on this platform)
TEST(SipDigest, Rfc2069ReferenceVectors) {
    HASHHEX ha1 = {0};
    HASHHEX resp = {0};
    DigestCalcHA1("MD5", "Mufasa", "testrealm@host.com", "Circle Of Life",
                  "dcd98b7102dd2f0e8b11d0f600bfb0c093", "", ha1);
    EXPECT_STREQ(ha1, "939e7578ed9e3c518a452acee763bce9");
    DigestCalcResponse(ha1, "dcd98b7102dd2f0e8b11d0f600bfb0c093", "", "", "", 0,
                       "GET", "/dir/index.html", "", resp);
    EXPECT_STREQ(resp, "670fd8c2df070c60b045671b8b24ff02");
}

TEST(SipDigest, ParseBareValuesAndSchemeCase) {
    std::map<std::string, std::string> params;
    sip_parse_auth_params("digest realm=abc, nonce=def, qop=auth", params);
    EXPECT_EQ(params["realm"], "abc");
    EXPECT_EQ(params["nonce"], "def");
    EXPECT_EQ(params["qop"], "auth");
}

// ---------------- GB28181 SDP ----------------

TEST(SipSdp, ParseMediaProtocols) {
    std::string tcp_sdp =
        "v=0\r\n"
        "o=34020000002000000001 0 0 IN IP4 192.168.6.10\r\n"
        "s=Play\r\n"
        "c=IN IP4 192.168.6.10\r\n"
        "t=0 0\r\n"
        "m=video 9000 TCP/RTP/AVP 96\r\n"
        "a=recvonly\r\n"
        "a=rtpmap:96 PS/90000\r\n"
        "y=0200009823\r\n";
    SipSdp sdp;
    sdp.parse(tcp_sdp);
    ASSERT_FALSE(sdp.m_media.empty());
    EXPECT_EQ(sdp.m_peer_ip, "192.168.6.10");
    EXPECT_EQ(sdp.m_media[0]->type, "video");
    EXPECT_EQ(sdp.m_media[0]->peer_port, 9000);
    EXPECT_EQ(sdp.m_media[0]->protocol, SipTransportType::Tcp);
    ASSERT_EQ(sdp.m_media[0]->rtp.size(), 1u);
    EXPECT_EQ(sdp.m_media[0]->rtp[0].codec, "PS");
    EXPECT_EQ(sdp.m_media[0]->rtp[0].payload, 96);
    EXPECT_EQ(sdp.m_media[0]->rtp[0].rate, 90000);

    std::string udp_sdp =
        "v=0\r\n"
        "o=dev 0 0 IN IP4 192.168.6.156\r\n"
        "s=Play\r\n"
        "c=IN IP4 192.168.6.156\r\n"
        "t=0 0\r\n"
        "m=video 15060 UDP/RTP/AVP 96\r\n"
        "a=setup:active\r\n"
        "a=rtpmap:96 PS/90000\r\n";
    SipSdp sdp2;
    sdp2.parse(udp_sdp);
    ASSERT_FALSE(sdp2.m_media.empty());
    EXPECT_EQ(sdp2.m_media[0]->protocol, SipTransportType::Udp);
    EXPECT_EQ(sdp2.m_media[0]->peer_port, 15060);
}
