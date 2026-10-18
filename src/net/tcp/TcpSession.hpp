#ifndef TCP_SERVER_BASE_H
#define TCP_SERVER_BASE_H
#include "TcpCon.hpp"
#include "logger.hpp"
#include "DataBuffer.hpp"
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <stdint.h>
#include "uv11.hpp"
#include <iostream>
#include <stdio.h>
#include <queue>
namespace nsMedia {
#define TCP_DEF_RECV_BUFFER_SIZE (8 * 1024)

using TcpReadCallback  = std::function<void(int ret_code, const char* data, size_t data_size)>;
using TcpWriteCallback = std::function<void(int ret_code, size_t sent_size)>;

class TcpBaseSession {
public:
    virtual ~TcpBaseSession() = default;
    virtual void async_write(const char *data, size_t data_size) = 0;
    virtual void async_write(std::shared_ptr<DataBuffer> buffer_ptr) = 0;
    virtual void close() = 0;
};

class TcpSession : public std::enable_shared_from_this<TcpSession>, public TcpBaseSession {
public:
    TcpSession(std::weak_ptr<uv::TcpCon> _conn, TcpReadCallback read_cb, TcpWriteCallback write_cb = nullptr)
        : read_cb_(std::move(read_cb)), write_cb_(std::move(write_cb)) {
        m_conn = _conn.lock();
        buffer_ = new char[buffer_size_];
        m_conn->set_msg_cbk(std::bind(&TcpSession::msg_cbk, this, std::placeholders::_1,
                                             std::placeholders::_2, std::placeholders::_3));
    }

    virtual ~TcpSession() {
        this->close();
        delete[] buffer_;
    }

    void set_read_callback(TcpReadCallback cb) {
        read_cb_ = std::move(cb);
    }

    void set_write_callback(TcpWriteCallback cb) {
        write_cb_ = std::move(cb);
    }

private:
    void msg_cbk(uv::TcpConnectionPtr _conn, const char *_buf, ssize_t _len) {
        if (read_cb_) {
            read_cb_(0, _buf, _len);
        }
    }

public:
    virtual void async_write(const char *data, size_t data_size) override { 
        auto self = std::weak_ptr<TcpSession>(shared_from_this());
        if (write_cb_) {
            m_conn->write(data, data_size, [self](uv::WriteInfo& info) {
                auto ptr = self.lock();
                if (ptr && ptr->write_cb_) {
                    ptr->write_cb_(info.status, info.size);
                }
            });
        } else {
            m_conn->write(data, data_size, nullptr);
        }
    }

    virtual void async_write(std::shared_ptr<DataBuffer> buffer_ptr) override {
        auto self = std::weak_ptr<TcpSession>(shared_from_this());
        if (write_cb_) {
            m_conn->write(buffer_ptr->data(), buffer_ptr->data_len(), [self](uv::WriteInfo& info) {
                auto ptr = self.lock();
                if (ptr && ptr->write_cb_) {
                    ptr->write_cb_(info.status, info.size);
                }
            });
        } else {
            m_conn->write(buffer_ptr->data(), buffer_ptr->data_len(), nullptr);
        }
    }
    virtual void close() override {
        if (is_closed_) {
            return;
        }
        is_closed_ = true;
        if (m_conn) {
            m_conn->set_msg_cbk(nullptr);
            m_conn->close(NULL);
        }
    }

private:
    std::shared_ptr<uv::TcpCon> m_conn = nullptr;
    TcpReadCallback read_cb_;
    TcpWriteCallback write_cb_;
    char *buffer_ = nullptr;
    size_t buffer_size_ = TCP_DEF_RECV_BUFFER_SIZE;
    std::queue<std::shared_ptr<DataBuffer>> send_buffer_queue_;
    bool is_closed_ = false;
};
}
#endif
