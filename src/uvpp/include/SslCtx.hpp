
#ifndef __SSL_CTX_H
#define __SSL_CTX_H

#include "LogWriter.hpp"
#ifdef _SUP_SSL_
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/engine.h>
#include <openssl/conf.h>
#include <openssl/engine.h>

#include "TcpCon.hpp"
#include <functional>
#include <memory>

namespace uv {

//TODO: improve the error handling
enum uv_tls_error {
    ERR_TLS_ERROR = -1, //use OpenSSL error handling technique for this
    ERR_TLS_OK
};

enum uv_tls_state {
    STATE_INIT = 0x0,
    STATE_HANDSHAKING = 0x1,
    STATE_IO = 0x2,     //read or write mode
    STATE_CLOSING = 0x4 // This means closed state also
};

class SslCtxSession;

class SslCtx {
public:
    ~SslCtx();
    SSL_CTX *m_ctx = nullptr;

private:
    //Need to enhance
    static int tls_verify_peer(int ok, X509_STORE_CTX *ctx) { return 1; }
    SSL_CTX *gen_tls_ctx(void);

    std::map<std::string, std::shared_ptr<SslCtxSession>> m_ssession_map;

public:
    SSL_CTX *get_ssl_ctx() { return m_ctx; }
    //  for cli
    bool init_tls();
    //  for srv
    bool init_tls(std::string cert, std::string key, int verify_mode);
    std::shared_ptr<SslCtxSession> make_session() { return std::make_shared<SslCtxSession>(); }
};

class SslCtxSession {
public:
    enum class SslRole { None, Srv, Cli };

private:
    SSL *m_ssl = nullptr;
    BIO *m_app_bio = nullptr; // Our BIO, All IO should be through this
    BIO *m_ssl_bio = nullptr; // the ssl BIO used only by openSSL
    int m_oprn_state;         // operational state

    std::function<void(const char *_buf, size_t _len, AfterWriteCallback)> m_send_cbk = nullptr;
    std::function<void(const uint8_t *_buf, size_t _len)> m_on_rd_cbk = nullptr;

public:
    ~SslCtxSession();
    SslRole m_role;
    bool init();
    void tls_engine_stop();
    int uv__tls_close();
    int do_handshake();
    uv_buf_t encode_data(const uint8_t *_buf, size_t _len);
    bool uv_tls_write(const uint8_t *_buf, size_t _len);

    void set_send_cbk(std::function<void(const char *_buf, size_t _len, AfterWriteCallback)> _cbk) {
        m_send_cbk = _cbk;
    }
    void set_on_conn_cbk(std::function<void()> _cbk) { m_on_con_cbk = _cbk; }
    void set_on_rd_cbk(std::function<void(const uint8_t *_buf, size_t _len)> _cbk) { m_rd_cbk = _cbk; }

private:
    void stay_uptodate();

    //handle only non fatal error currently
    int tls_err_hdlr(const int err_code, std::string _desc);

    int tls_read(int _len);
    int try_send(const uint8_t *_buf, size_t _len);

public:
    std::shared_ptr<SslCtx> m_ssl_ctx = nullptr;
    std::function<void(const uint8_t *, size_t _len)> m_rd_cbk = nullptr;
    std::function<void()> m_on_con_cbk = nullptr;
    void on_data(const uint8_t *_buf, size_t _len) {
        if (_len <= 0 && (m_oprn_state & STATE_IO)) {
            m_rd_cbk(_buf, _len);
        }
        else {
            int re = BIO_write(m_app_bio, _buf, _len);
            NET_LOG_T("wr_bio len=%d,re=%d\n", _len, re);
            tls_read(_len);
        }
    }
};

} // namespace uv

#endif

#endif
