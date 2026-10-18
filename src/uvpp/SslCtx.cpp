
#include "LogWriter.hpp"
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#ifdef _SUP_SSL_

#include <cassert>
#include "SslCtx.hpp"

namespace uv {


SslCtxSession::~SslCtxSession() { }

int SslCtxSession::uv__tls_close() {
    if (!m_ssl) { return -1; }
    int rv = 0;
    rv = SSL_shutdown(m_ssl);
    tls_err_hdlr(rv, "shut_down");
    if (rv == 0) {
        m_oprn_state = STATE_CLOSING;
        rv = SSL_shutdown(m_ssl);
        tls_err_hdlr(rv, "shut_down");
    }
    if (rv == 1) { m_oprn_state = STATE_CLOSING; }

    SSL_free(m_ssl);
    m_ssl = NULL;

    // // [todo] 如何正确的释放
    // BIO_free(m_ssl_bio);
    // m_ssl_bio = NULL;
    BIO_free(m_app_bio);
    m_app_bio = NULL;

    // if (m_ctp_conn) { m_ctp_conn->close(nullptr); }
    // else { m_cli->close(nullptr); }
    return rv;
}

void SslCtxSession::tls_engine_stop() {
    if (!m_ssl) { return ; }

    // int rv = SSL_shutdown(m_ssl);
    // tls_err_hdlr(rv);
    // if (rv == 0) {
    //     m_oprn_state = STATE_CLOSING;
    //     rv = SSL_shutdown(m_ssl);
    //     tls_err_hdlr(rv);
    // }
    // if (rv == 1) { m_oprn_state = STATE_CLOSING; }

    // BIO_free(m_ssl_bio);
    // m_ssl_bio = NULL;
    BIO_free(m_app_bio);
    m_app_bio = NULL;

    // ERR_remove_state(0);
    // ENGINE_cleanup();
    CONF_modules_unload(1);
    // ERR_free_strings();
    // EVP_cleanup();
    //sk_SSL_COMP_free(SSL_COMP_get_compression_methods());
    //SSL_COMP_free_compression_methods();
    // CRYPTO_cleanup_all_ex_data();

    SSL_free(m_ssl);
    m_ssl = NULL;

    SSL_CTX *ctx = m_ssl_ctx->m_ctx;

    SSL_CTX_free(ctx);
    m_ssl_ctx->m_ctx = NULL;
}

int SslCtxSession::do_handshake() {
    if (m_oprn_state & STATE_IO) { return 1; }
    int rv = 0;
    rv = SSL_do_handshake(m_ssl);
    tls_err_hdlr(rv, "do_handle");
    m_oprn_state = STATE_HANDSHAKING;
    if (rv == 1) {
        m_oprn_state = STATE_IO;
        NET_LOG_D("ssl handle over");
        if (m_on_con_cbk) {
            m_on_con_cbk();
        }
    }
    return rv;
}

uv_buf_t SslCtxSession::encode_data(const uint8_t *_buf, size_t _len) {
    int rv = SSL_write(m_ssl, _buf, _len);
    if (rv <= 0) {
        int ssl_err = SSL_get_error(m_ssl, rv);
        NET_LOG_E("SSL_write failed with error: %d", ssl_err);
        uv_buf_t encoded_data = {0};
        return encoded_data;
    }
    
    uv_buf_t encoded_data = {0};
    int pending = BIO_pending(m_app_bio);
    if (pending > 0) {
        encoded_data.base = (char *)malloc(pending);
        encoded_data.len = pending;
        int read_rv = BIO_read(m_app_bio, encoded_data.base, pending);
        if (read_rv != pending) {
            NET_LOG_W("BIO_read returned %d, expected %d", read_rv, pending);
        }
    }
    
    return encoded_data;
}

bool SslCtxSession::uv_tls_write(const uint8_t *_buf, size_t _len) {
    const size_t SSL_MAX_RECORD_SIZE = 16384;
    size_t offset = 0;
    
    std::vector<char> all_encoded_data;
    
    while (offset < _len) {
        size_t chunk_size = std::min(SSL_MAX_RECORD_SIZE, _len - offset);
        
        int rv = SSL_write(m_ssl, _buf + offset, chunk_size);
        if (rv <= 0) {
            int ssl_err = SSL_get_error(m_ssl, rv);
            NET_LOG_E("SSL_write failed with error: %d at offset %zu", ssl_err, offset);
            return false;
        }
        
        int pending = BIO_pending(m_app_bio);
        if (pending > 0) {
            size_t old_size = all_encoded_data.size();
            all_encoded_data.resize(old_size + pending);
            int read_rv = BIO_read(m_app_bio, all_encoded_data.data() + old_size, pending);
            if (read_rv != pending) {
                NET_LOG_W("BIO_read returned %d, expected %d", read_rv, pending);
            }
        }
        
        offset += chunk_size;
    }
    
    if (!all_encoded_data.empty()) {
        try_send((uint8_t *)all_encoded_data.data(), all_encoded_data.size());
    }
    
    return true;
}

void SslCtxSession::stay_uptodate() {
    int pending = BIO_pending(m_app_bio);
    if (pending > 0) {
        uint8_t *buf = new uint8_t[pending];
        int rv = BIO_read(m_app_bio, buf, pending);
        assert(rv == pending);
        rv = try_send(buf, pending);
        assert(rv == pending);
        delete[] buf;
    }
}

//handle only non fatal error currently
int SslCtxSession::tls_err_hdlr(const int err_code, std::string _desc) {
    if (err_code > 0) { return err_code; }
    const char* error_string = "";
    int ssl_err_code = SSL_get_error(m_ssl, err_code);
    switch (ssl_err_code) {
    case SSL_ERROR_NONE: //0
    case SSL_ERROR_SSL:  // 1
        // ERR_print_errors_fp(stderr);
        error_string = ERR_error_string(err_code, NULL);
        NET_LOG_W("%s ssl err code=%d(%d),msg=%s", _desc.c_str(), err_code, ssl_err_code, error_string);
        //don't break, flush data first
    case SSL_ERROR_WANT_READ:        // 2
    case SSL_ERROR_WANT_WRITE:       // 3
    case SSL_ERROR_WANT_X509_LOOKUP: // 4
        stay_uptodate();
        break;
    case SSL_ERROR_ZERO_RETURN:  // 5
    case SSL_ERROR_SYSCALL:      //6
    case SSL_ERROR_WANT_CONNECT: //7
    case SSL_ERROR_WANT_ACCEPT:  //8
        // ERR_print_errors_fp(stderr);
        error_string = ERR_error_string(err_code, NULL);
        NET_LOG_W("%s ssl err code=%d(%d),msg=%s", _desc.c_str(), err_code, ssl_err_code, error_string);
    default: return err_code;
    }
    return err_code;
}

int SslCtxSession::tls_read(int _len) {
    if (!SSL_is_init_finished(m_ssl)) {
        if (1 != do_handshake()) {
            //recheck if handshake is complete now
            return STATE_HANDSHAKING;
        }
    }
    char rd_buf[2048*7] = {0};
    memset(rd_buf, 0, sizeof(rd_buf));
    char* buf_ptr = rd_buf;
    int rd_idx=0;

    int pendding_len = BIO_pending(m_ssl_bio);
    RD_RE:
    //clean the slate
    int rv = SSL_read(m_ssl, buf_ptr, pendding_len);

    if(rv>0){
        rd_idx += rv;
    }
    buf_ptr = rd_buf+rd_idx;

    if( BIO_pending(m_ssl_bio) > 0 ){
        NET_LOG_I("ssl on pure data= ori len=%d,rv=%d,pend=%d(%d),rd_idx=%d, reread", _len, rv, BIO_pending(m_ssl_bio), pendding_len, rd_idx);
        goto  RD_RE;
    }
    NET_LOG_I("ssl on pure data= ori len=%d,rv=%d,pend=%d,rd_idx=%d", _len, rv, pendding_len, rd_idx);

    if (m_rd_cbk) { m_rd_cbk((uint8_t*)rd_buf, rd_idx); }
    return rd_idx;
}

int SslCtxSession::try_send(const uint8_t *_buf, size_t _len) {
    m_send_cbk((char*)_buf, _len, nullptr);
    return _len;
}

bool SslCtxSession::init() {
    if (m_role == SslRole::None) {
        return false;
    }

    auto init_ssl_func = [&]() -> uv_tls_error {
        m_ssl = SSL_new(m_ssl_ctx->get_ssl_ctx());
        if (!m_ssl) {
            return ERR_TLS_ERROR;
        }

        if (m_role == SslRole::Srv) {
            SSL_set_accept_state(m_ssl);
        }
        else {
            //set in client mode
            SSL_set_connect_state(m_ssl);
        }

        //use larger buffer size for better performance with large files
        if (!BIO_new_bio_pair(&(m_ssl_bio), 65536, &(m_app_bio), 65536)) {
            return ERR_TLS_ERROR;
        }
        SSL_set_bio(m_ssl, m_ssl_bio, m_ssl_bio);
        return ERR_TLS_OK;
    };
    return init_ssl_func() == ERR_TLS_OK ? true : false;
}

SslCtx::~SslCtx() {
    if (m_ctx) {
        SSL_CTX_free(m_ctx);
        m_ctx = nullptr;
    }
}

SSL_CTX *SslCtx::gen_tls_ctx(void) {
    SSL_CTX *ctx = nullptr;
    auto tls_begin = []() {
        SSL_library_init();
        SSL_load_error_strings();
        // ERR_load_BIO_strings();
        OpenSSL_add_all_algorithms();
        ERR_load_crypto_strings();
    };
    tls_begin();
    //Currently we support only TLS, No DTLS
    ctx = SSL_CTX_new(SSLv23_method());
    if (!ctx) {
        return nullptr;
        ;
    }
    SSL_CTX_set_options(ctx, SSL_OP_NO_SSLv2);
    SSL_CTX_set_options(ctx, SSL_OP_NO_SSLv3);
    SSL_CTX_set_mode(ctx, SSL_MODE_AUTO_RETRY | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER | SSL_MODE_ENABLE_PARTIAL_WRITE);
    SSL_CTX_set_mode(ctx, SSL_MODE_RELEASE_BUFFERS);
    return ctx;
}

bool SslCtx::init_tls() {
    m_ctx = gen_tls_ctx();
    return true;
}

//  for srv
bool SslCtx::init_tls(std::string cert, std::string key, int verify_mode) {
    static auto init_ctx_func = [&]() -> uv_tls_error {
        m_ctx = gen_tls_ctx();
        auto &ctx = m_ctx;

        int r = 0;
        //TODO: Change this later, no hardcoding
#define CIPHERS "ALL:!EXPORT:!LOW"
        r = SSL_CTX_set_cipher_list(ctx, CIPHERS);
        if (r != 1) { return ERR_TLS_ERROR; }

        SSL_CTX_set_verify(ctx, SSL_VERIFY_NONE, tls_verify_peer);

        r = SSL_CTX_use_certificate_file(ctx, cert.c_str(), SSL_FILETYPE_PEM);
        if (r != 1) { return ERR_TLS_ERROR; }

        r = SSL_CTX_use_PrivateKey_file(ctx, key.c_str(), SSL_FILETYPE_PEM);
        if (r != 1) { return ERR_TLS_ERROR; }

        r = SSL_CTX_check_private_key(ctx);
        if (r != 1) { return ERR_TLS_ERROR; }
        return ERR_TLS_OK;
    };
    auto init_re = init_ctx_func();
    if( init_re != ERR_TLS_OK ){
        NET_LOG_E("init ctx err :%d", init_re );
    }
    return (ERR_TLS_OK != init_re ) ? false : true;
}
}

#endif
