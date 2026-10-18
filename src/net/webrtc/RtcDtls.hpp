#ifndef RTC_DTLS_HPP
#define RTC_DTLS_HPP
#include "SrtpSession.hpp"
#include "TimerInterf.hpp"
#include <vector>
#include <map>
#include <unordered_map>
#include <string>
#include <stdint.h>
#include <stddef.h>
#include <assert.h>
#include <stdio.h>
#include <openssl/asn1.h>
#include <openssl/bn.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/rsa.h>
#include <openssl/ssl.h>

namespace nsMedia {

#define SSL_READ_BUFFER_SIZE 65536

typedef enum
{
    DTLS_NEW = 1,
    DTLS_CONNECTING,
    DTLS_CONNECTED,
    DTLS_FAILED,
    DTLS_CLOSED
} DTLS_STATE;

typedef enum
{
    ROLE_NONE = 0,
    ROLE_AUTO = 1,
    ROLE_CLIENT,
    ROLE_SERVER
} DTLS_ROLE;

typedef enum
{
    NONE                    = 0,
    AES_CM_128_HMAC_SHA1_80 = 1,
    AES_CM_128_HMAC_SHA1_32,
    AEAD_AES_256_GCM,
    AEAD_AES_128_GCM
} crypto_suite_enum;

typedef enum
{
    FINGER_NONE = 0,
    FINGER_SHA1 = 1,
    FINGER_SHA224,
    FINGER_SHA256,
    FINGER_SHA384,
    FINGER_SHA512
}finger_print_algorithm_enum;

typedef struct srtp_crypto_suite_map_s
{
    crypto_suite_enum crypto_suite;
    std::string name;
} SrtpCryptoSuiteMap;

typedef struct finger_print_info_s
{
    finger_print_algorithm_enum algorithm = FINGER_NONE;
    std::string value;
} FingerPrintInfo;

extern std::vector<SrtpCryptoSuiteMap> srtp_crypto_suite_vec;
extern std::unordered_map<std::string, finger_print_algorithm_enum> string2finger_print_algorithm;
extern std::map<finger_print_algorithm_enum, std::string> finger_print_algorithm2String;

class RtcSession;

class RtcDtls : public TimerInterface
{
public:
    RtcDtls(RtcSession* session, EnvironmentBase* _env);
    virtual ~RtcDtls();

public:
    void start(DTLS_ROLE role_mode);
    void handle_dtls_data(const uint8_t* data, size_t data_len);
    void on_ssl_info(int type, int value);

private:
    bool check_status(int ret_code);
    void send_pending_dtls_data();
    bool process_handshake();
    bool check_remote_fingerprint();
    CRYPTO_SUITE_ENUM get_srtp_crypto_suite();
    void extract_srtp_keys(CRYPTO_SUITE_ENUM srtp_suite);

protected:
    virtual void on_timer() override;
    
public:
    static void dtls_init(const std::string& key_file, const std::string& cert_file);
    static int on_ssl_certificate_verify(int, X509_STORE_CTX*);
    static bool is_dtls(const uint8_t* data, size_t len);
    static void release_dtls();
public:
    static std::vector<FingerPrintInfo> s_local_fingerprint_vec;
    
    static X509* s_certificate;
    static EVP_PKEY* s_privatekey;
    static SSL_CTX* s_ssl_ctx;

public:
    DTLS_STATE state;
    DTLS_ROLE role;
    FingerPrintInfo remote_finger_print;
    std::string remote_cert;

private://for dtls
    SSL* m_ssl = nullptr;
    BIO* m_ssl_bio_read  = nullptr; // The BIO from which ssl reads.
    BIO* m_ssl_bio_write = nullptr; // The BIO in which ssl writes.
    uint8_t* m_ssl_read_buffer = nullptr;
    bool m_handshake_done = false;//[todo]目前使用这个标志控制dtsl是断开还是链接

    RtcSession* m_session = nullptr;
};

}

#endif//RTC_DTLS_HPP
