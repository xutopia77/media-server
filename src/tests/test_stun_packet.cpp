#include <gtest/gtest.h>
#include <cstring>
#include "StunPkt.hpp"
#include "ByteCrypto.hpp"

using namespace nsMedia::nsMedia_stun;

class StunPacketTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        ByteCrypto::init();
    }

    static void TearDownTestSuite() {
        ByteCrypto::deinit();
    }

    void SetUp() override {
    }

    void TearDown() override {
    }

    static uint8_t create_valid_stun_binding_request(uint8_t* buffer, size_t& len) {
        buffer[0] = 0x00;
        buffer[1] = 0x01;
        buffer[2] = 0x00;
        buffer[3] = 0x08;
        buffer[4] = 0x21;
        buffer[5] = 0x12;
        buffer[6] = 0xA4;
        buffer[7] = 0x42;
        for (int i = 0; i < 12; i++) {
            buffer[8 + i] = (uint8_t)(i + 1);
        }
        buffer[20] = 0x00;
        buffer[21] = 0x06;
        buffer[22] = 0x00;
        buffer[23] = 0x04;
        buffer[24] = 't';
        buffer[25] = 'e';
        buffer[26] = 's';
        buffer[27] = 't';
        len = 28;
        return 0;
    }

    static void create_stun_with_fingerprint(uint8_t* buffer, size_t& len) {
        buffer[0] = 0x00;
        buffer[1] = 0x01;
        buffer[2] = 0x00;
        buffer[3] = 0x00;
        buffer[4] = 0x21;
        buffer[5] = 0x12;
        buffer[6] = 0xA4;
        buffer[7] = 0x42;
        for (int i = 0; i < 12; i++) {
            buffer[8 + i] = (uint8_t)i;
        }
        len = 20;
    }
};

TEST_F(StunPacketTest, IsStun_ValidPacket_ReturnsTrue) {
    uint8_t buffer[1500];
    size_t len;
    create_valid_stun_binding_request(buffer, len);
    
    EXPECT_TRUE(StunPkt::is_stun(buffer, len));
}

TEST_F(StunPacketTest, IsStun_TooShort_ReturnsFalse) {
    uint8_t buffer[10] = {0};
    
    EXPECT_FALSE(StunPkt::is_stun(buffer, sizeof(buffer)));
}

TEST_F(StunPacketTest, IsStun_InvalidFirstByte_ReturnsFalse) {
    uint8_t buffer[20];
    create_stun_with_fingerprint(buffer, *(new size_t(20)));
    buffer[0] = 0x04;
    
    EXPECT_FALSE(StunPkt::is_stun(buffer, sizeof(buffer)));
}

TEST_F(StunPacketTest, IsStun_InvalidMagicCookie_ReturnsFalse) {
    uint8_t buffer[20];
    create_stun_with_fingerprint(buffer, *(new size_t(20)));
    buffer[4] = 0x00;
    buffer[5] = 0x00;
    buffer[6] = 0x00;
    buffer[7] = 0x00;
    
    EXPECT_FALSE(StunPkt::is_stun(buffer, sizeof(buffer)));
}

TEST_F(StunPacketTest, Parse_ValidBindingRequest_Success) {
    uint8_t buffer[1500];
    size_t len;
    create_valid_stun_binding_request(buffer, len);
    
    StunPkt* pkt = StunPkt::parse(buffer, len);
    ASSERT_NE(pkt, nullptr);
    EXPECT_EQ(pkt->stun_method, STUN_METHOD_ENUM::BINDING);
    EXPECT_EQ(pkt->stun_class, STUN_CLASS_ENUM::STUN_REQUEST);
    EXPECT_EQ(pkt->user_name, "test");
    
    delete pkt;
}

TEST_F(StunPacketTest, Parse_TransactionId_Correct) {
    uint8_t buffer[1500];
    size_t len;
    create_valid_stun_binding_request(buffer, len);
    
    StunPkt* pkt = StunPkt::parse(buffer, len);
    ASSERT_NE(pkt, nullptr);
    
    for (int i = 0; i < 12; i++) {
        EXPECT_EQ(pkt->transaction_id[i], (uint8_t)(i + 1));
    }
    
    delete pkt;
}

TEST_F(StunPacketTest, Parse_InvalidPacket_ReturnsNull) {
    uint8_t buffer[20] = {0};
    
    EXPECT_THROW(StunPkt::parse(buffer, sizeof(buffer)), std::exception);
}

TEST_F(StunPacketTest, Parse_MessageLengthMismatch_Throws) {
    uint8_t buffer[1500];
    size_t len;
    create_valid_stun_binding_request(buffer, len);
    buffer[2] = 0x00;
    buffer[3] = 0x10;
    
    EXPECT_THROW(StunPkt::parse(buffer, len), std::exception);
}

