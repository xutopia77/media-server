#ifndef FLV_MUX_HPP
#define FLV_MUX_HPP
#include "DataBuffer.hpp"
#include "MediaPkt.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>
namespace nsMedia {
class FlvMuxer {
public:
    std::function<void(MediaPkt::Ptr _pkt)> m_media_cbk;
    bool input_packet(MediaPkt::Ptr _pkt);
    bool wr_script_data(const char *_buf, size_t _len);

public:
    using Ptr = std::shared_ptr<FlvMuxer>;
    FlvMuxer(bool has_video, bool has_audio):has_video_(has_video)
    , has_audio_(has_audio){}
    ~FlvMuxer(){};
    static int add_flv_media_header(MediaPkt::Ptr _pkt);

private:
    std::vector<uint8_t> m_sps;
    std::vector<uint8_t> m_pps;
    std::vector<uint8_t> m_meta_data;
    std::vector<uint8_t> m_audio_hdr;
    bool m_b_recv_key_frame=false;

    int64_t m_t_v_dts = -1;
    int64_t m_t_v_pts = -1;
    int64_t m_t_a_dts = -1;
    int64_t m_t_a_pts = -1;

    int mux_flv_header(MediaPkt::Ptr _pkt);
    void do_pkt_out(MediaPkt::Ptr _pkt);
    bool do_input_pkt(MediaPkt::Ptr _pkt);
    bool do_input_pkt_flv(MediaPkt::Ptr _pkt);

private:
    bool has_video_;
    bool has_audio_;

private:
    bool header_ready_ = false;
};
}
#endif