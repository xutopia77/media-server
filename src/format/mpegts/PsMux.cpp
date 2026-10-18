
#include "PsMux.h"
#include "av.hpp"
#include "H264Header.hpp"
#include "logger.hpp"
#include "MediaPkt.hpp"
#include "mpeg-proto.h"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <memory>
namespace nsMedia {
void* PsMuxImpl::ps_alloc(void* /*param*/, size_t bytes){
    static char s_buffer[2 * 1024 * 1024];
    assert(bytes <= sizeof(s_buffer));
    return s_buffer;
}

void PsMuxImpl::ps_free(void* /*param*/, void* /*packet*/){

}

int PsMuxImpl::ps_write(void* param, int stream, void* packet, size_t bytes){
    PsMuxImpl* pThis= (PsMuxImpl*)param;
    if(pThis->m_pkt_cbk){
        pThis->m_pkt_cbk((char*)packet, bytes);
    }
    return 0;
}

// bool PsMuxImpl::do_mux(const MediaPkt::Ptr& _pkt){
//     int codecid = -1;
//     switch (_pkt->codec_type_) {
//         case MEDIA_CODEC_H264:
//             codecid = PSI_STREAM_H264;
//         break;
//         case MEDIA_CODEC_AAC:
//             codecid = PSI_STREAM_AAC;
//         break;
//         default:
//         break;
//     }
//     int i =0;
//     std::map<int, int>::const_iterator it = m_streams.find(codecid);
//     if (m_streams.end() == it)
//     {
//         i = ps_muxer_add_stream(m_ps_ctx, codecid, NULL, 0);
//         m_streams[codecid] = i;
//     }
//     else
//     {
//         i = it->second;
//     }
//     int flags = _pkt->flags;
//     int64_t pts = _pkt->pts_*90;
//     int64_t dts = _pkt->dts_*90;
//     const uint8_t* data = (uint8_t*)_pkt->data();
//     size_t bytes = _pkt->data_len();
//     LOG_I("do_mux ps %s", _pkt->dump().c_str()  );
//     int iRe = ps_muxer_input(m_ps_ctx, i, flags, pts, dts, data, bytes);
//     return iRe == 0 ?  true : false;
//     return true;
// }




bool PsMuxImpl::do_mux(const MediaPkt::Ptr& _pkt){
    int codecid = -1;
    switch (_pkt->codec_type_) {
        case MEDIA_CODEC_H264:
            codecid = PSI_STREAM_H264;
        break;
        case MEDIA_CODEC_AAC:
            codecid = PSI_STREAM_AAC;
        break;
        default:
        break;
    }
    int i =0;
    std::map<int, int>::const_iterator it = m_streams.find(codecid);
    if (m_streams.end() == it)
    {
        i = ps_muxer_add_stream(m_ps_ctx, PSI_STREAM_H264, NULL, 0);
        m_streams[PSI_STREAM_H264] = i;
        i = ps_muxer_add_stream(m_ps_ctx, PSI_STREAM_AAC, NULL, 0);
        m_streams[PSI_STREAM_AAC] = i;
    }
    else
    {
        i = it->second;
    }
    int flags = _pkt->flags;
    int64_t pts = _pkt->pts_*90;
    int64_t dts = _pkt->dts_*90;
    const uint8_t* data = (uint8_t*)_pkt->data();
    size_t bytes = _pkt->data_len();
    LOG_T("do_mux ps %s\n", _pkt->dump().c_str()  );
    int iRe = ps_muxer_input(m_ps_ctx, i, flags, pts, dts, data, bytes);
    return iRe == 0 ?  true : false;
    return true;
}



bool PsMuxImpl::handle_pkt(const MediaPkt::Ptr _pkt){
    m_status = "";
    if(_pkt->codec_type_==MEDIA_CODEC_H264){
        if(_pkt->is_seq_hdr_ ){

            auto data = _pkt->data();
            auto data_len = _pkt->data_len();
            int ire = Nalu_Header_pos((uint8_t*)_pkt->data(), data_len);
            switch (H264_NALU_TYPE(data[ire])) {
            case kSps: {
                m_sps.clear();
                m_sps.insert(m_sps.end(), data + ire, data + data_len);
            } break;
            case kPps: {
                m_pps.clear();
                m_pps.insert(m_pps.end(), data + ire, data + data_len);
            } break;
            case kSei: {
                m_sei.clear();
                m_sei.insert(m_sei.end(), data + ire, data + data_len);
            } break;
            default:
                break;
            }
        }

        if(m_pps.empty() || m_sps.empty() ){
            m_status = "sps or pps empty";
            return false;
        }
        if(_pkt->is_key_frame_){
            MediaPkt::Ptr pkt = std::make_shared<MediaPkt>();
            pkt->copy_properties(_pkt);
            pkt->append_data((char*)H264_START_CODE, 4);
            pkt->append_data((char*)m_sps.data(), m_sps.size());
            pkt->append_data((char*)H264_START_CODE, 4);
            pkt->append_data((char*)m_pps.data(), m_pps.size());
            // pkt->append_data((char*)m_sei.data(), m_sei.size());
            pkt->append_data(_pkt->data(), _pkt->data_len());
            pkt->flags = 1;
            return do_mux(pkt);
        }
        return do_mux(_pkt);
    }
    else if (_pkt->codec_type_==MEDIA_CODEC_AAC) {
        return do_mux(_pkt);
    }
    else {
        return false;
    }
}

bool PsMuxImpl::init(){
    m_handler.alloc = ps_alloc;
    m_handler.free = ps_free;
    m_handler.write = ps_write;
    // [todo]关注这里传入this，后续是否有影响（父类，子类）
    m_ps_ctx =  ps_muxer_create(&m_handler, this);
    return true;
}

PsMux::Ptr PsMux::New(){
    auto psmux = std::make_shared<PsMuxImpl>();

    
    return psmux;
}
}