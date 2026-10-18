#include "flv_mux.hpp"
#include "Aac.h"
#include "Dvr.h"
#include "av.hpp"
#include "ByteStream.hpp"
#include "FlvDemux.hpp"
#include "FlvPub.hpp"
#include "H264Header.hpp"
#include "logger.hpp"
#include "utils.h"
#include <cstdint>
#include <vector>
namespace nsMedia {
void FlvMuxer::do_pkt_out(MediaPkt::Ptr _pkt){
    if(m_media_cbk){
        m_media_cbk(_pkt);
    }
}

bool FlvMuxer::wr_script_data(const char* _buf, size_t _len){
    FlvTagHdr hdr;
    hdr.pre_tag_size = 0;
    hdr.type = 0x12;
    hdr.size = _len;
    hdr.timestamp = 0;
    hdr.time_extend=0;
    hdr.streams_id = 0;
    FATAL("not support\n");
    uint8_t tmp_buf[64]={0};
    uint8_t* p = (uint8_t*)tmp_buf;
    // write_4bytes(p, hdr.pre_tag_size);
    // p+=4;
    p[0] = hdr.type;
    p+=1;
    write_3bytes(p, hdr.size);
    p+=3;
    write_3bytes(p, hdr.timestamp);
    p+=3;
    p[0] = hdr.time_extend;
    p+=1;
    write_3bytes(p, hdr.streams_id);
    p+=3;

    auto output_pkt_ptr = std::make_shared<MediaPkt>();

    if (!header_ready_) {
        header_ready_ = true;
        mux_flv_header(output_pkt_ptr);
    }
    output_pkt_ptr->append_data((char*)tmp_buf, p-(uint8_t*)tmp_buf);
    output_pkt_ptr->append_data(_buf, _len);
    write_4bytes(tmp_buf, _len+11);
    output_pkt_ptr->append_data((char*)tmp_buf, 4);

    output_pkt_ptr->av_type_    = MEDIA_METADATA_TYPE;
    output_pkt_ptr->codec_type_ = MEDIA_CODEC_UNKOWN;
    output_pkt_ptr->fmt_type_   = MEDIA_FORMAT_FLV;
    output_pkt_ptr->dts_  = 0;
    output_pkt_ptr->pts_  = 0;
    do_pkt_out(output_pkt_ptr);

    return true;
}

bool FlvMuxer::do_input_pkt_flv(MediaPkt::Ptr _pkt){

    if(_pkt->av_type_ == MEDIA_METADATA_TYPE){
        return wr_script_data(_pkt->data(), _pkt->data_len());
    }

    auto& pkt_ptr = _pkt;
    auto output_pkt_ptr = std::make_shared<MediaPkt>();

    if (!header_ready_) {
        header_ready_ = true;
        mux_flv_header(output_pkt_ptr);
    }

    size_t data_size = pkt_ptr->data_len();
    size_t media_size = 0;
    uint8_t header_data[24];

    FlvTagHdr tagHdr;

    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        //11 bytes header | 0x17 00 | 00 00 00 | data[...] | pre tag size
        media_size = 2 + 3 + data_size;
        tagHdr.type = FLV_TAG_VIDEO;

    } else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        //11 bytes header | 0xaf 00 | data[...] | pre tag size
        media_size = 2 + data_size;
        tagHdr.type = FLV_TAG_AUDIO;
    } else {
        LOG_W("flv mux does not suport media type:%d", (int)pkt_ptr->av_type_);
        return true;
    }

    tagHdr.size = media_size;
    //Set Timestamp(24)|TimestampExtended(8)
    tagHdr.timestamp = (uint32_t)(pkt_ptr->dts_ & 0xffffff);
    tagHdr.time_extend = ((uint32_t)(pkt_ptr->dts_ & 0xffffff) >> 24) & 0xff;
    tagHdr.streams_id = 0;

    // type(1), size(3), timestamp(3), ext(1), id(3)
    // 11 byte
    header_data[0] = tagHdr.type;
    write_3bytes(header_data+1, tagHdr.size);
    write_3bytes(header_data+4, tagHdr.timestamp);
    header_data[7] = tagHdr.time_extend;
    write_3bytes(header_data+8, tagHdr.streams_id);

    size_t header_size = 0;
    size_t pre_size = 0;

    FlvTagH264Hdr h264Hdr;

    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        //set media header
        header_size = 16;
        pre_size = 11 + 5 + pkt_ptr->data_len();
        if (pkt_ptr->is_seq_hdr_) {
            // LOG_I("=================1, %s", pkt_ptr->dump().c_str());

            h264Hdr.frame_t = FLV_VIDEO_KEY_FLAG;
            h264Hdr.avpacket = FLV_VIDEO_AVC_SEQHDR;
        } else if (pkt_ptr->is_key_frame_) {
            // LOG_I("=================2 , %s", pkt_ptr->dump().c_str());
            h264Hdr.frame_t = FLV_VIDEO_KEY_FLAG;
            h264Hdr.avpacket = FLV_VIDEO_AVC_NALU;
        } else {
            h264Hdr.frame_t = FLV_VIDEO_INTER_FLAG;
            h264Hdr.avpacket = FLV_VIDEO_AVC_NALU;
        }
        if (pkt_ptr->codec_type_ == MEDIA_CODEC_H264) {
            h264Hdr.codec = FLV_VIDEO_H264_CODEC;
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_H265) {
            h264Hdr.codec = FLV_VIDEO_H265_CODEC;
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_VP8) {
            h264Hdr.codec = FLV_VIDEO_VP8_CODEC;
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_VP9) {
            h264Hdr.codec = FLV_VIDEO_VP9_CODEC;
        } else {
            LOG_E("flv mux unsuport video codec type:%d", pkt_ptr->codec_type_);
            return -1;
        }
        h264Hdr.cts = (pkt_ptr->pts_ > pkt_ptr->dts_) ? (pkt_ptr->pts_ - pkt_ptr->dts_) : 0;

        header_data[11] = h264Hdr.frame_t  | h264Hdr.codec;
        header_data[12] = h264Hdr.avpacket;
        write_3bytes(header_data+13, h264Hdr.cts);
    } else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        header_size = 13;
        pre_size = 11 + 2 + pkt_ptr->data_len();

        header_data[11] = 0x0f;
        if (pkt_ptr->is_seq_hdr_) {
            header_data[12] = 0x00;
        } else {
            header_data[12] = 0x01;
        }
        if (pkt_ptr->codec_type_ == MEDIA_CODEC_AAC) {
            header_data[11] |= FLV_AUDIO_AAC_CODEC;
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_OPUS) {
            header_data[11] |= FLV_AUDIO_OPUS_CODEC;
        } else {
            LOG_E("flv mux unsuport audio codec type:%d", pkt_ptr->codec_type_);
            return -1;
        }
    } else {
        LOG_W("flv mux does not suport media type:%d", (int)pkt_ptr->av_type_);
        return 0;
    }

    output_pkt_ptr->append_data((char*)header_data, header_size);
    output_pkt_ptr->append_data(pkt_ptr->data(), pkt_ptr->data_len());

    uint8_t pre_tag_size_p[4];
    pre_tag_size_p[0] = (pre_size >> 24) & 0xff;
    pre_tag_size_p[1] = (pre_size >> 16) & 0xff;
    pre_tag_size_p[2] = (pre_size >> 8) & 0xff;
    pre_tag_size_p[3] = pre_size & 0xff;
    output_pkt_ptr->append_data((char*)pre_tag_size_p, sizeof(pre_tag_size_p));
    output_pkt_ptr->av_type_    = pkt_ptr->av_type_;
    output_pkt_ptr->codec_type_ = pkt_ptr->codec_type_;
    output_pkt_ptr->fmt_type_   = MEDIA_FORMAT_FLV;
    output_pkt_ptr->dts_  = pkt_ptr->dts_;
    output_pkt_ptr->pts_  = pkt_ptr->pts_;
    do_pkt_out(output_pkt_ptr);
    return true;
}

