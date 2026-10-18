#include "RtpSender.h"
#include "Aac.h"
#include "Dvr.h"
#include "AudioPub.hpp"
#include "av.hpp"
#include "H264Header.hpp"
#include "logger.hpp"
#include "MediaPkt.hpp"
#include "RtpH264Pack.hpp"
#include <memory>
#include <string>
namespace nsMedia {

void RtpSender::updata_sps(uint8_t* sps, size_t sps_len) {
    if (m_sps.empty()) {
        m_sps.reserve(sps_len);
    } else {
        m_sps.resize(sps_len);
        m_sps.clear();
    }

    m_sps.insert(m_sps.end(), (uint8_t*)sps, (uint8_t*)sps + sps_len);
}

void RtpSender::updata_pps(uint8_t* pps, size_t pps_len) {
    if (m_pps.empty()) {
        m_pps.reserve(pps_len);
    } else {
        m_pps.resize(pps_len);
        m_pps.clear();
    }

    m_pps.insert(m_pps.end(), (uint8_t*)pps, (uint8_t*)pps + pps_len);
}

bool RtpSender::handle_media_pkt(MediaPkt::Ptr _pkt){
    if( _pkt->codec_type_ == MEDIA_CODEC_PS ){
        return handle_video_pkt(_pkt);
    }
    if(_pkt->av_type_ == MEDIA_AUDIO_TYPE){
        return handle_audio_pkt(_pkt);
    }
    if(_pkt->av_type_ == MEDIA_VIDEO_TYPE){
        return handle_video_pkt(_pkt);
    }
    return false;
}

bool RtpSender::handle_media_pkt_flv(MediaPkt::Ptr _pkt){
    if(_pkt->av_type_ == MEDIA_AUDIO_TYPE){
        return handle_audio_pkt_flv(_pkt);
    }
    if(_pkt->av_type_ == MEDIA_VIDEO_TYPE){
        return handle_video_pkt_flv(_pkt);
    }
    return false;
}

bool RtpSender::send_pkt_h264(MediaPkt::Ptr _pkt){

    // LOG_D("user handle raw:%s", _pkt->dump().c_str());

    // {
    //     std::string filename = "fileplay.user_hanlde_video_"+ _pkt->streamname_ + ".h264";
    //     uint8_t startCode[]={0,0,0,1};
    //     Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), startCode, 4 );
    //     Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), (uint8_t*)_pkt->buffer_ptr_->data(), _pkt->buffer_ptr_->data_len() );
    // }


    std::string publisher_id = m_id;
    publisher_id += "_";
    publisher_id += "video";

    if (_pkt->codec_type_ == MEDIA_CODEC_H264) {
        // uint8_t* p        = (uint8_t*)_pkt->buffer_ptr_->data() + 5;
        // size_t   data_len = _pkt->buffer_ptr_->data_len() - 5;
        std::vector<std::shared_ptr<DataBuffer>> nalus;
        #if 0
        uint8_t  sps[1024];
        uint8_t  pps[1024];
        size_t   sps_len;
        size_t   pps_len;
        // update h264 sps/pps
        if (_pkt->is_seq_hdr_) {
            uint8_t* p        = (uint8_t*)_pkt->buffer_ptr_->data();
            size_t data_len = _pkt->buffer_ptr_->data_len();
            ret = get_sps_pps_from_extradata(pps, pps_len, sps, sps_len, p,
                                             data_len);
            if (ret < 0) {
                std::string strTmp = "live user receive wrong video h264 seq data len:" + std::to_string(_pkt->buffer_ptr_->data_len());
                log_info_data((uint8_t*)_pkt->buffer_ptr_->data(),
                              _pkt->buffer_ptr_->data_len(),
                              strTmp.c_str() );
                return ret;
            }
            LOG_I("find seq header");
            updata_pps(pps, pps_len);
            updata_sps(sps, sps_len);
            return ret;
        }
        #endif

        if (!Is_Nalu_Header((uint8_t*)_pkt->buffer_ptr_->data(),
                            _pkt->buffer_ptr_->data_len())) {
            LOG_E("not nalu err");
            return -1;
        }
        // 加入到vec中
        {
            std::shared_ptr<DataBuffer> nalu_ptr =
                std::make_shared<DataBuffer>();
            nalu_ptr->append_data((char*)_pkt->buffer_ptr_->data(),
                                  _pkt->buffer_ptr_->data_len());
            nalus.push_back(nalu_ptr);
        }

        for (auto& buffer_ptr : nalus) {

            std::string filename = "fileplay.handle_video_h264_"+ _pkt->streamname_ + ".h264";
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), (uint8_t*)buffer_ptr->data(),
                buffer_ptr->data_len() );

            int hdrIdx = Nalu_Header_pos((uint8_t*)buffer_ptr->data(), buffer_ptr->data_len() );
            if(hdrIdx < 0 ){
                LOG_E("nalu err");
            }
            uint8_t* data     = (uint8_t*)buffer_ptr->data() + hdrIdx;
            int64_t  data_len = buffer_ptr->data_len() - hdrIdx;

            if ((data[0] & 0x1f) == kSps) {
                LOG_T(" find sps nal\n");
                updata_sps(data, data_len);
                continue;
            }
            if ((data[0] & 0x1f) == kPps) {
                updata_pps(data, data_len);
                LOG_D(" find pps nal");
                continue;
            }

            if ((m_sps.size() <= 0) || (m_pps.size() <= 0)) {
                LOG_I("sps size:%lu, pps size:%lu", m_sps.size(),
                          m_pps.size());
                continue;
            }
            if ((data[0] & 0x1f) == kFiller) {
                continue;
            }            
            bool isIdr = ((data[0] & 0x1f) == kIdr);
            if (isIdr) {
                // send sps/pps before key frame
                std::vector<std::pair<uint8_t*, int>> data_vec;

                data_vec.push_back({m_sps.data(), m_sps.size()});
                data_vec.push_back({m_pps.data(), m_pps.size()});
                RtpPkt* sps_pps_pkt = generate_stapA_packets(data_vec);
                sps_pps_pkt->set_seq(m_vseq++);
                sps_pps_pkt->set_ssrc(m_video_ssrc);
                sps_pps_pkt->set_timestamp((uint32_t)_pkt->dts_);
                send_pkt(publisher_id, MEDIA_VIDEO_TYPE, sps_pps_pkt);
            }

            if (data_len > RTP_PAYLOAD_MAX_SIZE) {
                std::vector<RtpPkt*> fuA_vec =
                    generate_fuA_packets(data, data_len);
                for (auto fuA_pkt : fuA_vec) {
                    fuA_pkt->set_seq(m_vseq++);
                    fuA_pkt->set_ssrc(m_video_ssrc);
                    fuA_pkt->set_timestamp((uint32_t)_pkt->dts_);
                
                    send_pkt(publisher_id, MEDIA_VIDEO_TYPE, fuA_pkt);
                }
                fuA_vec.clear();
            } else {
                RtpPkt* single_pkt =
                    generate_singlenalu_packets(data, data_len);
                single_pkt->set_seq(m_vseq++);
                single_pkt->set_ssrc(m_video_ssrc);
                single_pkt->set_marker(1);
                single_pkt->set_timestamp((uint32_t)_pkt->dts_);
                send_pkt(publisher_id, MEDIA_VIDEO_TYPE, single_pkt);
            }
        }
    }
    return true;
}

