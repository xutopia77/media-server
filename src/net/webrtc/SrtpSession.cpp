#include "SrtpSession.hpp"
#include "logger.hpp"
#include "srtp.h"
#include <vector>
#include <cstring>
#include <netinet/in.h>
namespace nsMedia {

std::vector<const char*> SrtpSession::errors =
{
    // From 0 (srtp_err_status_ok) to 24 (srtp_err_status_pfkey_err).
    "success (srtp_err_status_ok)",
    "unspecified failure (srtp_err_status_fail)",
    "unsupported parameter (srtp_err_status_bad_param)",
    "couldn't allocate memory (srtp_err_status_alloc_fail)",
    "couldn't deallocate memory (srtp_err_status_dealloc_fail)",
    "couldn't initialize (srtp_err_status_init_fail)",
    "can’t process as much data as requested (srtp_err_status_terminus)",
    "authentication failure (srtp_err_status_auth_fail)",
    "cipher failure (srtp_err_status_cipher_fail)",
    "replay check failed (bad index) (srtp_err_status_replay_fail)",
    "replay check failed (index too old) (srtp_err_status_replay_old)",
    "algorithm failed test routine (srtp_err_status_algo_fail)",
    "unsupported operation (srtp_err_status_no_such_op)",
    "no appropriate context found (srtp_err_status_no_ctx)",
    "unable to perform desired validation (srtp_err_status_cant_check)",
    "can’t use key any more (srtp_err_status_key_expired)",
    "error in use of socket (srtp_err_status_socket_err)",
    "error in use POSIX signals (srtp_err_status_signal_err)",
    "nonce check failed (srtp_err_status_nonce_bad)",
    "couldn’t read data (srtp_err_status_read_fail)",
    "couldn’t write data (srtp_err_status_write_fail)",
    "error parsing data (srtp_err_status_parse_err)",
    "error encoding data (srtp_err_status_encode_err)",
    "error while using semaphores (srtp_err_status_semaphore_err)",
    "error while using pfkey (srtp_err_status_pfkey_err)"
};

void SrtpSession::deinit() {
    srtp_shutdown();
}

void SrtpSession::init() {
    LOG_I("init libsrtp version: <%s>", srtp_get_version_string());

    srtp_err_status_t err = srtp_init();
    if ((err != srtp_err_status_ok)) {
        MS_THROW_ERROR("set srtp_init error: %s", SrtpSession::errors.at(err));
    }

    err = srtp_install_event_handler(static_cast<srtp_event_handler_func_t*>(SrtpSession::on_srtp_event));
    if ((err != srtp_err_status_ok)) {
        MS_THROW_ERROR("set srtp_install_event_handler error: %s", SrtpSession::errors.at(err));
    }
    LOG_D("srtp session init ok...");
}

void SrtpSession::on_srtp_event(srtp_event_data_t* data) {
    switch (data->event)
    {
        case event_ssrc_collision:
            LOG_W("SSRC collision occurred");
            break;

        case event_key_soft_limit:
            LOG_W("stream reached the soft key usage limit and will expire soon");
            break;

        case event_key_hard_limit:
            LOG_W("stream reached the hard key usage limit and has expired");
            break;

        case event_packet_index_limit:
            LOG_W("stream reached the hard packet limit (2^48 packets)");
            break;
        default:
            LOG_E("unkown srtp event:%d", data->event);
    }
}

SrtpSession::SrtpSession(SRTP_SESSION_TYPE session_type, CRYPTO_SUITE_ENUM suite, uint8_t* key, size_t key_len)
{
    srtp_policy_t policy;

    std::memset((void*)&policy, 0, sizeof(srtp_policy_t));

    std::string suite_desc;
    switch (suite)
    {
        case CRYPTO_SUITE_AES_CM_128_HMAC_SHA1_80:
        {
            suite_desc = "CRYPTO_SUITE_AES_CM_128_HMAC_SHA1_80";
            srtp_crypto_policy_set_aes_cm_128_hmac_sha1_80(&policy.rtp);
            srtp_crypto_policy_set_aes_cm_128_hmac_sha1_80(&policy.rtcp);
            break;
        }
        case CRYPTO_SUITE_AES_CM_128_HMAC_SHA1_32:
        {
            suite_desc = "CRYPTO_SUITE_AES_CM_128_HMAC_SHA1_32";
            srtp_crypto_policy_set_aes_cm_128_hmac_sha1_32(&policy.rtp);
            srtp_crypto_policy_set_aes_cm_128_hmac_sha1_32(&policy.rtcp);
            break;
        }
        case CRYPTO_SUITE_AEAD_AES_256_GCM:
        {
            suite_desc = "CRYPTO_SUITE_AEAD_AES_256_GCM";
            srtp_crypto_policy_set_aes_gcm_256_16_auth(&policy.rtp);
            srtp_crypto_policy_set_aes_gcm_256_16_auth(&policy.rtcp);
            break;
        }
        case CRYPTO_SUITE_AEAD_AES_128_GCM:
        {
            suite_desc = "CRYPTO_SUITE_AEAD_AES_128_GCM";
            srtp_crypto_policy_set_aes_gcm_128_16_auth(&policy.rtp);
            srtp_crypto_policy_set_aes_gcm_128_16_auth(&policy.rtcp);
            break;
        }
        default:
        {
            MS_THROW_ERROR("unknown srtp crypto suite:%d", (int)suite);
        }
    }

    if ((int)key_len != policy.rtp.cipher_key_len) {
        MS_THROW_ERROR("key length(%d) error, configure key length(%d)",
                (int)key_len, policy.rtp.cipher_key_len);
    }

    std::string session_desc;
    switch (session_type)
    {
        case SRTP_SESSION_IN_TYPE:
        {
            session_desc = "srtp read";
            policy.ssrc.type = ssrc_any_inbound;
            break;
        }
        case SRTP_SESSION_OUT_TYPE:
        {
            session_desc = "srtp write";
            policy.ssrc.type = ssrc_any_outbound;
            break;
        }
        default:
        {
            MS_THROW_ERROR("unknown srtp session type:%d", (int)session_type);
        }
    }

    policy.ssrc.value      = 0;
    policy.key             = key;
    policy.allow_repeat_tx = 1;
    policy.window_size     = 8192;
    policy.next            = nullptr;

    srtp_err_status_t err = srtp_create(&m_session, &policy);

    if (err != srtp_err_status_ok)
        MS_THROW_ERROR("srtp_create error: %s", SrtpSession::errors.at(err));
    LOG_I("srtp session construct, type:<%s>, suite:%s",
        session_desc.c_str(), suite_desc.c_str());
}

SrtpSession::~SrtpSession() {
    if (m_session != nullptr) {
        srtp_err_status_t err = srtp_dealloc(m_session);

        if (err != srtp_err_status_ok)
            LOG_E("srtp_dealloc error: %s", SrtpSession::errors.at(err));
    }
}

bool SrtpSession::encrypt_rtp(uint8_t** data, size_t* len) {
    //#define SRTP_MAX_TRAILER_LEN (SRTP_MAX_TAG_LEN + SRTP_MAX_MKI_LEN)
    //SRTP_MAX_TRAILER_LEN=-16+128
    if (*len + SRTP_MAX_TRAILER_LEN > SRTP_ENCRYPT_BUFFER_SIZE) {
        LOG_E("fail to encrypt RTP packet, size too big (%lu bytes)", *len);
        return false;
    }

    std::memcpy(m_encrypt_buffer, *data, *len);

    srtp_err_status_t err = srtp_protect(m_session, (void*)(m_encrypt_buffer), (int*)(len));

    if (err != srtp_err_status_ok) {
        LOG_E("srtp_protect error: %s", SrtpSession::errors.at(err));
        return false;
    }

    *data = m_encrypt_buffer;
    return true;
}

bool SrtpSession::decrypt_srtp(uint8_t* data, size_t* len) {
    srtp_err_status_t err = srtp_unprotect(m_session, (void*)(data), (int*)(len));
    if (err != srtp_err_status_ok) {
        //LOG_E("srtp_unprotect error: <%s>, data len:%lu", SrtpSession::errors.at(err), *len);
        return false;
    }
    return true;
}

bool SrtpSession::encrypt_rtcp(uint8_t** data, size_t* len) {
    //#define SRTP_MAX_TRAILER_LEN (SRTP_MAX_TAG_LEN + SRTP_MAX_MKI_LEN)
    //SRTP_MAX_TRAILER_LEN=-16+128
    if (*len + SRTP_MAX_TRAILER_LEN > SRTP_ENCRYPT_BUFFER_SIZE) {
        LOG_E("fail to encrypt RTP packet, size too big (%lu bytes)", *len);
        return false;
    }

    std::memcpy(m_encrypt_buffer, *data, *len);

    srtp_err_status_t err = srtp_protect_rtcp(m_session, (void*)(m_encrypt_buffer), (int*)(len));

    if (err != srtp_err_status_ok) {
        LOG_E("srtp_protect_rtcp error: %s", SrtpSession::errors.at(err));
        return false;
    }

    *data = m_encrypt_buffer;
    return true;
}

bool SrtpSession::decrypt_srtcp(uint8_t* data, size_t* len) {
    srtp_err_status_t err = srtp_unprotect_rtcp(m_session, (void*)(data), (int*)(len));
    if (err != srtp_err_status_ok) {
        //LOG_E("srtp_unprotect_rtcp error: %s", SrtpSession::errors.at(err));
        return false;
    }
    return true;
}

void SrtpSession::remove_stream(uint32_t ssrc) {
    srtp_remove_stream(m_session, (uint32_t)(_x_htonl(ssrc)));
    return;
}
}