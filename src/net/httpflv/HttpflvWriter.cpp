
#include "HttpflvWriter.hpp"
#include "Aac.h"
#include "Dvr.h"
#include "FileDemux.h"
#include "AudioPub.hpp"
#include "av.hpp"
#include "FlvPub.hpp"
#include "ByteStream.hpp"
#include "H264Header.hpp"
#include "logger.hpp"
#include "MediaPkt.hpp"
#include "uuid.hpp"
#include <cstdint>
#include <list>
#include <memory>
namespace nsMedia {
void HttpflvWriter::out_pkt(MediaPkt::Ptr _pkt){
    // // [todo] for test
    // LOG_I("======handle pkt:%s", _pkt ->dump().c_str() );
    // return;






















    if(closed_flag_){
        return;
    }
    Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME("http_flv_srv_mux.flv"), _pkt->data(), _pkt->data_len() );
    keep_alive();
    bool bRe = m_resp->send(_pkt->data(), _pkt->data_len());
    if(!bRe){
        closed_flag_ = true;
        if(m_on_close_cbk){
            m_on_close_cbk(writer_id_);
        }
    }
}

HttpflvWriter::HttpflvWriter(std::string key,
    std::shared_ptr<uv::http::Response> resp, bool has_video, bool has_audio):m_resp(resp)
    , key_(key)
    , has_video_(has_video)
    , has_audio_(has_audio)
{
    writer_id_ = make_uuid();
    m_resp->appendHead("Access-Control-Allow-Origin", "*");
    m_resp->appendHead("Access-Control-Allow-Headers", "*");
    m_flv_pkt_demuxer = std::make_shared<FlvPktDemuxer>();

    m_flv_muxer = std::make_shared<FlvMuxer>(true, true);
    m_flv_muxer->m_media_cbk = std::bind(&HttpflvWriter::out_pkt, this, std::placeholders::_1);

}

HttpflvWriter::~HttpflvWriter() {
    close_writer();
}