bool RtpSender::send_pkt_ps(MediaPkt::Ptr _pkt){

    // LOG_I("rtp send media pkt:%s", _pkt->dump().c_str());

    std::string publisher_id = m_id;
    publisher_id += "_";
    publisher_id += "video";


    uint8_t* data     = (uint8_t*)_pkt->data();
    int64_t  data_len = _pkt->data_len();
    Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME("gb_send_befor.ps"), _pkt->buf_tup());//[todo] delete
    if (data_len > RTP_PAYLOAD_MAX_SIZE) {
        std::vector<RtpPkt*> fuA_vec = generate_fuA_packets_ps(data, data_len);
        for (auto fuA_pkt : fuA_vec) {
            fuA_pkt->set_seq(m_vseq++);
            fuA_pkt->set_ssrc(m_video_ssrc);
            fuA_pkt->set_timestamp((uint32_t)_pkt->dts_);
        
            send_pkt(publisher_id, MEDIA_VIDEO_TYPE, fuA_pkt);
        }
        fuA_vec.clear();
    } else {
        RtpPkt* single_pkt =
            generate_singlenalu_packets(data, data_len);
        single_pkt->set_seq(m_vseq++);
        single_pkt->set_ssrc(m_video_ssrc);
        single_pkt->set_marker(1);
        single_pkt->set_timestamp((uint32_t)_pkt->dts_);
        send_pkt(publisher_id, MEDIA_VIDEO_TYPE, single_pkt);
    }
    return true;
}


