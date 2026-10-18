#ifndef RTMP_SESSION_HPP
#define RTMP_SESSION_HPP
#include "TcpSession.hpp"
#include "DataBuffer.hpp"
#include "logger.hpp"
#include "RtmpPub.hpp"
#include "RtmpHandshake.hpp"
#include "ChunkStream.hpp"
#include "RtmpCtlHandler.hpp"
#include "RtmpRequest.hpp"
#include "StreamMgr.hpp"
#include "amf/amf0.hpp"
#include "RtmpWriter.hpp"
#include "MediaPkt.hpp"
#include "SessionAliver.hpp"
#include "RtmpSessionBase.hpp"
#include <memory>
#include <stdint.h>
#include <unordered_map>
#include <vector>
#include <functional>
#include "uv11.hpp"
namespace nsMedia {
namespace nsRtmp {

using RtmpServerSessionCloseCallback = std::function<void(const std::string& session_key)>;

class RtmpServerCallbackI
{
public:
    virtual ~RtmpServerCallbackI() = default;
    virtual void on_close(std::string session_key) = 0;
};

class RtmpServerSession : public SessionAliver, public RtmpSessionBase
{
friend class RtmpCtlHandler;
friend class RtmpServerHandshake;
friend class StreamMgr;
friend class RtmpWriter;

public:
    RtmpServerSession(std::weak_ptr<uv::TcpCon> _conn, RtmpServerCallbackI* callback, std::string session_key);
    RtmpServerSession(std::weak_ptr<uv::TcpCon> _conn, RtmpServerSessionCloseCallback close_cb, std::string session_key);
    virtual ~RtmpServerSession();

public:
    void try_read();
    std::string get_sesson_key();

public:
    void close();

protected://implement RtmpSessionBase
    DataBuffer* get_recv_buffer() override;
    int rtmp_send(char* data, int len) override;
    int rtmp_send(std::shared_ptr<DataBuffer> data_ptr) override;

private:
    void on_write(int ret_code, size_t sent_size);
    void on_read(int ret_code, const char* data, size_t data_size);

private:
    int receive_chunk_stream();
    int handle_request();
    int send_rtmp_ack(uint32_t size);

private:
    std::string session_key_;
    std::shared_ptr<TcpSession> session_ptr_ = nullptr;
    RtmpServerSessionCloseCallback close_cb_;

private:
    RtmpServerHandshake hs_;

private:
    std::shared_ptr<RtmpWriter> play_writer_ = nullptr;
    bool closed_flag_ = false;
    RtmpCtlHandler ctrl_handler_;
};
}}
#endif
