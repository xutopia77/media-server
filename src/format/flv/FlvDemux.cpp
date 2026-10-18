
#ifndef _USE_CUSTOM_FLV_

#include "FlvDemux.hpp"
#include "flv-proto.h"
#include "Dvr.h"
#include "av.hpp"
#include "logger.hpp"
#include <memory>

int FlvDemuxer::on_media_pkt(void* param, int codec, const void* data, size_t bytes, uint32_t pts, uint32_t dts, int flags){
    FlvDemuxer* pThis = (FlvDemuxer*)param;
    pThis->on_media_pkt(codec, data, bytes, pts, dts, flags);
    return 0;
}

void FlvDemuxer::on_media_pkt(int codec, const void* data, size_t bytes, uint32_t pts, uint32_t dts, int flags){
    LOG_I("handle pkt codec=%3d,bytes=%5d,pts=%5d,dts=%5d,flags=%d", codec, bytes,  pts,  dts, flags);

	switch (codec)
	{
	case FLV_AUDIO_AAC:
		// return mov_writer_write(mov, s_aac_track, data, bytes, pts, dts, 1 == flags ? MOV_AV_FLAG_KEYFREAME : 0);
        break;

	case FLV_AUDIO_MP3:
		assert(0);
		break;

	case FLV_VIDEO_H264:{
            char tmp_buff[] = {0,0,0,1};
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME("flv_demux.h264"), tmp_buff, 4);
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME("flv_demux.h264"), (char*)data, bytes);
        }
		// return mov_writer_write(mov, s_avc_track, data, bytes, pts, dts, flags);
        break;

	case FLV_VIDEO_AVCC:
		// if (-1 == s_avc_track)
		// {
		// 	s_avc_track = mov_writer_add_video(mov, MOV_OBJECT_H264, s_width, s_height, data, bytes);
		// }
		break;

	case FLV_AUDIO_ASC:
		// if (-1 == s_aac_track)
		// {
		// 	struct mpeg4_aac_t aac;
		// 	mpeg4_aac_audio_specific_config_load((const uint8_t*)data, bytes, &aac);
		// 	int rate = mpeg4_aac_audio_frequency_to((enum mpeg4_aac_frequency)aac.sampling_frequency_index);
		// 	s_aac_track = mov_writer_add_audio(mov, MOV_OBJECT_AAC, aac.channel_configuration, 16, rate, data, bytes);
		// }
		break;

	default:
		// nothing to do
		//assert(0);
		break;
	}
} 

void FlvDemuxer::handle_input(const char *_buf, size_t _len){
    if( !m_parse ){
        m_parse = std::make_shared<flv_parser_t>();
    }
    flv_parser_input(m_parse.get(), (uint8_t*)_buf, _len, on_media_pkt, this);
}

std::string FlvFileHeader::dump(){
    std::stringstream ss;
    char tmp_buf[512]={0};
    snprintf(tmp_buf, sizeof(tmp_buf), "%c%c%c,ver=%d", type[0], type[1], type[2], version);
    ss << tmp_buf << ",";
    if(stream_info&0x1){
        ss << "has video,";
    }
    if(stream_info&0x1){
        ss << "has audio,";
    }
    uint32_t len = hdr_size[0]<<24;
    len |= hdr_size[1]<<16;
    len |= hdr_size[2]<<8;
    len |= hdr_size[3];
    ss << "file hdr len="<<len;
    return ss.str();
}

std::string FlvTagHdr::dump(){
    auto func_make_hex = [](const uint8_t *_buf, size_t _len) -> std::string {
        std::stringstream ss;

        if(_len <= 0){
            return "";
        }        
        ss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(_buf[0]);
        for (size_t i = 1; i < _len; i++) {
            ss << ",";
            ss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(_buf[i]);
        }
        return ss.str();
    };
    std::stringstream ss;
    ss << "type="<<static_cast<int>(type)<<",";
    ss << "size="<<size<<",";
    ss << "timestamp="<<timestamp<<",";
    ss << "time_extend="<<static_cast<int>(time_extend)<<",";
    ss << "streams_id="<<streams_id<<",";
    return ss.str();
}

#else

