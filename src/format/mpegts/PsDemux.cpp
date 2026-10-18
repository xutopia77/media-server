
#include "PsDemux.h"
#include "av.hpp"
#include "H264Header.hpp"
#include "logger.hpp"
#include "MediaPkt.hpp"
#include "utils.h"
#include <cstdint>
#include <cstring>
#include <list>
#include <memory>
#include <mutex>
#include <string>
namespace nsMedia {
static inline const char* ps_type(int type)
{
    switch (type)
    {
    case PSI_STREAM_MP3: return "MP3";
    case PSI_STREAM_AAC: return "AAC";
    case PSI_STREAM_H264: return "H264";
    case PSI_STREAM_H265: return "H265";
    case PSI_STREAM_AUDIO_OPUS: return "OPUS";
    case PSI_STREAM_AUDIO_G711A: return "G711";
    default: return "*";
    }
}


inline std::string ftimestamp(int64_t t)
{
    char buf[64];{
		sprintf(buf, "%d:%02d:%02d.%03d", (int)(t / 3600000), (int)((t / 60000) % 60), (int)((t / 1000) % 60), (int)(t % 1000));
	}
	return buf;
}

bool PsDemuxImpl::on_ts_packet(void* ps, int stream, int codecid, int flags, int64_t _pts, int64_t _dts, const void* _data, size_t bytes){
    // LOG_I("[%s] pts: %08lu, dts: %08lu%s,byte=%d", ps_type(codecid), (unsigned long)pts, (unsigned long)dts, flags ? " [I]" : "", bytes);
    const uint8_t* data = (uint8_t*)_data;    
    if(codecid == 0){
        return false;
    }

    int64_t pts = _pts;
    int64_t dts = _dts;
    switch (codecid) {
    case PSI_STREAM_H264:
        pts /= (m_v_freq / 1000);
        dts /= (m_v_freq / 1000);
        if (m_v_first_pts == -1) {
            m_v_first_pts = pts;
        }
        if (m_v_first_dts == -1) {
            m_v_first_dts = dts;
        }
        pts -= m_v_first_pts;
        dts -= m_v_first_dts;
        break;
    case PSI_STREAM_AAC:
        pts /= (m_a_freq / 1000);
        dts /= (m_a_freq / 1000);
        if (m_a_first_pts == -1) {
            m_a_first_pts = pts;
        }
        if (m_a_first_dts == -1) {
            m_a_first_dts = dts;
        }
        pts -= m_a_first_pts;
        dts -= m_a_first_dts;
        break;
    default:
        break;
    }

    LOG_T("ps pkt [%4s] pts: %8lu(%s), dts: %8lu(%s),%s,byte=%d\n", ps_type(codecid), pts, 
        ftimestamp(pts).c_str(), dts, ftimestamp(dts).c_str(), flags ? " [I]" : "", bytes);

    if( flags == 1 && PSI_STREAM_H264==codecid ){
        // LOG_HEX_I(data, bytes, "ps demux");
        std::list<BufTuple> nalus;
        int ire = nalu_get_from_buf(data, bytes, nalus, true);
        // for(auto& nalu : nalus ){
        //     LOG_HEX_I(nalu.ptr, nalu.len, "nalu");
        // }
        if(ire != bytes ){
            FATAL("err ire=%d,%d\n", ire, bytes);
        }

        for (auto &nalu : nalus) {
            auto pkt = std::make_shared<MediaPkt>();
            pkt->av_type_ = MEDIA_VIDEO_TYPE;
            pkt->codec_type_ = MEDIA_CODEC_H264;
            pkt->pts_ = pts;
            pkt->dts_ = dts;
            pkt->flags = flags;
            pkt->fmt_type_ = MEDIA_FORMAT_RAW;
            pkt->append_data(nalu);
            auto start_i = Nalu_Header_pos(nalu.ptr, nalu.len);
            switch (H264_NALU_TYPE(nalu.ptr[start_i])) {
            case kSps:
            case kPps:
                pkt->is_seq_hdr_ = true;
                break;
            case kIdr:
                pkt->is_key_frame_ = true;
                break;
            default:
                break;
            }
            m_cur_pkt.push_back(pkt);
        }
        return true;
    }

    auto pkt = std::make_shared<MediaPkt>();
    pkt->pts_ = pts;
    pkt->dts_ = dts;
    pkt->flags = flags;
    pkt->fmt_type_ = MEDIA_FORMAT_RAW;
    pkt->append_data((char*)data, bytes);
    if(PSI_STREAM_H264==codecid){
        pkt->av_type_ = MEDIA_VIDEO_TYPE;
        pkt->codec_type_ = MEDIA_CODEC_H264;
        m_cur_pkt.push_back(pkt);
    }
    else if(PSI_STREAM_AAC==codecid){
        pkt->av_type_ = MEDIA_AUDIO_TYPE;
        pkt->codec_type_ = MEDIA_CODEC_AAC;
        m_cur_pkt.push_back(pkt);
    }
    else {
        return false;
    } 
    return true;
}

int PsDemuxImpl::static_on_ts_packet(void *ps, int stream, int codecid, int flags, int64_t pts, int64_t dts,
                                     const void *data, size_t bytes) {
    LOG_T("[%s] pts: %08lu, dts: %08lu%s\n", ps_type(codecid), (unsigned long)pts, (unsigned long)dts, flags ? " [I]" : "");
    PsDemuxImpl *pThis = (PsDemuxImpl *)ps;
    auto bRe = pThis->on_ts_packet(ps, stream, codecid, flags, pts, dts, data, bytes);
    if (bRe) return 0;
    return bytes;
}

bool PsDemuxImpl::handle_data(const char *_buf, size_t _len){
    std::lock_guard<std::mutex> lock(m_mutex);
    m_status = "";
    if(m_buf_max_size-m_cur_buf_size < _len ){
        m_status = "buf over";
        return false;
    }
    memcpy(m_mux_buf+m_cur_buf_size,  _buf,   _len );
    m_cur_buf_size += _len;

    return true;
}

std::list<MediaPkt::Ptr> PsDemuxImpl::get_pkt(){
    std::lock_guard<std::mutex> lock(m_mutex);
    m_cur_pkt.clear();
    int r = ps_demuxer_input(m_ps_demuxer, (uint8_t*)m_mux_buf, m_cur_buf_size);
    if(r<0){
        return m_cur_pkt;
    }
    uint32_t tmp_buf_len = m_buf_max_size;
    char* tmp_buf = new char[tmp_buf_len]();
    memcpy(tmp_buf, m_mux_buf+r, m_cur_buf_size - r);
    memcpy(m_mux_buf, tmp_buf, m_cur_buf_size - r);
    m_cur_buf_size = m_cur_buf_size-r;
    delete [] tmp_buf;
    return m_cur_pkt;
}

PsDemux::Ptr PsDemux::New() {
    auto psdemux = std::make_shared<PsDemuxImpl>();
    return psdemux;
}

bool PsDemuxImpl::init(){
    // [todo]关注这里传入this，后续是否有影响（父类，子类）
    m_ps_demuxer = ps_demuxer_create(static_on_ts_packet, this);

    return true;
}
}