bool FlvMuxer::do_input_pkt(MediaPkt::Ptr _pkt){

    if(_pkt->av_type_ == MEDIA_METADATA_TYPE){
        return wr_script_data(_pkt->data(), _pkt->data_len());
    }

    auto pkt_ptr = _pkt;
    auto output_pkt_ptr = std::make_shared<MediaPkt>();

    if (!header_ready_) {
        header_ready_ = true;
        mux_flv_header(output_pkt_ptr);
    }

    size_t data_size = pkt_ptr->data_len();
    size_t media_size = 0;
    uint8_t header_data[64];

    FlvTagHdr tagHdr;

    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        //11 bytes header | 0x17 00 | 00 00 00 | data[...] | pre tag size
        media_size = 2 + 3 + data_size;
        tagHdr.type = FLV_TAG_VIDEO;

    } else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        //11 bytes header | 0xaf 00 | data[...] | pre tag size
        media_size = 2 + data_size;
        tagHdr.type = FLV_TAG_AUDIO;
    } else {
        LOG_W("flv mux does not suport media type:%d", (int)pkt_ptr->av_type_);
        return true;
    }

    tagHdr.size = media_size;
    //Set Timestamp(24)|TimestampExtended(8)
    tagHdr.timestamp = (uint32_t)(pkt_ptr->dts_ & 0xffffff);
    tagHdr.time_extend = ((uint32_t)(pkt_ptr->dts_ & 0xffffff) >> 24) & 0xff;
    tagHdr.streams_id = 0;

    // type(1), size(3), timestamp(3), ext(1), id(3)
    // 11 byte
    header_data[0] = tagHdr.type;
    write_3bytes(header_data+1, tagHdr.size);
    write_3bytes(header_data+4, tagHdr.timestamp);
    header_data[7] = tagHdr.time_extend;
    write_3bytes(header_data+8, tagHdr.streams_id);
    size_t header_size = 0;
    size_t pre_size = 0;
    FlvTagH264Hdr h264Hdr;

    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        //set media header
        header_size = 16;
        pre_size = 11 + 5 + pkt_ptr->data_len();
        if (pkt_ptr->is_seq_hdr_) {
            // LOG_I("=================1, %s", pkt_ptr->dump().c_str());

            h264Hdr.frame_t = FLV_VIDEO_KEY_FLAG;
            h264Hdr.avpacket = FLV_VIDEO_AVC_SEQHDR;
        } else if (pkt_ptr->is_key_frame_) {
            // LOG_I("=================2 , %s", pkt_ptr->dump().c_str());
            h264Hdr.frame_t = FLV_VIDEO_KEY_FLAG;
            h264Hdr.avpacket = FLV_VIDEO_AVC_NALU;
        } else {
            h264Hdr.frame_t = FLV_VIDEO_INTER_FLAG;
            h264Hdr.avpacket = FLV_VIDEO_AVC_NALU;
        }
        if (pkt_ptr->codec_type_ == MEDIA_CODEC_H264) {
            h264Hdr.codec = FLV_VIDEO_H264_CODEC;
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_H265) {
            h264Hdr.codec = FLV_VIDEO_H265_CODEC;
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_VP8) {
            h264Hdr.codec = FLV_VIDEO_VP8_CODEC;
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_VP9) {
            h264Hdr.codec = FLV_VIDEO_VP9_CODEC;
        } else {
            LOG_E("flv mux unsuport video codec type:%d", pkt_ptr->codec_type_);
            return -1;
        }
        h264Hdr.cts = (pkt_ptr->pts_ > pkt_ptr->dts_) ? (pkt_ptr->pts_ - pkt_ptr->dts_) : 0;

        header_data[11] = h264Hdr.frame_t  | h264Hdr.codec;
        header_data[12] = h264Hdr.avpacket;
        write_3bytes(header_data+13, h264Hdr.cts);
    } else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        header_size = 13;
        pre_size = 11 + 2 + pkt_ptr->data_len();

        header_data[11] = 0x0f;
        if (pkt_ptr->is_seq_hdr_) {
            header_data[12] = 0x00;
        } else {
            header_data[12] = 0x01;
        }
        if (pkt_ptr->codec_type_ == MEDIA_CODEC_AAC) {
            header_data[11] |= FLV_AUDIO_AAC_CODEC;
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_OPUS) {
            header_data[11] |= FLV_AUDIO_OPUS_CODEC;
        } else {
            LOG_E("flv mux unsuport audio codec type:%d", pkt_ptr->codec_type_);
            return -1;
        }
    } else {
        LOG_W("flv mux does not suport media type:%d", (int)pkt_ptr->av_type_);
        return 0;
    }

    output_pkt_ptr->append_data((char*)header_data, header_size);
    output_pkt_ptr->append_data(pkt_ptr->data(), pkt_ptr->data_len());

    uint8_t pre_tag_size_p[4];
    pre_tag_size_p[0] = (pre_size >> 24) & 0xff;
    pre_tag_size_p[1] = (pre_size >> 16) & 0xff;
    pre_tag_size_p[2] = (pre_size >> 8) & 0xff;
    pre_tag_size_p[3] = pre_size & 0xff;
    output_pkt_ptr->append_data((char*)pre_tag_size_p, sizeof(pre_tag_size_p));
    output_pkt_ptr->av_type_    = pkt_ptr->av_type_;
    output_pkt_ptr->codec_type_ = pkt_ptr->codec_type_;
    output_pkt_ptr->fmt_type_   = MEDIA_FORMAT_FLV;
    output_pkt_ptr->dts_  = pkt_ptr->dts_;
    output_pkt_ptr->pts_  = pkt_ptr->pts_;
    do_pkt_out(output_pkt_ptr);
    return true;
}


