#ifndef RTMP_CLIENT_SESSION_HPP
#define RTMP_CLIENT_SESSION_HPP
#include "net/tcp/TcpCli.hpp"
#include "RtmpPub.hpp"
#include "RtmpHandshake.hpp"
#include "RtmpSessionBase.hpp"
#include "DataBuffer.hpp"
#include "MediaPkt.hpp"
#include <memory>
#include <stdint.h>
#include <unordered_map>
#include <vector>
#include <string>
#include <functional>
#include "EnvironmentBase.h"
namespace nsMedia {
namespace nsRtmp {

using RtmpClientMessageCallback = std::function<void(int ret_code, MediaPkt::Ptr pkt_ptr)>;
using RtmpClientCloseCallback   = std::function<void(int ret_code)>;

class RtmpClientCallbackI
{
public:
    virtual ~RtmpClientCallbackI() = default;
    virtual void on_message(int ret_code, MediaPkt::Ptr pkt_ptr) = 0;
    virtual void on_close(int ret_code) = 0;
};

class RtmpCtlHandler;
class StreamMgr;
class RtmpServerHandshake;
class RtmpWriter;

class RtmpClientSession : public RtmpSessionBase
{
friend class RtmpCtlHandler;
friend class StreamMgr;
friend class RtmpClientHandshake;
friend class RtmpWriter;

public:
    RtmpClientSession(EnvironmentBase* _env, RtmpClientCallbackI* callback);
    RtmpClientSession(EnvironmentBase* _env, RtmpClientMessageCallback msg_cb, RtmpClientCloseCallback close_cb);
    virtual ~RtmpClientSession();

public:
    void close();
    bool is_ready();

public:
    int start(const std::string& url, bool is_publish);
    int rtmp_write(MediaPkt::Ptr pkt_ptr);

protected://implement RtmpSessionBase
    DataBuffer* get_recv_buffer() override;
    int rtmp_send(char* data, int len) override;
    int rtmp_send(std::shared_ptr<DataBuffer> data_ptr) override;

private:
    void on_connect(int ret_code);
    void on_write(int ret_code, size_t sent_size);
    void on_read(int ret_code, const char* data, size_t data_size);

private://rtmp client behavior
    int rtmp_connect();
    int rtmp_createstream();
    int rtmp_play();
    int rtmp_publish();
    int receive_resp_message();
    int handle_message();

private:
    TcpCli conn_;
    RtmpClientMessageCallback msg_cb_;
    RtmpClientCloseCallback close_cb_;
    RtmpClientHandshake hs_;

private:
    std::string host_;
    uint16_t    port_ = 1935;

private:
    RtmpCtlHandler ctrl_handler_;
    EnvironmentBase* m_env = nullptr;
};
}}
#endif
