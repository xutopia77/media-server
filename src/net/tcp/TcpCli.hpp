#ifndef TCP_CLIENT_H
#define TCP_CLIENT_H
#include "net/tcp/TcpCli.hpp"
#include "DataBuffer.hpp"
#include <functional>
#include <memory>
#include <queue>
#include <string>
#include <stdint.h>
#include "EnvironmentBase.h"
#include "logger.hpp"
namespace nsMedia {

using TcpClientConnectCallback = std::function<void(int ret_code)>;
using TcpClientReadCallback    = std::function<void(int ret_code, const char* data, size_t data_size)>;
using TcpClientWriteCallback   = std::function<void(int ret_code, size_t sent_size)>;

class TcpCliCallback
{
public:
    virtual ~TcpCliCallback() = default;
    virtual void on_connect(int ret_code) = 0;
    virtual void on_write(int ret_code, size_t sent_size) = 0;
    virtual void on_read(int ret_code, const char* data, size_t data_size) = 0;
};

class TcpCli
{
private:
    void msg_cbk(const char* _buf, ssize_t _len){
        if (read_cb_) {
            read_cb_(0, _buf, _len);
        }
    }
    void con_cbk(uv::TcpConStatus _status){
        LOG_I("tcp connect %s", tcp_con_get_status_str(_status).c_str() );
        if( _status == uv::TcpConStatus::Success ){
            is_connect_ = true;
            if (connect_cb_) {
                connect_cb_(0);
            }
        }
        else {
            is_connect_ = false;
            if (connect_cb_) {
                connect_cb_(-1);
            }
        }
    }
public:
    TcpCli(EnvironmentBase* _env,
        const std::string& host, uint16_t dst_port,
        TcpCliCallback* callback)
      : m_env(_env)
    {
        init_callbacks_from_interface(callback);
        init_tcp_cli();
        buffer_ = new char[buffer_size_];
    }

    TcpCli(EnvironmentBase* _env,
        TcpCliCallback* callback)
      : m_env(_env)
    {
        init_callbacks_from_interface(callback);
        init_tcp_cli();
        buffer_ = new char[buffer_size_];
    }

    TcpCli(EnvironmentBase* _env,
        TcpClientConnectCallback connect_cb,
        TcpClientReadCallback read_cb,
        TcpClientWriteCallback write_cb = nullptr)
      : connect_cb_(std::move(connect_cb))
      , read_cb_(std::move(read_cb))
      , write_cb_(std::move(write_cb))
      , m_env(_env)
    {
        init_tcp_cli();
        buffer_ = new char[buffer_size_];
    }

    virtual ~TcpCli() {
        delete[] buffer_;
    }

    void set_connect_callback(TcpClientConnectCallback cb) {
        connect_cb_ = std::move(cb);
    }

    void set_read_callback(TcpClientReadCallback cb) {
        read_cb_ = std::move(cb);
    }

    void set_write_callback(TcpClientWriteCallback cb) {
        write_cb_ = std::move(cb);
    }

    void connect(const std::string& host, uint16_t dst_port) {
        LOG_I("start con %s:%d", host.c_str(), dst_port);
        uv::SocketAddr addr2(host.c_str(), dst_port, uv::SocketAddr::Ipv4);
        m_tcp_cli->connect(addr2);
    }

    void send(const char* data, size_t len) {
        if (write_cb_) {
            m_tcp_cli->write(data, len, [this](uv::WriteInfo& info) {
                write_cb_(info.status, info.size);
            });
        } else {
            m_tcp_cli->write(data, len, nullptr);
        }
    }

    void close() {
        is_connect_ = false;
    }

    bool is_connect() {
        return is_connect_;
    }

private:
    void init_tcp_cli() {
        m_tcp_cli = new uv::TcpCli(m_env->getCtx());
        m_tcp_cli->set_msg_cbk(std::bind(&TcpCli::msg_cbk, this, std::placeholders::_1, std::placeholders::_2));
        m_tcp_cli->set_status_cbk(std::bind(&TcpCli::con_cbk, this, std::placeholders::_1));
    }

    void init_callbacks_from_interface(TcpCliCallback* callback) {
        connect_cb_ = [callback](int ret_code) {
            callback->on_connect(ret_code);
        };
        read_cb_ = [callback](int ret_code, const char* data, size_t data_size) {
            callback->on_read(ret_code, data, data_size);
        };
        write_cb_ = [callback](int ret_code, size_t sent_size) {
            callback->on_write(ret_code, sent_size);
        };
    }

private:
    TcpClientConnectCallback connect_cb_;
    TcpClientReadCallback read_cb_;
    TcpClientWriteCallback write_cb_;
    std::queue<std::shared_ptr<DataBuffer>> send_buffer_queue_;
    EnvironmentBase* m_env = nullptr;
    uv::TcpCli* m_tcp_cli = nullptr;
    char* buffer_ = nullptr;
    size_t buffer_size_ = 2048;
    bool is_connect_ = false;
};
}
#endif
