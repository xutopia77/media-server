
#ifndef HTTP_FLV_WRITER_HPP
#define HTTP_FLV_WRITER_HPP
#include "FileDemux.h"
#include "Response.hpp"
#include "flv_mux.hpp"
#include "HttpCommon.hpp"
#include "MediaPkt.hpp"
#include "SessionAliver.hpp"
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
namespace nsMedia {
class HttpflvWriter : public AvWriterBase, public SessionAliver {
public:
    std::function<void(std::string _id)> m_on_close_cbk;    
public:
    using Ptr = std::shared_ptr<HttpflvWriter>;
    HttpflvWriter(std::string key, std::shared_ptr<uv::http::Response> resp, bool has_video = true,
                  bool has_audio = true);
    virtual ~HttpflvWriter();

public:
    virtual int write_packet(MediaPkt::Ptr) override;
    virtual std::string get_key() override { return key_; }
    virtual std::string get_writerid() override { return writer_id_; }
    virtual void close_writer() override;
    virtual bool is_inited() override { return init_flag_; }
    virtual void set_init_flag(bool flag) override { init_flag_ = flag; }
    // connection state must take part in aliveness: keep_alive() is fed by
    // outgoing packets, which keeps flowing even when the client is gone.
    bool is_conn_alive() {
        auto conn = m_resp ? m_resp->get_conn() : nullptr;
        return conn && conn->isConnected();
    }

private:
    FlvPktDemuxer::Ptr m_flv_pkt_demuxer;
    FlvMuxer::Ptr m_flv_muxer;
    void out_pkt(MediaPkt::Ptr _pkt);
    std::shared_ptr<uv::http::Response> m_resp = nullptr;
    std::string key_;
    std::string writer_id_;
    bool init_flag_ = false;
    bool has_video_ = true;
    bool has_audio_ = true;
    bool flv_header_ready_ = false;
    bool closed_flag_ = false;
};
}
#endif