/*
进去是一个标准的flv包，
出来包：
    h264：
        start code + nalu
    aac:
        adts hdr + data

对于aac，必须先收到一个seq的包，获取到cfg信息之后，才吐出aac包。
*/ 
bool FlvPktDemuxer::handle_flv_pkt(MediaPkt::Ptr _pkt){
    int ret = 0;
    m_pkt_lst.clear();
    if (_pkt->codec_type_ == MEDIA_CODEC_H264) {
        uint8_t sps[512];
        uint8_t pps[512];
        size_t sps_len;
        size_t pps_len;
        uint8_t* p = (uint8_t*)_pkt->buffer_ptr_->data() + 5;
        size_t data_len = _pkt->buffer_ptr_->data_len() - 5;
        if (_pkt->is_seq_hdr_) {
            ret = get_sps_pps_from_extradata(pps, pps_len, sps, sps_len, p, data_len);
            if (ret < 0) {
                LOG_E("live user receive wrong h264 extra data");
                LOG_HEX_W((uint8_t *)_pkt->data(), _pkt->data_len(), "wrong video h264 seq data");
                FATAL("parse err");
            }

            {
                auto nalu_pkt = std::make_shared<MediaPkt>();
                nalu_pkt->copy_properties(_pkt);
                nalu_pkt->is_seq_hdr_ = true;
                nalu_pkt->is_key_frame_ = false;
                nalu_pkt->fmt_type_ = MEDIA_FORMAT_RAW;
                nalu_pkt->append_data((char*)H264_START_CODE, 4);
                nalu_pkt->append_data((char*)pps, pps_len);
                m_pkt_lst.push_back(nalu_pkt);
            }
            {
                auto nalu_pkt = std::make_shared<MediaPkt>();
                nalu_pkt->copy_properties(_pkt);
                nalu_pkt->is_seq_hdr_ = true;
                nalu_pkt->is_key_frame_ = false;
                nalu_pkt->fmt_type_ = MEDIA_FORMAT_RAW;
                nalu_pkt->append_data((char*)H264_START_CODE, 4);
                nalu_pkt->append_data((char*)sps, sps_len);
                m_pkt_lst.push_back(nalu_pkt);
            }
            return true;
        }
        std::vector<std::shared_ptr<DataBuffer>> nalus;
        bool ok = annexb_to_nalus(p, data_len, nalus);
        if (!ok) {
            FATAL("annexb to nalus error, data len:%lu", data_len);
            return false;
        }

        for (auto& buffer_ptr : nalus) {
            uint8_t* data = (uint8_t*)buffer_ptr->data() + 4;
            int64_t data_len = buffer_ptr->data_len() - 4;

            if ((data[0] & 0x1f) == kSps) {
                // updata_sps(data, data_len);
                continue;
            }
            if ((data[0] & 0x1f) == kPps) {
                continue;
            }

             bool isIdr = ((data[0] & 0x1f) == kIdr);
            auto nalu_pkt = std::make_shared<MediaPkt>();
            nalu_pkt->copy_properties(_pkt);
            nalu_pkt->is_seq_hdr_ = false;
            nalu_pkt->is_key_frame_ = isIdr;
            nalu_pkt->fmt_type_ = MEDIA_FORMAT_RAW;
            nalu_pkt->append_data((char*)H264_START_CODE, 4);
            nalu_pkt->append_data((char*)data, data_len);
            m_pkt_lst.push_back(nalu_pkt);
            if ((data[0] & 0x1f) == kFiller) {
                continue;
            }
        }
    }


    if (_pkt->codec_type_ == MEDIA_CODEC_AAC) {
        auto raw_pkt_ptr = _pkt->copy();
        raw_pkt_ptr->buffer_ptr_->consume_data(2);
        if (raw_pkt_ptr->is_seq_hdr_) {
            bool ok = get_audioinfo_by_asc((uint8_t*)raw_pkt_ptr->data(),
                                        raw_pkt_ptr->data_len(),
                                        aac_type_, sample_rate_, channel_);
            if (!ok) {
                LOG_E("get audio info error");
                return false;
            }
            LOG_I("get audio info from aac asc, aac type:%d, sample rate:%d, channel:%d",
                    aac_type_, sample_rate_, channel_);
            return true;
        }
        if ((aac_type_ == 0) || (sample_rate_ == 0) || (channel_ == 0)) {
            LOG_I("audio config is not ready");
            return false;
        }
        int adts_len = 0;
        uint8_t adts_data[32]={0};
        // 0 使用原来的方法组装adts头
        #if 0
        #else
        if(1){
            AdtsHeader adtsHeader;
            {
                adtsHeader.syncword = 0x0FFF;                  //12 bit 同步字 '1111 1111 1111'，说明一个ADTS帧的开始
                adtsHeader.id = 0;                             //1 bit MPEG 标示符， 0 for MPEG-4，1 for MPEG-2
                adtsHeader.layer = 0;                          //2 bit 总是'00'
                adtsHeader.protectionAbsent = 1;               //1 bit 1表示没有crc，0表示有crc
                adtsHeader.profile = 1;                        //2 bit 表示使用哪个级别的AAC//!默认为1？
                adtsHeader.samplingFreqIndex = 4;              //4 bit 表示使用的采样频率              
                adtsHeader.privateBit = 0;                     //1 bit//私有位，编码时设置为0，解码时忽略
                adtsHeader.channelCfg = 2;                     //3 bit 表示声道数
                adtsHeader.originalCopy = 0;                   //1 bit//编码时设置为0，解码时忽略
                adtsHeader.home = 0;                           //1 bit//编码时设置为0，解码时忽略
                adtsHeader.copyrightIdentificationBit = 0;     //1 bit//编码时设置为0，解码时忽略
                adtsHeader.copyrightIdentificationStart = 0;   //1 bit//编码时设置为0，解码时忽略
                adtsHeader.aacFrameLength = 0;                 //13 bit 一个ADTS帧的长度包括ADTS头和AAC原始流           
                adtsHeader.adtsBufferFullness = 0x7FF;         //11 bit 0x7FF 说明是码率可变的码流
                adtsHeader.numberOfRawDataBlockInFrame = 0;
            }
            // [todo] 为什么要减去1？
            adtsHeader.profile = aac_type_-1;
            adtsHeader.samplingFreqIndex = get_samplerate_index(sample_rate_);
            adtsHeader.channelCfg = channel_;
            // [todo] 为什么要减去2
            adtsHeader.aacFrameLength = _pkt->buffer_ptr_->data_len() + 7 - 2;
            adtsHeader.convertHeader2Buf(adts_data);
            adts_len = 7;
        }
        #endif

        raw_pkt_ptr->buffer_ptr_->consume_data(0 - adts_len);
        uint8_t* p = (uint8_t*)raw_pkt_ptr->buffer_ptr_->data();
        memcpy(p, adts_data, adts_len);
        // 在这里，raw_pkt_ptr 中已经是adts类型了
        auto a_pkt = std::make_shared<MediaPkt>();
        a_pkt->copy_properties(_pkt);
        a_pkt->fmt_type_ = MEDIA_FORMAT_RAW;
        a_pkt->append_data(raw_pkt_ptr->data(), raw_pkt_ptr->data_len() );
        m_pkt_lst.push_back(a_pkt);
    }

    return true;
}

int HttpflvWriter::write_packet(MediaPkt::Ptr pkt_ptr) {

    // LOG_I("write pkt flv=%s", pkt_ptr->dump().c_str() );
    if( pkt_ptr->fmt_type_ == MEDIA_FORMAT_FLV ){
        auto bRe = m_flv_pkt_demuxer->handle_flv_pkt(pkt_ptr);
        if(!bRe){
            FATAL("parse flv pkt err\n");
        }
        auto& pkt_lst = m_flv_pkt_demuxer->m_pkt_lst;
        for(auto& pkt : pkt_lst){
            LOG_D("write pkt raw flv %s", pkt->dump().c_str() );
            m_flv_muxer->input_packet(pkt);
        }
        return 0;
    }

    LOG_D("write pkt flv=%s", pkt_ptr->dump().c_str() );
    m_flv_muxer->input_packet(pkt_ptr);
    return 0;
}

void HttpflvWriter::close_writer() {
    if (closed_flag_) {
        return;
    }
    closed_flag_ = true;
    m_resp->close();
}
}