bool RtpSender::handle_video_pkt(MediaPkt::Ptr _pkt){
    if (_pkt->codec_type_ == MEDIA_CODEC_H264) {
        return send_pkt_h264(_pkt);
    }
    
    if (_pkt->codec_type_ == MEDIA_CODEC_PS) {
        return send_pkt_ps(_pkt);
    }

    FATAL("unknown codec type %d\n", _pkt->codec_type_);
    return false;
}

bool RtpSender::handle_video_pkt_flv(MediaPkt::Ptr _pkt){

    std::string dbg_filename_h264 = "rtp_sender_flv_"+ _pkt->streamname_ + ".h264";
    int ret = 0;
    std::string publisher_id = m_id;
    publisher_id += "_";
    publisher_id += "video";
    if (_pkt->codec_type_ == MEDIA_CODEC_H264) {
        uint8_t sps[1024];
        uint8_t pps[1024];
        size_t sps_len;
        size_t pps_len;
        uint8_t* p = (uint8_t*)_pkt->buffer_ptr_->data() + 5;
        size_t data_len = _pkt->buffer_ptr_->data_len() - 5;
        std::vector<std::shared_ptr<DataBuffer>> nalus;

        
        //update h264 sps/pps
        if (_pkt->is_seq_hdr_) {
            ret = get_sps_pps_from_extradata(pps, pps_len,
                                sps, sps_len,
                                p, data_len);
            if (ret < 0) {
                LOG_E("live user receive wrong h264 extra data");
                log_info_data((uint8_t*)_pkt->buffer_ptr_->data(),
                        _pkt->buffer_ptr_->data_len(),
                        "wrong video h264 seq data");
                return ret;
            }

            updata_pps(pps, pps_len);
            updata_sps(sps, sps_len);

            LOG_E("live user receive h264 extra data");
            // std::string filename = "rtmp.handle_video_h264_"+ _pkt->streamname_ + ".h264";
            uint8_t startCode[] = {0,0,0,1};
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(dbg_filename_h264), startCode, 4 );
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(dbg_filename_h264), (uint8_t*)sps, sps_len );
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(dbg_filename_h264), startCode, 4 );
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(dbg_filename_h264), (uint8_t*)pps, pps_len );
            return ret;
        }

        bool ok = annexb_to_nalus(p, data_len, nalus);
        if (!ok) {
            LOG_E("annexb to nalus error, data len:%lu", data_len);
            return -1;
        }

        for (auto& buffer_ptr : nalus) {

            // std::string filename = "rtmp.handle_video_h264_"+ _pkt->streamname_ + ".h264";
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(dbg_filename_h264), (uint8_t*)buffer_ptr->data(),
                buffer_ptr->data_len() );

            uint8_t* data = (uint8_t*)buffer_ptr->data() + 4;
            int64_t data_len = buffer_ptr->data_len() - 4;

            if ((data[0] & 0x1f) == kSps) {
                updata_sps(data, data_len);
                continue;
            }
            if ((data[0] & 0x1f) == kPps) {
                continue;
            }

            if ((m_sps.size() <= 0) || (m_pps.size() <= 0)) {
                LOG_I("sps size:%lu, pps size:%lu", m_sps.size(), m_pps.size());
                continue;
            }
            if ((data[0] & 0x1f) == kFiller) {
                continue;
            }
            bool isIdr = ((data[0] & 0x1f) == kIdr);
            if (isIdr) {
                //send sps/pps before key frame
                std::vector<std::pair<uint8_t*, int>> data_vec;
    
                data_vec.push_back({m_sps.data(), m_sps.size()});
                data_vec.push_back({m_pps.data(), m_pps.size()});
                RtpPkt* sps_pps_pkt = generate_stapA_packets(data_vec);
                sps_pps_pkt->set_seq(m_vseq++);
                sps_pps_pkt->set_ssrc(m_video_ssrc);
                sps_pps_pkt->set_timestamp((uint32_t)_pkt->dts_);
                send_pkt(publisher_id, MEDIA_VIDEO_TYPE, sps_pps_pkt);
            }

            if (data_len > RTP_PAYLOAD_MAX_SIZE) {
                std::vector<RtpPkt*> fuA_vec = generate_fuA_packets(data, data_len);
                for (auto fuA_pkt : fuA_vec) {
                    fuA_pkt->set_seq(m_vseq++);
                    fuA_pkt->set_ssrc(m_video_ssrc);
                    fuA_pkt->set_timestamp((uint32_t)_pkt->dts_);
                    send_pkt(publisher_id, MEDIA_VIDEO_TYPE, fuA_pkt);
                }
                fuA_vec.clear();
            } else {
                RtpPkt* single_pkt = generate_singlenalu_packets(data, data_len);
                single_pkt->set_seq(m_vseq++);
                single_pkt->set_ssrc(m_video_ssrc);
                single_pkt->set_marker(1);
                single_pkt->set_timestamp((uint32_t)_pkt->dts_);
                send_pkt(publisher_id, MEDIA_VIDEO_TYPE, single_pkt);
            }
        }
    }

    return ret;
}

