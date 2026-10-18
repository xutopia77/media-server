
#ifndef _PSDEMUX_H
#define _PSDEMUX_H

#include "MediaPkt.hpp"
#include "mpeg-ps.h"
#include "utils.h"
#include <cstdint>
#include <list>
#include <memory>
#include <mutex>
#include <string>
namespace nsMedia {
class PsDemux {
protected:
    PsDemux(){}
public:
    // Used to convert to a timestamp when parsed
    int64_t m_v_freq=(90*1000);
    int64_t m_a_freq=(90*1000);

    int64_t m_v_first_pts = -1;
    int64_t m_v_first_dts = -1;
    int64_t m_a_first_pts = -1;
    int64_t m_a_first_dts = -1;

public:
    using Ptr = std::shared_ptr<PsDemux>;
    std::string m_status;
    virtual ~PsDemux() {}
    static Ptr New();
    // When the data buffer is full, the return fails
    virtual bool handle_data(const char *_buf, size_t _len) = 0;
    virtual std::list<MediaPkt::Ptr> get_pkt() = 0;
    std::list<MediaPkt::Ptr> m_cur_pkt;
};

class PsDemuxImpl : public PsDemux {
private:
    ps_demuxer_t *m_ps_demuxer = nullptr;
    uint32_t m_buf_max_size = 1024 * 1024 * 2;
    uint32_t m_cur_buf_size = 0;
    char *m_mux_buf = nullptr;
    std::mutex m_mutex;
    bool init();
    static int static_on_ts_packet(void* ps, int stream, int codecid, int flags, int64_t pts, int64_t dts, const void* data, size_t bytes);
    bool on_ts_packet(void* ps, int stream, int codecid, int flags, int64_t pts, int64_t dts, const void* data, size_t bytes);

public:
    PsDemuxImpl() {
        m_mux_buf = new char[m_buf_max_size];
        init();

    }
    ~PsDemuxImpl() {
        if(m_mux_buf){
            delete []  m_mux_buf;
            m_mux_buf = nullptr;
        }
        if (m_ps_demuxer) {
            ps_demuxer_destroy(m_ps_demuxer);
            m_ps_demuxer = nullptr;
        }

    }
    virtual bool handle_data(const char *_buf, size_t _len) override;
    virtual std::list<MediaPkt::Ptr> get_pkt() override;
};
}
#endif
