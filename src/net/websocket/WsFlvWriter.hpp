#ifndef WS_FLV_WRITER_HPP
#define WS_FLV_WRITER_HPP
#include "FlvDemux.hpp"
#include "MediaPkt.hpp"
#include "SessionAliver.hpp"
#include "WsSession.hpp"
#include "flv_mux.hpp"

#include <functional>
#include <memory>
#include <string>

namespace nsMedia {

// flv pull writer over a websocket session: re-muxes the published stream
// to flv bytes and tunnels them out as websocket binary frames
class WsFlvWriter : public AvWriterBase, public SessionAliver
{
public:
    using Ptr = std::shared_ptr<WsFlvWriter>;

    WsFlvWriter(const std::string& key, std::shared_ptr<WsSession> session_ptr);
    virtual ~WsFlvWriter();

public:
    std::function<void(std::string writer_id)> m_on_close_cbk;

public:
    virtual int write_packet(MediaPkt::Ptr pkt_ptr) override;
    virtual std::string get_key() override { return m_key; }
    virtual std::string get_writerid() override { return m_writer_id; }
    virtual void close_writer() override;
    virtual bool is_inited() override { return m_init_flag; }
    virtual void set_init_flag(bool flag) override { m_init_flag = flag; }
    std::string get_session_key() { return m_session_key; }
    // connection state must take part in aliveness: keep_alive() is fed by
    // outgoing packets, which keep flowing even when the client is gone.
    bool is_conn_alive();

private:
    void out_pkt(MediaPkt::Ptr pkt_ptr);

private:
    std::weak_ptr<WsSession> m_session_ptr;
    FlvPktDemuxer::Ptr m_flv_pkt_demuxer;
    FlvMuxer::Ptr m_flv_muxer;
    std::string m_key;
    std::string m_writer_id;
    std::string m_session_key;
    bool m_init_flag = false;
    bool m_closed_flag = false;
};
}
#endif