bool FlvMuxer::input_packet(MediaPkt::Ptr _pkt) {
    if(_pkt->fmt_type_ == MEDIA_FORMAT_FLV ){
        return do_input_pkt_flv(_pkt);
    }

    Dvr::wr_block_by_rm_first(DVR_MAKE_FILE_NAME("http_flv_handle_media.bin"), _pkt->buf_tup());

    // //  17 00 00 00 00 01 42 c0 1e ff e1 00 0e 
    // //  67 42 c0 1e 8c 68 1e 08 fe a0 1e 11 08 d4 01 00 04 68 ce 3c 80
    // if(_pkt->fmt_type_ == MEDIA_FORMAT_FLV ){
    // }

    if( m_pps.empty() || m_sps.empty() ){
        // LOG_I("not spp pps %s", _pkt->dump().c_str() );
        if (_pkt->codec_type_ == MEDIA_CODEC_H264) {
            if (_pkt->is_seq_hdr_) {
                auto buftup = _pkt->buf_tup();
                auto idx = Nalu_Header_pos(buftup.ptr, buftup.len);
                if (idx <= 0) {
                    LOG_D("not find nalu start code");
                    return false;
                }
                // LOG_I("not spp pps1111111111123 %x, %d,%d, %d", H264_NALU_TYPE(buftup.ptr[idx]), m_pps.size(),
                //       m_sps.size(), buftup.len);
                if (H264_NALU_TYPE(buftup.ptr[idx]) == kPps) {
                    m_pps.clear();
                    m_pps.insert(m_pps.end(), buftup.ptr + idx, buftup.ptr + buftup.len);
                }
                else if (H264_NALU_TYPE(buftup.ptr[idx]) == kSps) {
                    m_sps.clear();
                    m_sps.insert(m_sps.end(), buftup.ptr + idx, buftup.ptr + buftup.len);
                }
                // LOG_I("not spp pps1111111111122aaaaaaaaaa3 %x, m_pps %d, m_sps %d, len %d",
                //       H264_NALU_TYPE(buftup.ptr[idx]), m_pps.size(), m_sps.size(), buftup.len);
            }
            if( m_meta_data.empty() ){
                auto buftup = _pkt->buf_tup();
                auto idx = Nalu_Header_pos(buftup.ptr, buftup.len);
                if(idx <= 0 ){
                    LOG_D("not find nalu start code");
                    return false;
                }
                if (H264_NALU_TYPE(buftup.ptr[idx]) == kSei) {
                    m_meta_data = std::vector<uint8_t>(buftup.ptr+idx, buftup.ptr+buftup.len);
                }
            }
        }
        return true;
    }
    if(_pkt->is_seq_hdr_ && _pkt->codec_type_ == MEDIA_CODEC_H264 ){
        return true;
    }
    if(m_b_recv_key_frame == false){
        auto buftup = _pkt->buf_tup();
        auto idx = Nalu_Header_pos(buftup.ptr, buftup.len);
        if(idx <= 0 ){
            LOG_D("not find nalu start code");
            return false;
        }
        if (H264_NALU_TYPE(buftup.ptr[idx]) == kIdr ) {
            m_b_recv_key_frame = true;
        }
        else {
            return true;
        }

        {
            AVCDecoderConfigurationRecord cfg1;
            {
                if(m_sps.size() < 4){
                    LOG_HEX_I(m_sps.data(), m_sps.size(), "sps info");
                    FATAL("sps info err\n");
                }
                cfg1.profile=m_sps[1];
                cfg1.compatibility = m_sps[2];
                cfg1.level = m_sps[3];
                cfg1.nalu = 4;
            }
            // cfg1.profile=0x64;
            // cfg1.compatibility = 0x0;
            // cfg1.level = 0x1e;
            // cfg1.nalu = 4;
            cfg1.sps_lst.push_back(m_sps);
            cfg1.pps_lst.push_back(m_pps);
            uint8_t tmp_buf[256]={0};
            int ire = cfg1.gen(tmp_buf, sizeof(tmp_buf));
            if(ire<=0){
                FATAL("gen av decode config err %d\n", ire );
            }
            auto pkt = std::make_shared<MediaPkt>();
            pkt->copy_properties(_pkt);
            pkt->append_data((char*)tmp_buf, ire);
            pkt->pts_ =pkt->dts_ = 0;
            pkt->is_seq_hdr_ = true;
            if(!do_input_pkt(pkt)){
                return false;
            }
            {
                // uint8_t buf1[] = {0x15,0x88};
                // // uint8_t buf1[] = {0x12,0x10};
                // auto p1 = std::make_shared<MediaPkt>();
                // p1->copy_properties(pkt);
                // p1->append_data((char*)buf1, sizeof(buf1));
                // p1->av_type_ = MEDIA_AUDIO_TYPE;
                // p1->codec_type_ = MEDIA_CODEC_AAC;
                // if(!do_input_pkt(p1)){
                //     return false;
                // }
            }
        }
    }

    if( _pkt->codec_type_ == MEDIA_CODEC_H264 ){
        uint8_t tmp_buf[128]={0};
        if(_pkt->data_len()<=4){
            FATAL("pkt len err %d\n", _pkt->data_len() );
        }
        write_4bytes(tmp_buf, _pkt->data_len()-4);
        auto pkt = std::make_shared<MediaPkt>();
        pkt->copy_properties(_pkt);
        pkt->append_data((char*)tmp_buf, 4);
        pkt->append_data(_pkt->data()+4, _pkt->data_len()-4);
        return do_input_pkt(pkt);
    }
    else if( _pkt->codec_type_ == MEDIA_CODEC_AAC ) {
        if(m_audio_hdr.empty()){
            AdtsHeader adts_hdr;
            adts_hdr.parse((uint8_t*)_pkt->data());
            LOG_I("AdtsHeader %s", adts_hdr.dump().c_str() );
            FlvAudioSpecificConfig flv_audio;
            flv_audio.profile = adts_hdr.profile;
            flv_audio.channel_configuration = adts_hdr.channelCfg;
            flv_audio.sampling_frequency_index = adts_hdr.samplingFreqIndex;
            uint8_t tmp_buf[8]={0};
            flv_audio.gen(tmp_buf, sizeof(tmp_buf));
            m_audio_hdr.insert(m_audio_hdr.end(), tmp_buf, tmp_buf+2);

            // // uint8_t buf1[] = {0x15,0x88};
            // // uint8_t buf1[] = {0x12,0x10};
            // LOG_I("============%s", flv_audio.dump().c_str());
            // LOG_HEX_I(m_audio_hdr.data(), m_audio_hdr.size(), "===============");
            auto a_pkt = std::make_shared<MediaPkt>();
            a_pkt->copy_properties(_pkt);
            a_pkt->append_data((char*)m_audio_hdr.data(), m_audio_hdr.size());
            a_pkt->av_type_ = MEDIA_AUDIO_TYPE;
            a_pkt->codec_type_ = MEDIA_CODEC_AAC;
            a_pkt->pts_ =a_pkt->dts_ = 0;
            a_pkt->is_seq_hdr_ = true;
            if(!do_input_pkt(a_pkt)){
                return false;
            }
        }
        auto pkt = std::make_shared<MediaPkt>();
        pkt->copy_properties(_pkt);
        if( _pkt->data_len() <=7 ){
            FATAL("pkt len err %d\n", _pkt->data_len() );
        }
        pkt->append_data(_pkt->data()+7, _pkt->data_len()-7);
        return do_input_pkt(pkt);
    }
    else {
        return false;
    }
}