bool RtpSender::handle_audio_pkt(MediaPkt::Ptr _pkt){
    // LOG_I("handle =================%s", _pkt->dump().c_str());
    if (_pkt->codec_type_ == MEDIA_CODEC_OPUS) {
        if (_pkt->buffer_ptr_->data_len() > RTP_PAYLOAD_MAX_SIZE) {
            LOG_E("audio opus size is too large, %lu",
                       _pkt->buffer_ptr_->data_len());
            return -1;
        }
        RtpPkt* single_pkt = generate_singlenalu_packets(
            (uint8_t*)_pkt->buffer_ptr_->data() + 2,
            _pkt->buffer_ptr_->data_len() - 2);

        single_pkt->set_seq(m_aseq++);
        single_pkt->set_ssrc(m_audio_ssrc);
        single_pkt->set_timestamp((uint32_t)_pkt->dts_);
        single_pkt->set_marker(1);

        std::string publisher_id = m_id;
        publisher_id += "_";
        publisher_id += "audio";
        send_pkt(publisher_id, MEDIA_AUDIO_TYPE, single_pkt);
    }

    if (_pkt->codec_type_ == MEDIA_CODEC_AAC) {
        auto raw_pkt_ptr = _pkt->copy();

        std::string filename = "fileplay.handle_audio_aac_"+ raw_pkt_ptr->streamname_ + ".aac";
        Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), (uint8_t*)raw_pkt_ptr->buffer_ptr_->data(), raw_pkt_ptr->buffer_ptr_->data_len() );

        if (!m_trans) {
            m_trans = new nsTranscode::Transcode();
            m_trans->set_output_audio_fmt("libopus");
            m_trans->set_output_format(MEDIA_FORMAT_RAW);
            m_trans->set_audio_bitrate(32);
            m_trans->start();
        }
        if (1) {
            ADTSHeader adtsHdr = extractADTSHeader((uint8_t*)raw_pkt_ptr->buffer_ptr_->data());
            m_aac_type = adtsHdr.profile;
            m_sample_rate = get_samplerate_from_index(adtsHdr.sampling_frequency_index);
            m_channel = adtsHdr.channel_configuration;

            // LOG_I(
            //     "get audio info from aac asc, aac type:%d, sample rate:%d, "
            //     "channel:%d",
            //     m_aac_type, m_sample_rate, m_channel);
        }
        if ((m_aac_type == 0) || (m_sample_rate == 0) || (m_channel == 0)) {
            LOG_I("audio config is not ready");
            return 0;
        }

        if(!m_b_trans){
            int frameSize = raw_pkt_ptr->buffer_ptr_->data_len() - 7;
            uint8_t* frameBuf = (uint8_t*)raw_pkt_ptr->buffer_ptr_->data();
            frameBuf += 3;
            frameBuf[0]=0;
            frameBuf[1]=0;
            frameBuf[2] = (frameSize & 0x1FE0) >> 5; //高8位
            frameBuf[3] = (frameSize & 0x1F) << 3; //低5位

            raw_pkt_ptr->key_        = _pkt->key_;
            raw_pkt_ptr->app_        = _pkt->app_;
            raw_pkt_ptr->streamname_ = _pkt->streamname_;

            RtpPkt* single_pkt = generate_singlenalu_packets((uint8_t*)frameBuf, frameSize+4);

            single_pkt->set_seq(m_aseq++);
            single_pkt->set_ssrc(m_audio_ssrc);
            single_pkt->set_timestamp((uint32_t)raw_pkt_ptr->dts_);
            single_pkt->set_marker(1);

            std::string publisher_id = m_id;
            publisher_id += "_";
            publisher_id += "audio";
                send_pkt(publisher_id, MEDIA_AUDIO_TYPE, single_pkt);
            return 0;
        }

        {
            std::string filename = "tmp_fileplay.handle_audio_aac_"+ raw_pkt_ptr->streamname_ + ".aac";
            Dvr::wr_block_by_rm_first(DVR_MAKE_FILE_NAME(filename), raw_pkt_ptr->buf_tup(), false);
        }        
        m_trans->send_transcode(raw_pkt_ptr, 0);

        while (true) {
            auto ret_pkt_ptr = m_trans->recv_transcode();
            if (!ret_pkt_ptr) {
                break;
            }
            if (ret_pkt_ptr->data_len() > RTP_PAYLOAD_MAX_SIZE) {
                LOG_I("opus packet size:%lu is too large",
                          ret_pkt_ptr->data_len());
                continue;
            }
            ret_pkt_ptr->key_        = _pkt->key_;
            ret_pkt_ptr->app_        = _pkt->app_;
            ret_pkt_ptr->streamname_ = _pkt->streamname_;

            std::string filename = "fileplay.handle_audio_opus_"+ ret_pkt_ptr->streamname_ + ".opus";
            Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(filename), ret_pkt_ptr->buf_tup());

            {
                std::string filename = "tmp_fileplay.handle_audio_opus_"+ ret_pkt_ptr->streamname_ + ".opus";
                Dvr::wr_block_by_rm_first(DVR_MAKE_FILE_NAME(filename), ret_pkt_ptr->buf_tup(), false);
            }

            RtpPkt* single_pkt = generate_singlenalu_packets(
                (uint8_t*)ret_pkt_ptr->buffer_ptr_->data(),
                ret_pkt_ptr->data_len());

            single_pkt->set_seq(m_aseq++);
            single_pkt->set_ssrc(m_audio_ssrc);
            single_pkt->set_timestamp((uint32_t)ret_pkt_ptr->dts_);
            single_pkt->set_marker(1);

            std::string publisher_id = m_id;
            publisher_id += "_";
            publisher_id += "audio";
            send_pkt(publisher_id, MEDIA_AUDIO_TYPE, single_pkt);
        }
    }
    return true;
}