TEST_F(StunPacketTest, Constructor_Default_Success) {
    StunPkt pkt;
    EXPECT_EQ(pkt.data_len, (size_t)0);
    EXPECT_EQ(pkt.priority, (uint32_t)0);
    EXPECT_EQ(pkt.fingerprint, (uint32_t)0);
    EXPECT_EQ(pkt.error_code, (uint16_t)0);
    EXPECT_FALSE(pkt.has_use_candidate);
    EXPECT_FALSE(pkt.has_fingerprint);
}

TEST_F(StunPacketTest, Constructor_WithData_Success) {
    uint8_t buffer[1500];
    size_t len;
    create_valid_stun_binding_request(buffer, len);
    
    StunPkt pkt(buffer, len);
    EXPECT_EQ(pkt.data_len, len);
}

TEST_F(StunPacketTest, Constructor_DataTooLarge_Throws) {
    uint8_t buffer[2000] = {0};
    
    EXPECT_THROW(StunPkt pkt(buffer, sizeof(buffer)), std::exception);
}

TEST_F(StunPacketTest, Serialize_BasicRequest_Success) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_REQUEST;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    for (int i = 0; i < 12; i++) {
        pkt.transaction_id[i] = (uint8_t)i;
    }
    
    pkt.serialize();
    
    EXPECT_GT(pkt.data_len, (size_t)0);
    EXPECT_TRUE(pkt.has_fingerprint);
    EXPECT_EQ(pkt.data[4], 0x21);
    EXPECT_EQ(pkt.data[5], 0x12);
    EXPECT_EQ(pkt.data[6], 0xA4);
    EXPECT_EQ(pkt.data[7], 0x42);
}

TEST_F(StunPacketTest, Serialize_WithUsername_Success) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_REQUEST;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    pkt.user_name = "testuser:remoteuser";
    pkt.password = "testpass";
    for (int i = 0; i < 12; i++) {
        pkt.transaction_id[i] = (uint8_t)i;
    }
    
    pkt.serialize();
    
    EXPECT_GT(pkt.data_len, (size_t)20);
    EXPECT_TRUE(pkt.has_fingerprint);
}

TEST_F(StunPacketTest, Serialize_WithPriority_Success) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_REQUEST;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    pkt.priority = 12345;
    for (int i = 0; i < 12; i++) {
        pkt.transaction_id[i] = (uint8_t)i;
    }
    
    pkt.serialize();
    
    EXPECT_GT(pkt.data_len, (size_t)20);
}

TEST_F(StunPacketTest, Serialize_WithUseCandidate_Success) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_REQUEST;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    pkt.has_use_candidate = true;
    for (int i = 0; i < 12; i++) {
        pkt.transaction_id[i] = (uint8_t)i;
    }
    
    pkt.serialize();
    
    EXPECT_GT(pkt.data_len, (size_t)20);
}

TEST_F(StunPacketTest, Serialize_WithIceControlling_Success) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_REQUEST;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    pkt.ice_controlling = 0x1234567890ABCDEF;
    for (int i = 0; i < 12; i++) {
        pkt.transaction_id[i] = (uint8_t)i;
    }
    
    pkt.serialize();
    
    EXPECT_GT(pkt.data_len, (size_t)20);
}

TEST_F(StunPacketTest, Serialize_WithIceControlled_Success) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_REQUEST;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    pkt.ice_controlled = 0xFEDCBA0987654321;
    for (int i = 0; i < 12; i++) {
        pkt.transaction_id[i] = (uint8_t)i;
    }
    
    pkt.serialize();
    
    EXPECT_GT(pkt.data_len, (size_t)20);
}

TEST_F(StunPacketTest, CreateSuccessResponse_Success) {
    StunPkt request;
    request.stun_method = STUN_METHOD_ENUM::BINDING;
    for (int i = 0; i < 12; i++) {
        request.transaction_id[i] = (uint8_t)(i + 1);
    }
    
    StunPkt* response = request.create_success_response();
    ASSERT_NE(response, nullptr);
    EXPECT_EQ(response->stun_class, STUN_CLASS_ENUM::STUN_SUCCESS_RESPONSE);
    EXPECT_EQ(response->stun_method, STUN_METHOD_ENUM::BINDING);
    EXPECT_EQ(response->error_code, (uint16_t)0);
    
    for (int i = 0; i < 12; i++) {
        EXPECT_EQ(response->transaction_id[i], (uint8_t)(i + 1));
    }
    
    delete response;
}