int FlvMuxer::mux_flv_header(MediaPkt::Ptr pkt_ptr) {
    uint8_t flag = 0;
    /*|'F'(8)|'L'(8)|'V'(8)|version(8)|TypeFlagsReserved(5)|TypeFlagsAudio(1)|TypeFlagsReserved(1)|TypeFlagsVideo(1)|DataOffset(32)|PreviousTagSize(32)|*/

    if (has_video_) {
        flag |= 0x01;
    }
    if (has_audio_) {
        flag |= 0x04;
    }
    uint8_t header_data[13] = {0x46, 0x4c, 0x56, 0x01, flag, 0x00, 0x00, 0x00, 0x09, 0, 0, 0, 0};

    pkt_ptr->fmt_type_ = MEDIA_FORMAT_FLV;
    pkt_ptr->buffer_ptr_->append_data((char*)header_data, sizeof(header_data));

    return 0;
}

int FlvMuxer::add_flv_media_header(MediaPkt::Ptr pkt_ptr) {
    uint8_t* p;

    pkt_ptr->fmt_type_ = MEDIA_FORMAT_FLV;
    if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        p = (uint8_t*)pkt_ptr->buffer_ptr_->consume_data(-2);

        if (pkt_ptr->codec_type_ == MEDIA_CODEC_AAC) {
            p[0] = FLV_AUDIO_AAC_CODEC | 0x0f;
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_OPUS) {
            p[0] = FLV_AUDIO_OPUS_CODEC | 0x0f;
        } else {
            LOG_E("unsuport audio codec type:%d", pkt_ptr->codec_type_);
            return -1;
        }

        if (pkt_ptr->is_seq_hdr_) {
            p[1] = 0x00;
        } else {
            p[1] = 0x01;
        }
    } else if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        p = (uint8_t*)pkt_ptr->buffer_ptr_->consume_data(-5);

        p[0] = 0;
        if (pkt_ptr->codec_type_ == MEDIA_CODEC_H264) {
            p[0] |= FLV_VIDEO_H264_CODEC;
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_H265) {
            p[0] |= FLV_VIDEO_H265_CODEC;
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_VP8) {
            p[0] |= FLV_VIDEO_VP8_CODEC;
        } else if (pkt_ptr->codec_type_ == MEDIA_CODEC_VP9) {
            p[0] |= FLV_VIDEO_VP9_CODEC;
        }  else {
            LOG_E("unsuport audio codec type:%d", pkt_ptr->codec_type_);
            return -1;
        }

        if (pkt_ptr->is_key_frame_ || pkt_ptr->is_seq_hdr_) {
            p[0] |= FLV_VIDEO_KEY_FLAG;
            if (pkt_ptr->is_seq_hdr_) {
                p[1] = 0x00;
            } else {
                p[1] = 0x01;
            }
        } else {
            p[0] |= FLV_VIDEO_INTER_FLAG;
            p[1] = 0x01;
        }
        uint32_t ts_delta = (pkt_ptr->pts_ > pkt_ptr->dts_) ? (pkt_ptr->pts_ - pkt_ptr->dts_) : 0;
        p[2] = (ts_delta >> 16) & 0xff;
        p[3] = (ts_delta >> 8) & 0xff;
        p[4] = ts_delta & 0xff;
    }

    return 0;
}
}