#include "RtcDtls.hpp"
#include "config.hpp"
#include "logger.hpp"
#include "RtcSession.hpp"
#include "SrtpSession.hpp"

#include <openssl/x509.h>
#include <string>
#include <stdio.h>
#include <openssl/asn1.h>
#include <openssl/bn.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/rsa.h>
#include <openssl/ssl.h>

namespace nsMedia {

static const size_t SRTP_MASTER_KEY_LENGTH = 16;
static const size_t SRTP_MASTER_SALT_LENGTH = 14;
static const size_t SRTP_MASTER_LENGTH = SRTP_MASTER_KEY_LENGTH + SRTP_MASTER_SALT_LENGTH;

static const size_t SRTP_AESGCM_256_MASTER_KEY_LENGTH = 32;
static const size_t SRTP_AESGCM_256_MASTER_SALT_LENGTH = 12;
static const size_t SRTP_AESGCM_256_MASTER_LENGTH = SRTP_AESGCM_256_MASTER_KEY_LENGTH + SRTP_AESGCM_256_MASTER_SALT_LENGTH;

static const size_t SRTP_AESGCM_128_MASTER_KEY_LENGTH  = 16;
static const size_t SRTP_AESGCM_128_MASTER_SALT_LENGTH = 12;
static const size_t SRTP_AESGCM_128_MASTER_LENGTH = (SRTP_AESGCM_128_MASTER_KEY_LENGTH + SRTP_AESGCM_128_MASTER_SALT_LENGTH);

std::vector<SrtpCryptoSuiteMap> srtp_crypto_suite_vec =
{
    { AEAD_AES_256_GCM, "SRTP_AEAD_AES_256_GCM" },
    { AEAD_AES_128_GCM, "SRTP_AEAD_AES_128_GCM" },
    { AES_CM_128_HMAC_SHA1_80, "SRTP_AES128_CM_SHA1_80" },
    { AES_CM_128_HMAC_SHA1_32, "SRTP_AES128_CM_SHA1_32" }
};

std::unordered_map<std::string, finger_print_algorithm_enum> string2finger_print_algorithm =
{
    { "sha-1",   FINGER_SHA1   },
    { "sha-224", FINGER_SHA224 },
    { "sha-256", FINGER_SHA256 },
    { "sha-384", FINGER_SHA384 },
    { "sha-512", FINGER_SHA512 }
};

std::map<finger_print_algorithm_enum, std::string> finger_print_algorithm2String =
{
    { FINGER_SHA1,   std::string("sha-1")   },
    { FINGER_SHA224, std::string("sha-224") },
    { FINGER_SHA256, std::string("sha-256") },
    { FINGER_SHA384, std::string("sha-384") },
    { FINGER_SHA512, std::string("sha-512") }
};

std::vector<SRTP_CRYPTO_SUITE_ENTRY> srtp_crypto_suites =
{
    { CRYPTO_SUITE_AEAD_AES_256_GCM, "SRTP_AEAD_AES_256_GCM" },
    { CRYPTO_SUITE_AEAD_AES_128_GCM, "SRTP_AEAD_AES_128_GCM" },
    { CRYPTO_SUITE_AES_CM_128_HMAC_SHA1_80, "SRTP_AES128_CM_SHA1_80" },
    { CRYPTO_SUITE_AES_CM_128_HMAC_SHA1_32, "SRTP_AES128_CM_SHA1_32" }
};

std::vector<FingerPrintInfo> RtcDtls::s_local_fingerprint_vec;

X509* RtcDtls::s_certificate    = nullptr;
EVP_PKEY* RtcDtls::s_privatekey = nullptr;
SSL_CTX* RtcDtls::s_ssl_ctx     = nullptr;

void ssl_info_callback(const SSL* ssl, int type, int value) {
    static_cast<RtcDtls*>(SSL_get_ex_data(ssl, 0))->on_ssl_info(type, value);
}

void RtcDtls::release_dtls(){
    if(s_ssl_ctx){
        SSL_CTX_free(s_ssl_ctx);
        s_ssl_ctx = nullptr;
    }
    if(s_privatekey){
        EVP_PKEY_free(s_privatekey);
        s_privatekey = nullptr;
    }
    if(s_certificate){
        X509_free(s_certificate);
        s_certificate = nullptr;
    }
}

void RtcDtls::dtls_init(const std::string& key_file, const std::string& cert_file) {
    FILE* fh = fopen(cert_file.c_str(), "r");
    if (!fh) {
        MS_THROW_ERROR("open cert file(%s) error", cert_file.c_str());
    }

    s_certificate = PEM_read_X509(fh, nullptr, nullptr, nullptr);
    if (!s_certificate) {
        MS_THROW_ERROR("read certificate file error");
    }

    fclose(fh);

    fh = fopen(key_file.c_str(), "r");
    if (!fh) {
        MS_THROW_ERROR("open key file(%s) error", key_file.c_str());
    }

    s_privatekey = PEM_read_PrivateKey(fh, nullptr, nullptr, nullptr);
    if (!s_privatekey) {
        MS_THROW_ERROR("read key file error");
    }

    fclose(fh);

    s_ssl_ctx = SSL_CTX_new(DTLS_method());
    if (!s_ssl_ctx) {
        MS_THROW_ERROR("create ssl context error");
    }
    SSL_CTX_set_security_level(s_ssl_ctx, 0);

    int ret = SSL_CTX_use_certificate(s_ssl_ctx, s_certificate);
    if (!ret) {
        MS_THROW_ERROR("use certificate error ");
    }

    ret = SSL_CTX_use_PrivateKey(s_ssl_ctx, s_privatekey);
    if (!ret) {
        MS_THROW_ERROR("use privatekey error");
    }

    ret = SSL_CTX_check_private_key(s_ssl_ctx);
    if (!ret) {
        MS_THROW_ERROR("check privatekey error");
    }

    // Set options.
    SSL_CTX_set_options(s_ssl_ctx,
                    SSL_OP_CIPHER_SERVER_PREFERENCE | SSL_OP_NO_TICKET |
                    SSL_OP_SINGLE_ECDH_USE | SSL_OP_NO_QUERY_MTU);
    
    SSL_CTX_set_session_cache_mode(s_ssl_ctx, SSL_SESS_CACHE_OFF);

    SSL_CTX_set_read_ahead(s_ssl_ctx, 1);

    SSL_CTX_set_verify_depth(s_ssl_ctx, 4);

    SSL_CTX_set_verify(s_ssl_ctx, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT,
                    on_ssl_certificate_verify);

    SSL_CTX_set_info_callback(s_ssl_ctx, ssl_info_callback);

    ret = SSL_CTX_set_cipher_list(s_ssl_ctx, "DEFAULT:!NULL:!aNULL:!SHA256:!SHA384:!aECDH:!AESGCM+AES256:!aPSK");
    if (!ret) {
        MS_THROW_ERROR("set cipher list error");
    }

    SSL_CTX_set_ecdh_auto(s_ssl_ctx, 1);

    int index = 0;
    std::string dtls_srtp_crypto;
    for (auto item : srtp_crypto_suite_vec) {
        if (index != 0) {
            dtls_srtp_crypto += ":";
        }

        dtls_srtp_crypto += item.name;
        index++;
    }

    LOG_D("dtls srtp crypto: %s", dtls_srtp_crypto.c_str());

    ret = SSL_CTX_set_tlsext_use_srtp(s_ssl_ctx, dtls_srtp_crypto.c_str());
    if (ret != 0) {
        MS_THROW_ERROR("init srtp tlsext error");
    }

    for (auto& item : string2finger_print_algorithm) {
        const std::string& algorithm_str      = item.first;
        finger_print_algorithm_enum algorithm = item.second;
        uint8_t bin_finger_print[EVP_MAX_MD_SIZE];
        char finger_print_sz[(EVP_MAX_MD_SIZE * 3) + 1];
        unsigned int size = 0;

        const EVP_MD* hash_function;

        switch(algorithm)
        {
            case FINGER_SHA1:
            {
                hash_function = EVP_sha1();
                break;
            }
            case FINGER_SHA224:
            {
                hash_function = EVP_sha224();
                break;
            }
            case FINGER_SHA256:
            {
                hash_function = EVP_sha256();
                break;
            }
            case FINGER_SHA384:
            {
                hash_function = EVP_sha384();
                break;
            }
            case FINGER_SHA512:
            {
                hash_function = EVP_sha512();
                break;
            }
            default:
            {
                MS_THROW_ERROR("unkown finger print type:%d", (int)algorithm);
            }
        }
        int ret = X509_digest(s_certificate, hash_function, bin_finger_print, &size);
        if (!ret) {
            MS_THROW_ERROR("X509_digest error");
        }
        for (unsigned int index = 0; index < size; index++)
        {
            std::sprintf(finger_print_sz + (index * 3), "%.2X:", bin_finger_print[index]);
        }
        finger_print_sz[(size * 3) - 1] = '\0';
        LOG_D("dtls %s fingerprint: %s", algorithm_str.c_str(), finger_print_sz);

        FingerPrintInfo info;

        info.algorithm = string2finger_print_algorithm[algorithm_str];
        info.value     = finger_print_sz;

        s_local_fingerprint_vec.push_back(info);
    }

    return;
}

int RtcDtls::on_ssl_certificate_verify(int, X509_STORE_CTX*) {
    LOG_I("ssl certificate verify callback: enable");
    return 1;
}

void RtcDtls::on_ssl_info(int type, int value) {
    std::string role;

    if ((type & SSL_ST_CONNECT) != 0)
        role = "client";
    else if ((type & SSL_ST_ACCEPT) != 0)
        role = "server";
    else
        role = "undefined";

    if ((type & SSL_CB_LOOP) != 0) {
        LOG_D("[role:%s, action:'%s']", role.c_str(), SSL_state_string_long(m_ssl));
    }
    else if ((type & SSL_CB_ALERT) != 0) {
        std::string alert_type;

        switch (*SSL_alert_type_string(value)) {
        case 'W':
            alert_type = "warning";
            break;
        case 'F':
            alert_type = "fatal";
            break;
        default:
            alert_type = "undefined";
        }

        if ((type & SSL_CB_READ) != 0) {
            // LOG_I("============%x,%d,%d",type, SSL_AD_CLOSE_NOTIFY, value );
            LOG_I("received DTLS %s alert: %s", alert_type.c_str(), SSL_alert_desc_string_long(value));
            if( value == 256 ){
                // [todo] 这里要找到value的宏定义，不能靠256判断
                m_handshake_done = false;
            }
        }
        else if ((type & SSL_CB_WRITE) != 0) {
            LOG_I("sending DTLS %s alert: %s", alert_type.c_str(), SSL_alert_desc_string_long(value));
        }
        else {
            LOG_I("DTLS %s alert: %s", alert_type.c_str(), SSL_alert_desc_string_long(value));
        }
    } else if ((type & SSL_CB_EXIT) != 0) {
        if (value == 0) {
            LOG_I("[role:%s, failed:'%s']", role.c_str(), SSL_state_string_long(m_ssl));
        }
        else if (value < 0) {
            LOG_I("role: %s, waiting:'%s']", role.c_str(), SSL_state_string_long(m_ssl));
        }
    } else if ((type & SSL_CB_HANDSHAKE_START) != 0) {
        LOG_I("DTLS handshake start");
    } else if ((type & SSL_CB_HANDSHAKE_DONE) != 0) {
        LOG_I("open ssl handshake done.");
        m_handshake_done = true;
    }

}

RtcDtls::RtcDtls(RtcSession* session, EnvironmentBase* _env): TimerInterface(_env, 5*1000)
    , m_session(session) {
    state = DTLS_NEW;
    role  = ROLE_SERVER;//role must be "server" in ice-lite mode.

    if(!s_ssl_ctx){
        // FATAL("ctx null\n");
        RtcDtls::dtls_init(g_cfg->webrtc.tls_key, g_cfg->webrtc.tls_cert);
    }

    m_ssl = SSL_new(s_ssl_ctx);
    if (!m_ssl) {
        ERR_print_errors_fp(stderr);
        MS_THROW_ERROR("ssl new error");
    }

    SSL_set_ex_data(m_ssl, 0, static_cast<void*>(this));

    m_ssl_bio_read = BIO_new(BIO_s_mem());

    if (!m_ssl_bio_read) {
        SSL_free(m_ssl);
        MS_THROW_ERROR("init ssl bio read error");
    }

    m_ssl_bio_write = BIO_new(BIO_s_mem());
    if (!m_ssl_bio_write) {
        BIO_free(m_ssl_bio_read);
        SSL_free(m_ssl);
        MS_THROW_ERROR("init ssl bio write error");
    }

    SSL_set_bio(m_ssl, m_ssl_bio_read, m_ssl_bio_write);

    const int dtls_mtu = 1350;
    SSL_set_mtu(m_ssl, dtls_mtu);
    DTLS_set_link_mtu(m_ssl, dtls_mtu);

    m_ssl_read_buffer = new uint8_t[SSL_READ_BUFFER_SIZE];

    LOG_I("rtc_dtls construct ok...");
    //DTLS_set_timer_cb(m_ssl, on_ssl_dtls_timer);
}

RtcDtls::~RtcDtls() {
    if (m_ssl) {
        SSL_free(m_ssl);
        m_ssl = nullptr;
        m_ssl_bio_read  = nullptr;
        m_ssl_bio_write = nullptr;
    }

    if (m_ssl_read_buffer) {
        delete[] m_ssl_read_buffer;
        m_ssl_read_buffer = nullptr;
    }
    SSL_CTX_free(s_ssl_ctx);
    s_ssl_ctx = nullptr;
    s_local_fingerprint_vec.clear();
}

void RtcDtls::start(DTLS_ROLE role_mode) {
    assert(role_mode == ROLE_SERVER);

    if (this->state != DTLS_NEW) {
        return;
    }
    this->role  = role_mode;
    this->state = DTLS_CONNECTING;

    LOG_I("rtc dtls start, role mode:%d", (int)role_mode);

    SSL_set_accept_state(m_ssl);
    SSL_do_handshake(m_ssl);

    //only for dtls client role mode
    //send_pending_dtls_data();

    return;
}

void RtcDtls::on_timer() {
    if (m_handshake_done) {
        LOG_I("the rtc dtls handshake is done, so cancel the timer.");
        return;
    }

    LOG_I("------------ rtc dtls on timer --------------");
    DTLSv1_handle_timeout(m_ssl);

    send_pending_dtls_data();

    //start_timer();
}

void RtcDtls::handle_dtls_data(const uint8_t* data, size_t data_len) {
    int written = BIO_write(this->m_ssl_bio_read, (void*)data, (int)data_len);
    if (written != (int)data_len) {
        LOG_W("bio write len(%d) is not equal to input data len(%lu)", written, data_len);
    } else {
        LOG_I("bio write len:%d ok", written);
    }

    int read = SSL_read(m_ssl, (void*)m_ssl_read_buffer, SSL_READ_BUFFER_SIZE);

    LOG_I("ssl read buffer len:%d", read);

    send_pending_dtls_data();

    if (!check_status(read)) {
        return;
    }

    //start_timer();
}

void RtcDtls::send_pending_dtls_data() {
    if (BIO_eof(this->m_ssl_bio_write)) {
        return;
    }

    int64_t read = 0;
    char* data = nullptr;

    read = BIO_get_mem_data(m_ssl_bio_write, &data);
    if (read <= 0) {
        LOG_E("BIO_get_mem_data return %ld", read);
        return;
    }

    LOG_I("dtls data is ready to be sent to the client, length:%ld", read);

    // The write BIO may hold several DTLS records accumulated in one
    // handshake flight. Sending them as a single UDP datagram can exceed
    // the link MTU and trigger IP fragmentation, which some environments
    // drop silently. Split the buffer on DTLS record boundaries so each
    // datagram stays within the MTU.
    // DTLS record header: content type(1) + version(2) + epoch(2)
    //                     + sequence(6) + length(2)
    int64_t offset = 0;
    while (offset + 13 <= read) {
        uint16_t record_len = (uint16_t)(((uint8_t)data[offset + 11] << 8)
                                | (uint8_t)data[offset + 12]);
        int64_t record_total = 13 + (int64_t)record_len;
        if (offset + record_total > read) {
            // Truncated tail should not happen; drop it to stay safe.
            LOG_E("dtls write bio tail is truncated, offset:%ld, read:%ld", offset, read);
            break;
        }
        m_session->send_plaintext_data((uint8_t*)data + offset, (size_t)record_total);
        offset += record_total;
    }

    (void)BIO_reset(m_ssl_bio_write);
}

bool RtcDtls::check_status(int ret_code) {
    int err = SSL_get_error(m_ssl, ret_code);

    switch (err)
    {
        case SSL_ERROR_NONE:
            LOG_E("SSL status: SSL_ERROR_NONE");
            break;

        case SSL_ERROR_SSL:
            LOG_E("SSL status: SSL_ERROR_SSL");
            break;

        case SSL_ERROR_WANT_READ:
            //LOG_E("SSL status: SSL_ERROR_WANT_READ");
            break;

        case SSL_ERROR_WANT_WRITE:
            LOG_E("SSL status: SSL_ERROR_WANT_WRITE");
            break;

        case SSL_ERROR_WANT_X509_LOOKUP:
            LOG_E("SSL status: SSL_ERROR_WANT_X509_LOOKUP");
            break;

        case SSL_ERROR_SYSCALL:
            LOG_E("SSL status: SSL_ERROR_SYSCALL");
            break;

        case SSL_ERROR_ZERO_RETURN:
            LOG_E("SSL status: SSL_ERROR_ZERO_RETURN");
            break;

        case SSL_ERROR_WANT_CONNECT:
            LOG_E("SSL status: SSL_ERROR_WANT_CONNECT");
            break;

        case SSL_ERROR_WANT_ACCEPT:
            LOG_E("SSL status: SSL_ERROR_WANT_ACCEPT");
            break;

        default:
            LOG_E("SSL status: unknown error");
    }

    if (m_handshake_done) {
        if (this->remote_finger_print.algorithm != FINGER_NONE) {
            LOG_I("start processing handshake...");
            return process_handshake();
        }
    }
    return true;
}

bool RtcDtls::process_handshake() {
    if (!check_remote_fingerprint()) {
        LOG_E("check remote fingerprint error");
        this->state = DTLS_FAILED;
        return false;
    }

    CRYPTO_SUITE_ENUM srtp_suite = get_srtp_crypto_suite();

    if (srtp_suite == CRYPTO_SUITE_NONE) {
        this->state = DTLS_FAILED;
        LOG_E("get_srtp_crypto_suite fail");
        return false;
    }

    LOG_I("get srtp crypto suite:%d", (int)srtp_suite);

    extract_srtp_keys(srtp_suite);

    return true;
}

void RtcDtls::extract_srtp_keys(CRYPTO_SUITE_ENUM srtp_suite) {
    size_t srtp_keylength{ 0 };
    size_t srtp_saltlength{ 0 };
    size_t srtp_masterlength{ 0 };

    switch (srtp_suite)
    {
        case CRYPTO_SUITE_AES_CM_128_HMAC_SHA1_80:
        case CRYPTO_SUITE_AES_CM_128_HMAC_SHA1_32:
        {
            srtp_keylength    = SRTP_MASTER_KEY_LENGTH;
            srtp_saltlength   = SRTP_MASTER_SALT_LENGTH;
            srtp_masterlength = SRTP_MASTER_LENGTH;
            break;
        }

        case CRYPTO_SUITE_AEAD_AES_256_GCM:
        {
            srtp_keylength    = SRTP_AESGCM_256_MASTER_KEY_LENGTH;
            srtp_saltlength   = SRTP_AESGCM_256_MASTER_SALT_LENGTH;
            srtp_masterlength = SRTP_AESGCM_256_MASTER_LENGTH;
            break;
        }

        case CRYPTO_SUITE_AEAD_AES_128_GCM:
        {
            srtp_keylength    = SRTP_AESGCM_128_MASTER_KEY_LENGTH;
            srtp_saltlength   = SRTP_AESGCM_128_MASTER_SALT_LENGTH;
            srtp_masterlength = SRTP_AESGCM_128_MASTER_LENGTH;

            break;
        }
        default:
        {
            MS_THROW_ERROR("unknown srtp crypto suite");
        }
    }

    uint8_t* srtp_material = new uint8_t[srtp_masterlength * 2];
    uint8_t* srtp_local_key  = nullptr;
    uint8_t* srtp_local_salt = nullptr;
    uint8_t* srtp_remote_key = nullptr;
    uint8_t* srtp_remote_salt = nullptr;
    
    uint8_t* srtp_local_masterkey  = new uint8_t[srtp_masterlength];
    uint8_t* srtp_remote_masterkey = new uint8_t[srtp_masterlength];

    int ret = SSL_export_keying_material(m_ssl, srtp_material, srtp_masterlength * 2,
                            "EXTRACTOR-dtls_srtp", 19, nullptr, 0, 0);

    if (ret != 1) {
        LOG_E("SSL_export_keying_material error:%d", ret);
        delete[] srtp_material;
        delete[] srtp_local_masterkey;
        delete[] srtp_remote_masterkey;
        return;
    }


    srtp_remote_key  = srtp_material;
    srtp_local_key   = srtp_remote_key + srtp_keylength;
    srtp_remote_salt = srtp_local_key + srtp_keylength;
    srtp_local_salt  = srtp_remote_salt + srtp_saltlength;

        
    memcpy(srtp_local_masterkey, srtp_local_key, srtp_keylength);
    memcpy(srtp_local_masterkey + srtp_keylength, srtp_local_salt, srtp_saltlength);

    // Create the SRTP remote master key.
    memcpy(srtp_remote_masterkey, srtp_remote_key, srtp_keylength);
    memcpy(srtp_remote_masterkey + srtp_keylength, srtp_remote_salt, srtp_saltlength);


    this->state = DTLS_CONNECTED;

    LOG_I("srtp call dtls connected....");

    //set srtp parameters
    this->m_session->on_dtls_connected(srtp_suite,
                srtp_local_masterkey, srtp_masterlength,
                srtp_remote_masterkey, srtp_masterlength,
                this->remote_cert);

    delete[] srtp_material;
    delete[] srtp_local_masterkey;
    delete[] srtp_remote_masterkey;

    return;
}

CRYPTO_SUITE_ENUM RtcDtls::get_srtp_crypto_suite() {
    CRYPTO_SUITE_ENUM srtp_suite = CRYPTO_SUITE_NONE;
    SRTP_PROTECTION_PROFILE* srtp_profile = SSL_get_selected_srtp_profile(m_ssl);

    if (!srtp_profile) {
        return srtp_suite;
    }

    for (auto& item_suite : srtp_crypto_suites) {
        if (strcmp(item_suite.name, srtp_profile->name) == 0) {
            srtp_suite = item_suite.crypto_suite;
            break;
        }
    }

    LOG_I("get srtp crypto suite:%d", (int)srtp_suite);
    return srtp_suite;
}

bool RtcDtls::check_remote_fingerprint() {
    if (this->remote_finger_print.algorithm == FINGER_NONE) {
        LOG_E("remote fingerprint algorithm(%d) error", this->remote_finger_print.algorithm);
        return false;
    }

    X509* certificate = nullptr;
    uint8_t binary_fingerprint[EVP_MAX_MD_SIZE];
    unsigned int size{ 0 };
    char hex_fingerprint[(EVP_MAX_MD_SIZE * 3) + 1];
    const EVP_MD* hash_function;
    int ret;

    certificate = SSL_get_peer_certificate(m_ssl);

    if (!certificate) {
        LOG_E("no certificate was provided by the peer");
        return false;
    }

    switch (remote_finger_print.algorithm)
    {
        case FINGER_SHA1:
            hash_function = EVP_sha1();
            break;

        case FINGER_SHA224:
            hash_function = EVP_sha224();
            break;

        case FINGER_SHA256:
            hash_function = EVP_sha256();
            break;

        case FINGER_SHA384:
            hash_function = EVP_sha384();
            break;

        case FINGER_SHA512:
            hash_function = EVP_sha512();
            break;

        default:
            MS_THROW_ERROR("unknown algorithm:%d", (int)remote_finger_print.algorithm);
    }

    // Compare the remote fingerprint with the value given via signaling.
    ret = X509_digest(certificate, hash_function, binary_fingerprint, &size);
    if (ret == 0) {
        LOG_E("X509_digest() failed");
        X509_free(certificate);
        return false;
    }

    // Convert to hexadecimal format in uppercase with colons.
    for (unsigned int i{ 0 }; i < size; ++i) {
        std::sprintf(hex_fingerprint + (i * 3), "%.2X:", binary_fingerprint[i]);
    }
    hex_fingerprint[(size * 3) - 1] = '\0';

    if (this->remote_finger_print.value != hex_fingerprint) {
        LOG_W("fingerprint in the remote certificate (%s) does not match the announced one (%s)",
                hex_fingerprint, this->remote_finger_print.value.c_str());
        X509_free(certificate);
        return false;
    }

    // Get the remote certificate in PEM format.
    BIO* bio = BIO_new(BIO_s_mem());

    (void)BIO_set_close(bio, BIO_CLOSE);

    ret = PEM_write_bio_X509(bio, certificate);

    if (ret != 1) {
        LOG_E("PEM_write_bio_X509() failed");
        X509_free(certificate);
        BIO_free(bio);
        return false;
    }

    BUF_MEM* mem;
    BIO_get_mem_ptr(bio, &mem);
    if (!mem || !mem->data || mem->length == 0) {
        LOG_E("BIO_get_mem_ptr() failed");
        X509_free(certificate);
        BIO_free(bio);
        return false;
    }

    this->remote_cert = std::string(mem->data, mem->length);
    LOG_D("udpate remote cert:\n%s", this->remote_cert.c_str());

    X509_free(certificate);
    BIO_free(bio);

    return true;
}

bool RtcDtls::is_dtls(const uint8_t* data, size_t len) {
    //https://tools.ietf.org/html/draft-ietf-avtcore-rfc5764-mux-fixes
    return ((len >= 13) && (data[0] > 19 && data[0] < 64));
}

}