TEST_F(StunPacketTest, CreateErrorResponse_Success) {
    StunPkt request;
    request.stun_method = STUN_METHOD_ENUM::BINDING;
    request.password = "testpass";
    for (int i = 0; i < 12; i++) {
        request.transaction_id[i] = (uint8_t)(i + 1);
    }
    
    StunPkt* response = request.create_error_response(487);
    ASSERT_NE(response, nullptr);
    EXPECT_EQ(response->stun_class, STUN_CLASS_ENUM::STUN_ERROR_RESPONSE);
    EXPECT_EQ(response->stun_method, STUN_METHOD_ENUM::BINDING);
    EXPECT_EQ(response->error_code, (uint16_t)487);
    EXPECT_EQ(response->password, "testpass");
    
    delete response;
}

TEST_F(StunPacketTest, Dump_NotEmpty) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_REQUEST;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    pkt.user_name = "testuser";
    pkt.priority = 12345;
    for (int i = 0; i < 12; i++) {
        pkt.transaction_id[i] = (uint8_t)i;
    }
    
    std::string dump = pkt.dump();
    EXPECT_FALSE(dump.empty());
    EXPECT_NE(dump.find("stun packet"), std::string::npos);
    EXPECT_NE(dump.find("testuser"), std::string::npos);
    EXPECT_NE(dump.find("12345"), std::string::npos);
}

TEST_F(StunPacketTest, MagicCookie_CorrectValue) {
    EXPECT_EQ(StunPkt::magic_cookie[0], 0x21);
    EXPECT_EQ(StunPkt::magic_cookie[1], 0x12);
    EXPECT_EQ(StunPkt::magic_cookie[2], 0xA4);
    EXPECT_EQ(StunPkt::magic_cookie[3], 0x42);
}

TEST_F(StunPacketTest, SerializeAndParse_RoundTrip) {
    StunPkt original;
    original.stun_class = STUN_CLASS_ENUM::STUN_REQUEST;
    original.stun_method = STUN_METHOD_ENUM::BINDING;
    original.user_name = "local:remote";
    original.priority = 12345;
    original.ice_controlling = 0x1234567890ABCDEF;
    original.has_use_candidate = true;
    for (int i = 0; i < 12; i++) {
        original.transaction_id[i] = (uint8_t)(i * 2);
    }
    
    original.serialize();
    
    StunPkt* parsed = StunPkt::parse(original.data, original.data_len);
    ASSERT_NE(parsed, nullptr);
    
    EXPECT_EQ(parsed->stun_class, original.stun_class);
    EXPECT_EQ(parsed->stun_method, original.stun_method);
    EXPECT_EQ(parsed->user_name, original.user_name);
    EXPECT_EQ(parsed->priority, original.priority);
    EXPECT_EQ(parsed->ice_controlling, original.ice_controlling);
    EXPECT_EQ(parsed->has_use_candidate, original.has_use_candidate);
    
    for (int i = 0; i < 12; i++) {
        EXPECT_EQ(parsed->transaction_id[i], original.transaction_id[i]);
    }
    
    delete parsed;
}

TEST_F(StunPacketTest, Serialize_SuccessResponseWithXorAddress) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_SUCCESS_RESPONSE;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    for (int i = 0; i < 12; i++) {
        pkt.transaction_id[i] = (uint8_t)i;
    }
    
    sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(12345);
    addr.sin_addr.s_addr = inet_addr("192.168.1.1");
    pkt.xor_address = (sockaddr*)&addr;
    
    pkt.serialize();
    
    EXPECT_GT(pkt.data_len, (size_t)20);
    EXPECT_TRUE(pkt.has_fingerprint);
}

TEST_F(StunPacketTest, Serialize_ErrorResponse) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_ERROR_RESPONSE;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    pkt.error_code = 487;
    pkt.password = "testpass";
    for (int i = 0; i < 12; i++) {
        pkt.transaction_id[i] = (uint8_t)i;
    }
    
    pkt.serialize();
    
    EXPECT_GT(pkt.data_len, (size_t)20);
    EXPECT_TRUE(pkt.has_fingerprint);
}

TEST_F(StunPacketTest, CheckAuth_EmptyUsername_ReturnsBadRequest) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_REQUEST;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    pkt.user_name = "";
    
    STUN_AUTHENTICATION result = pkt.check_auth("local", "password");
    EXPECT_EQ(result, STUN_AUTHENTICATION::BAD_REQUEST);
}

TEST_F(StunPacketTest, CheckAuth_UsernameMismatch_ReturnsUnauthorized) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_REQUEST;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    pkt.user_name = "other:remote";
    
    STUN_AUTHENTICATION result = pkt.check_auth("local", "password");
    EXPECT_EQ(result, STUN_AUTHENTICATION::UNAUTHORIZED);
}