#include "MediaPkt.hpp"
#include "FlvDemux.hpp"
#include "Dvr.h"
#include "av.hpp"
#include "logger.hpp"
#include "ByteStream.hpp"
#include "FlvPub.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <string>
namespace nsMedia {
int FlvDemuxer::handle_packet() {
    uint8_t* p;
    uint32_t ts_delta = 0;

    if (!flv_header_ready_) {
        if (!m_buffer.require(FLV_HEADER_LEN)) {
            return FLV_RET_NEED_MORE;
        }

        auto buf_start = m_buffer.data();
        p = (uint8_t*)m_buffer.data();
        if( !m_file_hdr.parse(p, FLV_HEADER_LEN)){
            return -1;
        }
        has_video_ = m_file_hdr.b_has_video();
        has_audio_ = m_file_hdr.b_has_audio();
        flv_header_ready_ = true;
        if(m_report_cbk){
            m_report_cbk("file_hdr", m_file_hdr.dump());
        }
        m_buffer.consume_data(FLV_HEADER_LEN);
        Dvr::wr_hex_str_by_rm_first(DVR_MAKE_FILE_NAME("flv_demux_dbg.txt"), buf_start, FLV_HEADER_LEN, "flv_hdr:"+m_file_hdr.dump()+"\n");
    }

    if (!tag_header_ready_) {
        if (!m_buffer.require(FLV_TAG_HEADER_LEN + FLV_TAG_PRE_SIZE)) {
            return FLV_RET_NEED_MORE;
        }
        uint8_t* p_start=(uint8_t*)m_buffer.data();

        tag_header_ready_ = true;
        m_buffer.consume_data(FLV_TAG_HEADER_LEN+FLV_TAG_PRE_SIZE);
        m_cur_tag_hdr = FlvTagHdr();
        m_cur_tag_hdr.parse(p_start, FLV_TAG_HEADER_LEN+FLV_TAG_PRE_SIZE);
        if(m_report_cbk){
            m_report_cbk("tag_hdr", m_cur_tag_hdr.dump());
        }
        Dvr::wr_hex_str_by_rm_first(DVR_MAKE_FILE_NAME("flv_demux_dbg.txt"), p_start, FLV_TAG_HEADER_LEN, "flv_tag:"+m_cur_tag_hdr.dump()+"");
    }
    if (!m_buffer.require(m_cur_tag_hdr.size)) {
        return FLV_RET_NEED_MORE;
    }
    p = (uint8_t*)m_buffer.data();
    // Dvr::wr_hex_str_by_rm_first(DVR_MAKE_FILE_NAME("flv_demux_dbg.txt"), p, tag_data_size_, "flv_body\n");

    auto output_pkt_ptr = std::make_shared<MediaPkt>();
    bool is_ready = true;
    int header_len = 0;
    output_pkt_ptr->fmt_type_ = MEDIA_FORMAT_RAW;
    output_pkt_ptr->key_ = key_;
    if (m_cur_tag_hdr.type == FLV_TAG_AUDIO) {
        FlvAudioTagHdr audio_tag_dhr;
        
        header_len = 2;
        if(!audio_tag_dhr.parse(p, header_len)){
            return -1;
        }
        // LOG_I("audio tag hdr=%s", audio_tag_dhr.dump().c_str() );
        auto a_codec = audio_tag_dhr.codecid;
        bool a_b_seq = audio_tag_dhr.b_seq_hdr;

        output_pkt_ptr->av_type_ = MEDIA_AUDIO_TYPE;
        if (a_codec == FLV_AUDIO_AAC_CODEC) {
            output_pkt_ptr->codec_type_ = MEDIA_CODEC_AAC;
        } else if (a_codec == FLV_AUDIO_OPUS_CODEC) {
            output_pkt_ptr->codec_type_ = MEDIA_CODEC_OPUS;
        } else {
            is_ready = false;
            LOG_E("does not suport audio codec type:0x%02x", p[0]);
            return -1;
        }
        if (a_b_seq) {
            output_pkt_ptr->is_seq_hdr_ = true;
            LOG_HEX_I(p + header_len, m_cur_tag_hdr.size - header_len , "=======1232aa");
            FlvAudioSpecificConfig audio_spec_cfg;
            if(!audio_spec_cfg.parse(p + header_len, m_cur_tag_hdr.size - header_len)){
                LOG_W("parse spec cfg err");
            }
            else {
                // uint8_t buff[32]={0};
                // audio_spec_cfg.gen(buff, 32);
                // LOG_HEX(buff, 2, "123123e");
                // LOG_I("audio_spec_cfg=%s", audio_spec_cfg.dump().c_str());
            }
        } else {
            output_pkt_ptr->is_key_frame_ = false;
            output_pkt_ptr->is_seq_hdr_   = false;
        }
    } else if (m_cur_tag_hdr.type == FLV_TAG_VIDEO) {
        FlvTagH264Hdr tagh264_hdr;
        header_len = 2 + 3;
        tagh264_hdr.parse(p, header_len);
        uint8_t v_codec = tagh264_hdr.codec;
        uint8_t v_frame_t = tagh264_hdr.frame_t;
        output_pkt_ptr->av_type_ = MEDIA_VIDEO_TYPE;
        if (v_codec == FLV_VIDEO_H264_CODEC) {
            output_pkt_ptr->codec_type_ = MEDIA_CODEC_H264;
        } else if (v_codec == FLV_VIDEO_H265_CODEC) {
            output_pkt_ptr->codec_type_ = MEDIA_CODEC_H265;
        } else if (v_codec == FLV_VIDEO_VP8_CODEC) {
            output_pkt_ptr->codec_type_ = MEDIA_CODEC_VP8;
        } else if (v_codec == FLV_VIDEO_VP9_CODEC) {
            output_pkt_ptr->codec_type_ = MEDIA_CODEC_VP9;
        } else {
            is_ready = false;
            LOG_E("does not support codec type:0x%02x.", p[0]);
            return -1;
        }
        
        if (v_frame_t == FLV_VIDEO_KEY_FLAG) {
            if (tagh264_hdr.avpacket==0) {
                output_pkt_ptr->is_seq_hdr_ = true;
            } else if (tagh264_hdr.avpacket==1) {
                output_pkt_ptr->is_seq_hdr_   = false;
                output_pkt_ptr->is_key_frame_ = true;
            } else {
                is_ready = false;
                LOG_I("unkown key byte:0x%02x.", tagh264_hdr.avpacket);
                return -1;
            }
        }
        ts_delta = read_3bytes(p + 2);
        tagh264_hdr.cts = ts_delta;
        // // LOG_I("h264 hdr=%s", tagh264_hdr.dump().c_str() );
    } 
    else if( m_cur_tag_hdr.type == FLV_TAG_SCRIPT ){
        output_pkt_ptr->av_type_ = MEDIA_METADATA_TYPE;
    }
    else {
        is_ready = false;
        m_buffer.consume_data(m_cur_tag_hdr.size);
        tag_header_ready_ = false;
        LOG_E("does not suport tag type:0x%02x", m_cur_tag_hdr.type);
        return 0;
    }

    int ret = 0;
    if (is_ready && ((int)m_cur_tag_hdr.size > header_len)) {
        output_pkt_ptr->dts_ = m_cur_tag_hdr.timestamp;
        output_pkt_ptr->pts_ = m_cur_tag_hdr.timestamp + ts_delta;
        output_pkt_ptr->buffer_ptr_->append_data((char*)p + header_len, m_cur_tag_hdr.size - header_len);
        
        Dvr::wr_hex_str_by_rm_first(DVR_MAKE_FILE_NAME("flv_demux_dbg.txt"), p, header_len, "  tag_hdr");
        Dvr::wr_hex_str_by_rm_first(DVR_MAKE_FILE_NAME("flv_demux_dbg.txt"), output_pkt_ptr->data(), output_pkt_ptr->data_len(), "  flv_body\n");

        do_out_pkt(output_pkt_ptr);
        // ret = callback_->output_packet(output_pkt_ptr);
    }
    m_buffer.consume_data(m_cur_tag_hdr.size);
    tag_header_ready_ = false;
    return ret;
}

void FlvDemuxer::do_out_pkt(MediaPkt::Ptr &_pkt) {
    if (m_media_cbk) {
        m_media_cbk(_pkt);
    }
}

void FlvDemuxer::handle_input(const char* _buf, size_t _len) {
    // m_inputPkt = pkt_ptr;
    m_buffer.append_data(_buf, _len);
    int ret = 0;
    // if (key_.empty() && !pkt_ptr->key_.empty()) {
    //     key_ = pkt_ptr->key_;
    // }
    // int ret = 0;
    do {
        ret = handle_packet();
    } while (ret == 0);
    
}
}

#endif