bool RtpSender::handle_audio_pkt_flv(MediaPkt::Ptr _pkt){
    // LOG_I("handle audio flv pkt:%s", _pkt->dump().c_str());
    if (_pkt->codec_type_ == MEDIA_CODEC_OPUS) {
        if (_pkt->buffer_ptr_->data_len() > RTP_PAYLOAD_MAX_SIZE) {
            LOG_E("audio opus size is too large, %lu", _pkt->buffer_ptr_->data_len());
            return -1;
        }
        RtpPkt* single_pkt = generate_singlenalu_packets((uint8_t*)_pkt->buffer_ptr_->data() + 2,
                                                             _pkt->buffer_ptr_->data_len() - 2);

        single_pkt->set_seq(m_aseq++);
        single_pkt->set_ssrc(m_audio_ssrc);
        single_pkt->set_timestamp((uint32_t)_pkt->dts_);
        single_pkt->set_marker(1);

        std::string publisher_id = m_id;
        publisher_id += "_";
        publisher_id += "audio";
 
        Dvr::wr_block_by_rm_first(DVRF_D_rtmp_handle_audio_opus_origin_XXX_rtp(std::to_string(single_pkt->get_ssrc())), 
        single_pkt->get_data_buf_tup() );

        send_pkt(publisher_id, MEDIA_AUDIO_TYPE, single_pkt);
    }

    if (_pkt->codec_type_ == MEDIA_CODEC_AAC) {
        auto raw_pkt_ptr = _pkt->copy();
        if (!m_trans) {
            m_trans = new nsTranscode::Transcode();
            m_trans->set_output_audio_fmt("libopus");
            m_trans->set_output_format(MEDIA_FORMAT_RAW);
            m_trans->set_audio_bitrate(32);
            m_trans->start();
        }
        raw_pkt_ptr->buffer_ptr_->consume_data(2);
        if (raw_pkt_ptr->is_seq_hdr_) {
            bool ok = get_audioinfo_by_asc((uint8_t*)raw_pkt_ptr->buffer_ptr_->data(),
                                        raw_pkt_ptr->buffer_ptr_->data_len(),
                                        m_aac_type, m_sample_rate, m_channel);
            if (!ok) {
                LOG_E("get audio info error");
                return -1;
            }
            LOG_I("get audio info from aac asc, aac type:%d, sample rate:%d, channel:%d",
                    m_aac_type, m_sample_rate, m_channel);
            return 0;
        }
        if ((m_aac_type == 0) || (m_sample_rate == 0) || (m_channel == 0)) {
            LOG_I("audio config is not ready");
            return 0;
        }
        int adts_len = 0;
        uint8_t adts_data[32]={0};
        // 0 使用原来的方法组装adts头
        #if 0
        int adts_len = make_adts(adts_data, m_aac_type,
                m_sample_rate, m_channel, _pkt->buffer_ptr_->data_len());
        assert(adts_len == 7);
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
            adtsHeader.profile = m_aac_type-1;
            adtsHeader.samplingFreqIndex = get_samplerate_index(m_sample_rate);
            adtsHeader.channelCfg = m_channel;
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
        Dvr::wr_by_rm_first(DVRF_D_rtmp_handle_XXX_aac(raw_pkt_ptr->streamname_), raw_pkt_ptr->buf_tup() );

        auto prot_vec = raw_pkt_ptr->dump_properties_buf();
        Dvr::wr_block_by_rm_first(DVR_MAKE_FILE_NAME("tmp_handle_aac.bin"), prot_vec.data(), prot_vec.size());

        Dvr::wr_block_by_rm_first(DVR_MAKE_FILE_NAME("tmp_handle_aac.bin"), raw_pkt_ptr->buf_tup());

        // // LOG_HEX_I(prot_vec.data(), prot_vec.size(), "123");
        // LOG_I("aac info=%s", raw_pkt_ptr->dump().c_str() );
        // // {
        // //     auto tpkt = std::make_shared<MediaPkt>();
        // //     tpkt->get_properties_buf(prot_vec.data());
        // //     LOG_I("1aac info=%s", tpkt->dump().c_str() );
        // // }


        m_trans->send_transcode(raw_pkt_ptr, 0);

        while(true) {
            auto ret_pkt_ptr = m_trans->recv_transcode();
            if (!ret_pkt_ptr) {
                break;
            }
            if (ret_pkt_ptr->data_len() > RTP_PAYLOAD_MAX_SIZE) {
                LOG_I("opus packet size:%lu is too large",
                        ret_pkt_ptr->data_len());
                continue;
            }
            ret_pkt_ptr->key_        = _pkt->key_;
            ret_pkt_ptr->app_        = _pkt->app_;
            ret_pkt_ptr->streamname_ = _pkt->streamname_;

            // std::string filename = "rtmp_handle_"+ ret_pkt_ptr->streamname_ + ".opus";
            Dvr::wr_by_rm_first(DVRF_D_rtmp_handle_XXX_opus(ret_pkt_ptr->streamname_), ret_pkt_ptr->buf_tup() );
            Dvr::wr_block_by_rm_first(DVR_MAKE_FILE_NAME("tmp_handle_opus.bin"), ret_pkt_ptr->buf_tup());
            RtpPkt* single_pkt = generate_singlenalu_packets((uint8_t*)ret_pkt_ptr->buffer_ptr_->data(),
                                                                 ret_pkt_ptr->data_len());

            single_pkt->set_seq(m_aseq++);
            single_pkt->set_ssrc(m_audio_ssrc);
            single_pkt->set_timestamp((uint32_t)ret_pkt_ptr->dts_);
            single_pkt->set_marker(1);

            std::string publisher_id = m_id;
            publisher_id += "_";
            publisher_id += "audio";
            send_pkt(publisher_id, MEDIA_AUDIO_TYPE, single_pkt);

        }
    }

    return true;
}

void RtpSender::send_pkt(const std::string &publisher_id, MEDIA_PKT_TYPE _t, RtpPkt *_pkt) {
    if (m_send_pkt_cbk) {
        if (_pkt->get_payload_type() == 0) {
            if (MEDIA_VIDEO_TYPE == _t) {
                _pkt->set_payload_type(m_video_payload_type);
            }
            else if (MEDIA_AUDIO_TYPE == _t) {
                _pkt->set_payload_type(m_audio_payload_type);
            }
        }
        // std::string media_type = _t == MEDIA_AUDIO_TYPE ? "audio" : "video";
        // Dvr::wr_block_by_rm_first(DVR_MAKE_FILE_NAME("rtp_send_"+media_type+".rtp"), _pkt->get_data(), _pkt->get_data_length());
        m_send_pkt_cbk(publisher_id, _pkt);
    }
    else {
        LOG_W("send pkt cb null");
    }
}
}