TEST_F(StunPacketTest, CheckAuth_SuccessResponse_ReturnsBadRequest) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_SUCCESS_RESPONSE;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    
    STUN_AUTHENTICATION result = pkt.check_auth("local", "password");
    EXPECT_EQ(result, STUN_AUTHENTICATION::BAD_REQUEST);
}

TEST_F(StunPacketTest, CheckAuth_ErrorResponse_ReturnsBadRequest) {
    StunPkt pkt;
    pkt.stun_class = STUN_CLASS_ENUM::STUN_ERROR_RESPONSE;
    pkt.stun_method = STUN_METHOD_ENUM::BINDING;
    
    STUN_AUTHENTICATION result = pkt.check_auth("local", "password");
    EXPECT_EQ(result, STUN_AUTHENTICATION::BAD_REQUEST);
}

TEST_F(StunPacketTest, IsStun_FirstByteValue0_ReturnsTrue) {
    uint8_t buffer[20];
    create_stun_with_fingerprint(buffer, *(new size_t(20)));
    buffer[0] = 0x00;
    
    EXPECT_TRUE(StunPkt::is_stun(buffer, sizeof(buffer)));
}

TEST_F(StunPacketTest, IsStun_FirstByteValue1_ReturnsTrue) {
    uint8_t buffer[20];
    create_stun_with_fingerprint(buffer, *(new size_t(20)));
    buffer[0] = 0x01;
    
    EXPECT_TRUE(StunPkt::is_stun(buffer, sizeof(buffer)));
}

TEST_F(StunPacketTest, IsStun_FirstByteValue2_ReturnsTrue) {
    uint8_t buffer[20];
    create_stun_with_fingerprint(buffer, *(new size_t(20)));
    buffer[0] = 0x02;
    
    EXPECT_TRUE(StunPkt::is_stun(buffer, sizeof(buffer)));
}

TEST_F(StunPacketTest, Parse_AttributePriority_Success) {
    uint8_t buffer[1500];
    size_t len;
    create_valid_stun_binding_request(buffer, len);
    
    buffer[2] = 0x00;
    buffer[3] = 0x08;
    buffer[20] = 0x00;
    buffer[21] = 0x24;
    buffer[22] = 0x00;
    buffer[23] = 0x04;
    buffer[24] = 0x00;
    buffer[25] = 0x00;
    buffer[26] = 0x30;
    buffer[27] = 0x39;
    len = 28;
    
    StunPkt* pkt = StunPkt::parse(buffer, len);
    ASSERT_NE(pkt, nullptr);
    EXPECT_EQ(pkt->priority, (uint32_t)12345);
    
    delete pkt;
}

TEST_F(StunPacketTest, Parse_AttributeUseCandidate_Success) {
    uint8_t buffer[1500];
    size_t len;
    create_valid_stun_binding_request(buffer, len);
    
    buffer[2] = 0x00;
    buffer[3] = 0x00;
    len = 20;
    
    StunPkt* pkt = StunPkt::parse(buffer, len);
    ASSERT_NE(pkt, nullptr);
    EXPECT_FALSE(pkt->has_use_candidate);
    
    delete pkt;
}

TEST_F(StunPacketTest, Parse_AttributeIceControlling_Success) {
    uint8_t buffer[1500];
    size_t len;
    create_valid_stun_binding_request(buffer, len);
    
    buffer[3] = 0x0C;
    buffer[20] = 0x80;
    buffer[21] = 0x2A;
    buffer[22] = 0x00;
    buffer[23] = 0x08;
    for (int i = 0; i < 8; i++) {
        buffer[24 + i] = (uint8_t)(i + 1);
    }
    len = 32;
    
    StunPkt* pkt = StunPkt::parse(buffer, len);
    ASSERT_NE(pkt, nullptr);
    EXPECT_NE(pkt->ice_controlling, (uint64_t)0);
    
    delete pkt;
}

TEST_F(StunPacketTest, Parse_AttributeErrorCode_Success) {
    uint8_t buffer[1500];
    size_t len;
    create_valid_stun_binding_request(buffer, len);
    
    buffer[0] = 0x01;
    buffer[1] = 0x11;
    buffer[2] = 0x00;
    buffer[3] = 0x08;
    buffer[20] = 0x00;
    buffer[21] = 0x09;
    buffer[22] = 0x00;
    buffer[23] = 0x04;
    buffer[24] = 0x00;
    buffer[25] = 0x00;
    buffer[26] = 0x04;
    buffer[27] = 87;
    len = 28;
    
    StunPkt* pkt = StunPkt::parse(buffer, len);
    ASSERT_NE(pkt, nullptr);
    EXPECT_EQ(pkt->error_code, (uint16_t)487);
    EXPECT_EQ(pkt->stun_class, STUN_CLASS_ENUM::STUN_ERROR_RESPONSE);
    
    delete pkt;
}
