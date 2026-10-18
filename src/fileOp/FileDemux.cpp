
#include "FileDemux.h"
#include "appKernel.h"

#ifndef WIN32
#include <unistd.h>
#endif

#include "Dvr.h"
#include "H264Header.hpp"
#include "logger.hpp"
#include "MediaPkt.hpp"
#include "timeex.hpp"

using namespace std;


#include <iostream>
#include <vector>

namespace nsMedia {
void FileDemuxFf::handle_audioAvPkt(AvPktInfo* _pkt) {
    auto& _avPktPtr = _pkt->pkt;
    /*
    AAC in some container format (FLV, MP4, MKV etc.) need
    to add 7 Bytes ADTS Header in front of AVPacket data manually.
    Other Audio Codec (MP3...) works well.
    */

    const uint8_t *audioBuf    = _avPktPtr->data;
    uint32_t       audioDatLen = _avPktPtr->size;

    auto mkaeAdtsHeader = [](uint8_t *pAACBufferADTS, int _channels,
                             int sample_idx, int aacLen) {
        uint32_t nChannels    = _channels;
        uint8_t  sample_index = sample_idx;

        int     len                      = aacLen + 7;
        uint8_t profile                  = 2;
        uint8_t sampling_frequency_index = sample_index;
        uint8_t channel_configuration    = nChannels;
        pAACBufferADTS[0]                = 0xFF; /* 12-syncword */
        pAACBufferADTS[1] = 0xF0 /* 12-syncword */ | (0 << 3) /*1-ID*/ |
                            (0x00 << 2) /*2-layer*/ |
                            0x01 /*1-protection_absent*/;
        pAACBufferADTS[2] = ((profile - 1) << 6) |
                            ((sampling_frequency_index & 0x0F) << 2) |
                            ((channel_configuration >> 2) & 0x01);
        pAACBufferADTS[3] =
            ((channel_configuration & 0x03) << 6) | ((len >> 11) & 0x03);
        /*0-original_copy*/                /*0-home*/
        /*0-copyright_identification_bit*/ /*0-copyright_identification_start*/
        pAACBufferADTS[4] = (uint8_t)(len >> 3);
        pAACBufferADTS[5] = ((len & 0x07) << 5) | 0x1F;
        pAACBufferADTS[6] = 0xFC | ((len / 1024) & 0x03);
    };

    uint8_t pAACBufferADTS[32] = {0};
    mkaeAdtsHeader(pAACBufferADTS, m_audio_channels, m_audio_sample_index,
                   audioDatLen);
    uint8_t fbuf[1024 * 500] = {0};
    memcpy(fbuf, pAACBufferADTS, 7);
    memcpy(fbuf+7, audioBuf, audioDatLen);
    audioDatLen += 7;
    if(Dvr::enable_dbg_data_wr){
        fwrite(fbuf, 1, audioDatLen, m_audioFp);
    }
    

    // 处理
    {
        // av_pkt_dump2(stdout, _avPktPtr, 0,
        //              m_avFmtCtx->streams[_avPktPtr->stream_index]);

        auto pkt_ptr = std::make_shared<MediaPkt>();

        pkt_ptr->av_type_    = MEDIA_AUDIO_TYPE;
        pkt_ptr->codec_type_ = MEDIA_CODEC_AAC;
        pkt_ptr->fmt_type_   = MEDIA_FORMAT_RAW;

        pkt_ptr->pts_ = _pkt->pts_ms;
        pkt_ptr->dts_ = _pkt->dts_ms;
        // pkt_ptr->is_key_frame_ = (_avPktPtr->flags & AV_PKT_FLAG_KEY) ? 1 : 0;

        // if(2==type)
        //     pkt_ptr->is_seq_hdr_ = true;

        // 注意 长度的关系如下 audioDatLen 等于 _avPktPtr->size + 7
        pkt_ptr->buffer_ptr_->append_data((char *)fbuf, audioDatLen);
        if(m_pkt_out_cbk){
            m_pkt_out_cbk(pkt_ptr);
        }
        m_cur_pkt_vec.push_back(pkt_ptr);
    }
    m_cur_status = Status::Ok;
}

int ParseExtradata(AVStream *_stream, uint8_t *spsBuf, int *spsLen,
                   uint8_t *ppsBuf, int *ppsLen) {
    uint8_t *start_data     = _stream->codecpar->extradata;
    uint8_t *extradata      = _stream->codecpar->extradata;
    int      extradata_size = _stream->codecpar->extradata_size;

    string strTmp = "extradata_size:" + std::to_string(extradata_size);
    LOG_HEX_D(extradata, extradata_size, strTmp.c_str());

    // 1. 跳过前4个字节
    extradata = extradata + 4;

    // 2. byte_5：获取nalu length所占字节数
    int nalu_length_bytes = (*extradata++ & 0x03) + 1;
    LOG_I("nalu_length_bytes:%d", (int)nalu_length_bytes);

    int sps_seen = 0, pps_seen = 0;
    while ((extradata - start_data) < extradata_size) {
        // 3. byte_6：获取下面sps/pps个数
        uint8_t item_nb = *extradata++ & 0x1f;
        std::cout << "item_nb:" << (int)item_nb << std::endl;
        if (!item_nb) {
            continue;
        }

        while (item_nb--) {
            // 4. byte_7 byte_8: 表示sps或者pps长度
            uint16_t uint_size = (extradata[0] << 8) | extradata[1];
            LOG_I("uint_size: %d", uint_size);

            // 5. 数据异常
            if ((extradata - start_data + uint_size + 2) > extradata_size) {
                LOG_I("extradata exception: %d", uint_size);
                goto failed;
            }

            // 6. byte_9: 检查包类型
            uint8_t nalu_type = extradata[2];
            nalu_type         = nalu_type & 0x1f;
            // 7 sps, 8 pps
            LOG_I("nalu_type=%d", nalu_type);

            // 7. sps
            if (nalu_type == 7 && !sps_seen) {
                // b.数据拷贝
                memcpy(spsBuf, extradata + 2, uint_size);
                sps_seen = 1;
                *spsLen  = (int)uint_size;
            }
            // 8. pps
            if (nalu_type == 8 && !pps_seen) {
                // b.数据拷贝
                memcpy(ppsBuf, extradata + 2, uint_size);
                pps_seen = 1;
                *ppsLen  = (int)uint_size;
            }
            extradata = extradata + 2 + uint_size;
        }
    }

    if (sps_seen) {
        LOG_HEX_D(spsBuf, *spsLen, "sps_data:");
    }
    if (pps_seen) {
        LOG_HEX_D(ppsBuf, *ppsLen, "sps_data:");
    }

    if (sps_seen > 0 && pps_seen > 0) {
        LOG_I("get sps pps sess");
        return 0;
    }

failed:
    LOG_E("VideoSend::ParseExtradata failed.");
    return -1;
}

// 得到一个nalu的位置，不包含前导码
static int findFirstNaluHeader(const uint8_t* buf, uint32_t len){
    uint32_t idx = 0;
    while(idx < len-4){
        int pos = Nalu_Header_pos(buf+idx, len-idx);
        if( pos < 0 ){
            idx++;
            continue;
        }
        else{
            return idx + pos;
        }
    }
    return -1;
}

/**
 * @brief 返回得到的nalu数量
 * 
 * @param[in] buf  输入
 * @param[in] len  总长
 * @param[in] naluPos  nalu开始的位置，不包含前导码
 * @param[in] naluStart  nalu开始的位置，包含前导码
 * @param[in] naluLen  nalu长度,包含前导码
 * 
 * @return 
 */
static int processH264Filter(const uint8_t* buf, uint32_t len, uint32_t* naluPos, uint32_t* naluStart, uint32_t* naluLen ){
    uint32_t idx = 0;
    int findNum=0;
    while(idx < len-5){
        // nalu 不包含前导
        int pos = findFirstNaluHeader(buf+idx, len-idx);
        uint32_t lastPos = pos;
        if( pos < 0 ){
            return findNum;
        }
        // 跳过前导，在nalu起始
        idx += pos;
        if(pos > 4 ){
            LOG_E("find nalu err pos=%d", pos );
            return -1;
        }
        naluStart[findNum] = idx-pos;
        naluPos[findNum] = idx;
        // uint8_t type = buf[idx];
       
        // 找到下一个nalu， pos在下一个nalu的起始，或者最后一个nalu的末尾
        pos = findFirstNaluHeader(buf+idx, len-idx);
        if(pos < 0 ){
            uint32_t naluLenTmp = len - idx+lastPos;
            (naluLen[findNum]) = naluLenTmp;
            // LOG_I("find last nalu[%d] type=%x, len=%d", findNum, type, naluLenTmp );
            findNum++;
            return findNum;
        }
        else{
            uint32_t naluLenTmp = pos;
            uint32_t prexIdx = pos+idx;
            // LOG_HEX_D( &buf[prexIdx-4], 10,  "");
            if(buf[prexIdx-4]==0 && buf[prexIdx-3]==0 && buf[prexIdx-2]==0 && buf[prexIdx-1]==1  ){
                // naluLenTmp -= 4;
                idx += (pos-4);
            }
            else{
                // naluLenTmp -= 3;
                idx += (pos-3);
            }
            (naluLen[findNum]) = naluLenTmp;
            
            // LOG_I("find nalu[%d] type=%x, len=%d", findNum, type, naluLenTmp );
            findNum++;
        }
        
    }
    return findNum;
}

void FileDemuxFf::processH264MediaPkt(const uint8_t* buf, uint32_t len, uint8_t naluType, const AvPktInfo* _pkt ){
    auto pkt_ptr = std::make_shared<MediaPkt>();
    auto& _avPktPtr = _pkt->pkt;
    pkt_ptr->av_type_    = MEDIA_VIDEO_TYPE;
    pkt_ptr->codec_type_ = MEDIA_CODEC_H264;
    pkt_ptr->fmt_type_   = MEDIA_FORMAT_RAW;

    if( naluType==7 || naluType==8 ){
                pkt_ptr->is_seq_hdr_   = true;
    }
    else if( naluType == 5 ){
        pkt_ptr->is_key_frame_ = 1;
    }
    else {
        pkt_ptr->is_key_frame_ = 0;
    }

    // LOG_I("nalu type=%x", naluType);
    // LOG_HEX_D(buf, len, "nalu");

    pkt_ptr->pts_ = _pkt->pts_ms;
    pkt_ptr->dts_ = _pkt->dts_ms;
    // pkt_ptr->is_key_frame_ = (_avPktPtr->flags & AV_PKT_FLAG_KEY) ? 1 : 0;

    // pkt_ptr->is_key_frame_ = "2001/10000";
    pkt_ptr->app_          = "2001";
    pkt_ptr->streamname_   = "10000";

    if(buf){
        pkt_ptr->buffer_ptr_->append_data((char *)buf, len );
    }
    else{
        pkt_ptr->buffer_ptr_->append_data( (char*)_avPktPtr->data, _avPktPtr->size );
    }
    
    if(m_pkt_out_cbk){
        m_pkt_out_cbk(pkt_ptr);
    }
    m_cur_pkt_vec.push_back(pkt_ptr);
}

void FileDemuxFf::processH264MediaPkt( const AvPktInfo* _pkt ){
    return processH264MediaPkt(nullptr, 0, 0, _pkt);
}

void FileDemuxFf::handle_videoAvPkt(AvPktInfo* _pkt) {
    auto& _avPktPtr = _pkt->pkt;
    // 送extra数据
    bool _tmpIsProcessExtra = false;
    // 经过 av_bitstream_filter_filter 之后，已经有了sps和pps，所以这里不需要再把 extradata送过去了
    if (!isGetSpsPps && _tmpIsProcessExtra ) {
        // sps和pps存在于extradata中，但是经过 av_bitstream_filter_filter 之后，似乎也有sps和pps，
        //第一帧送出来的数据里面含有 sei(06), sps(67),pps(68),idr(65),且用前导码分开了
        uint8_t *extradata =
            m_avFmtCtx->streams[m_videoStreamIdx]->codecpar->extradata;
        int extradata_size =
            m_avFmtCtx->streams[m_videoStreamIdx]->codecpar->extradata_size;

        auto pkt_ptr = std::make_shared<MediaPkt>();
        {
            pkt_ptr->av_type_    = MEDIA_VIDEO_TYPE;
            pkt_ptr->codec_type_ = MEDIA_CODEC_H264;
            pkt_ptr->fmt_type_   = MEDIA_FORMAT_RAW;

            pkt_ptr->pts_ = _pkt->pts_ms;
            pkt_ptr->dts_ = _pkt->dts_ms;
            pkt_ptr->is_key_frame_ = 0;
            pkt_ptr->is_seq_hdr_   = true;

            pkt_ptr->is_key_frame_ = "2001/10000";
            pkt_ptr->app_          = "2001";
            pkt_ptr->streamname_   = "10000";
            pkt_ptr->buffer_ptr_->append_data((char *)extradata,
                                              extradata_size);
        }

        if(m_pkt_out_cbk){
            m_pkt_out_cbk(pkt_ptr);
        }
        m_cur_pkt_vec.push_back(pkt_ptr);
        isGetSpsPps = true;
        m_cur_status = Status::Ok;
    }

    av_bitstream_filter_filter(m_h264bsfc,
                               m_avFmtCtx->streams[m_videoStreamIdx]->codec,
                               NULL, &_avPktPtr->data, &_avPktPtr->size,
                               _avPktPtr->data, _avPktPtr->size, 0);
    if(Dvr::enable_dbg_data_wr){
        fwrite(_avPktPtr->data, 1, _avPktPtr->size, m_videoFp);
    }

    {
        int naluTypIdx = Nalu_Header_pos(_avPktPtr->data, _avPktPtr->size);
        if (naluTypIdx < 0) {
            LOG_E("demux err nal pos =%x", naluTypIdx);
            return;
        }
        uint8_t naluType = _avPktPtr->data[naluTypIdx];
        // LOG_D("nalu type:%s,type=%x,len=%d", H264_NAL_TYPE_STR(naluType), naluType, _avPktPtr->size );

        // string strPrt = "naluTypIdx="+to_string(naluTypIdx) + "type:" + H264_NAL_TYPE_STR(naluType) + "," + to_string(naluType)
        // + ",byte="+to_string(naluType);
        // LOG_HEX_D(_avPktPtr->data, _avPktPtr->size, strPrt.c_str() );
        /*
        出现了一种情况，在这里会出现一种情况，一个AVPacket中包含了类型为7，8，5的nalu。
        据了解，AVPacket还有半帧的情况？？需要考虑下
        */
        // if(6==naluType){
        if(1){
            uint32_t filtNalu[16]={0};
            uint32_t filtNaluStart[16]={0};
            uint32_t filtNaluLen[16]={0};
            int findNum = processH264Filter(_avPktPtr->data, _avPktPtr->size, filtNalu, filtNaluStart, filtNaluLen );
            if(findNum <= 0 ){
                LOG_E("find nalu err %d", findNum);
                m_cur_status = Status::Error;
                return;
            }
            else{
                for(int i=0; i< findNum; i++ ){
                    uint8_t* naluBuf = _avPktPtr->data+filtNaluStart[i];
                    uint32_t naluLen = filtNaluLen[i];
                    uint8_t naluTypeTmp =  _avPktPtr->data[filtNalu[i]]&0x1f;
                    processH264MediaPkt( naluBuf, naluLen, naluTypeTmp,  _pkt );
                    // LOG_I("find nalu[%d], type=%x, len=%d", i, _avPktPtr->data[filtNalu[i]], filtNaluLen[i] );
                }
                m_cur_status = Status::Ok;
                return;
            }
        }
        else{
            processH264MediaPkt(nullptr, 0, 0, _pkt);
        }
        
    }
    m_cur_status = Status::Ok;
}

int gotSPS = 0, gotPPS = 0;


int64_t AvPktGetPtsMs( const AVPacket *_avPktPtr, const AVFormatContext* _avFmtCtx ){
    return _avPktPtr->pts * av_q2d(_avFmtCtx->streams[_avPktPtr->stream_index]->time_base) * 1000;
}

int64_t AvPktGetDtsMs( const AVPacket *_avPktPtr, const AVFormatContext* _avFmtCtx ){
    return _avPktPtr->dts * av_q2d(_avFmtCtx->streams[_avPktPtr->stream_index]->time_base) * 1000;
}

int64_t AvPktGetDuringMs( const AVPacket *_avPktPtr, const AVFormatContext* _avFmtCtx ){
    return _avPktPtr->duration * av_q2d(_avFmtCtx->streams[_avPktPtr->stream_index]->time_base) * 1000;
}

void FileDemuxFf::handle_avPkt(AVPacket *_avPktPtr) {
    // LOG_I("av pkt %s: pts: %" PRId64 ", dts: %" PRId64 ", duration: %" PRId64 ", size: %d",
    //     _avPktPtr->stream_index == m_videoStreamIdx ? "video":"audio",
    //     _avPktPtr->pts, _avPktPtr->dts, _avPktPtr->duration, _avPktPtr->size);

    // av_pkt_dump2(stdout, _avPktPtr, 1, m_avFmtCtx->streams[_avPktPtr->stream_index]);

    AvPktInfo avpkt;
    avpkt.pts_ms = AvPktGetPtsMs(_avPktPtr, m_avFmtCtx);
    avpkt.dts_ms = AvPktGetDtsMs(_avPktPtr, m_avFmtCtx);
    avpkt.dur_ms = AvPktGetDuringMs(_avPktPtr, m_avFmtCtx);
    avpkt.pkt = _avPktPtr;
    LOG_T("av pkt %s: pts: %" PRId64 ", dts: %" PRId64 ", duration: %" PRId64 ", size: %d\n",
        _avPktPtr->stream_index == m_videoStreamIdx ? "video":"audio",
        avpkt.pts_ms, avpkt.dts_ms, avpkt.dur_ms, _avPktPtr->size);
    if(avpkt.dts_ms<0){
        avpkt.dts_ms = 0;
    }

    if (_avPktPtr->stream_index == m_videoStreamIdx) {
        handle_videoAvPkt(&avpkt);
    } else if (_avPktPtr->stream_index == m_audioStreamIdx) {
        handle_audioAvPkt(&avpkt);
    }
}


void FileDemuxFf::releasse(){
    if(m_h264bsfc){
        av_bitstream_filter_close(m_h264bsfc);
        m_h264bsfc = nullptr;
    }
    if(m_avFmtCtx){
        avformat_close_input(&m_avFmtCtx);
        m_avFmtCtx = nullptr;
    }
    if(m_videoFp){
        fclose(m_videoFp);
        m_videoFp = nullptr;
    }
    if(m_audioFp){
        fclose(m_audioFp);
        m_audioFp = nullptr;
    }
}

bool FileDemuxFf::init(){
    if(m_b_inited){
        return false;
    }

    av_register_all();
    int ret = 0;
    // Input
    if ((ret = avformat_open_input(&m_avFmtCtx, m_filename.c_str(), 0, 0)) <
        0) {
        LOG_E("Open input file failed %s", m_filename.c_str());
        return false;
    }

    if ((ret = avformat_find_stream_info(m_avFmtCtx, 0)) < 0) {
        LOG_E("Retrieve input stream info failed.");
        return false;
    }


    int avpriv_mpeg4audio_sample_rates[] = {96000, 88200, 64000, 48000, 44100,
                                            32000, 24000, 22050, 16000, 12000,
                                            11025, 8000,  7350};

    for (uint32_t i = 0; i < m_avFmtCtx->nb_streams; ++i) {
        if (AVMEDIA_TYPE_VIDEO == m_avFmtCtx->streams[i]->codec->codec_type) {
            m_videoStreamIdx = i;
        }
        else if (AVMEDIA_TYPE_AUDIO == m_avFmtCtx->streams[i]->codec->codec_type) {
            m_audioStreamIdx = i;
            m_audio_channels = m_avFmtCtx->streams[i]->codecpar->channels;

            uint32_t nSampleRate = m_avFmtCtx->streams[i]->codecpar->sample_rate; // 采样频率
            m_audio_sample_index = 8;
            for (uint32_t i = 0;
                 i < sizeof(avpriv_mpeg4audio_sample_rates) / sizeof(avpriv_mpeg4audio_sample_rates[0]); i++) {
                if (avpriv_mpeg4audio_sample_rates[i] == (int)nSampleRate) {
                    m_audio_sample_index = i;
                    break;
                }
            }
        }
    }

    // Dump Format
    av_dump_format(m_avFmtCtx, 0, m_filename.c_str(), 0);

    char *out_filename_v = (char *)"./data/out/fileplay.ffmpeg_demux.h264";  // Output File URL
    char *out_filename_a = (char *)"./data/out/fileplay.ffmpeg_demux.aac";
    m_audioFp            = fopen(out_filename_a, "wb+");
    m_videoFp            = fopen(out_filename_v, "wb+");


    /*
        FIX: H.264 in some container format (FLV, MP4, MKV etc.) need
        "h264_mp4toannexb" bitstream filter (BSF)
          *Add SPS,PPS in front of IDR frame
          *Add start code ("0,0,0,1") in front of NALU
        H.264 in some container (MPEG2TS) don't need this BSF.
        */

    m_h264bsfc = av_bitstream_filter_init("h264_mp4toannexb");




    m_b_inited=true;
    return true;
}

FileDemuxFf::Status FileDemuxFf::get_frame() {
    m_cur_status=Status::Error;
    m_cur_pkt_vec.clear();
    if(!m_b_inited){
        init();
    }
    AVPacket pkt;
    m_startDemuxTimMs = now_millisec();
    if(av_read_frame(m_avFmtCtx, &pkt) >= 0) {       
        handle_avPkt(&pkt);
        av_free_packet(&pkt);
    }
    else {
        LOG_W("no pkt~~~");
        return Status::Eof;
    }
    // if (ret < 0 && ret != AVERROR_EOF) {
    //     LOG_I("Error occurred.");
    //     return;
    // }
    return m_cur_status;
}

FileDemuxFf::~FileDemuxFf(){
    this->releasse();
}

void FileDemuxNative::processFmtDatInter(MediaPkt::Ptr pktPtr) {

    pktPtr->fmt_type_       = MEDIA_FORMAT_FLV;
    pktPtr->key_            = "2001/10000";
    pktPtr->app_            = "2001";
    pktPtr->streamname_     = "10000";

    // 数据信息整理
    if (MEDIA_VIDEO_TYPE == pktPtr->av_type_) {
        uint32_t dfTime  = (pktPtr->dts_ - m_videoLastDtsMs);
        m_videoFps       = dfTime > 0 ? (1000 / dfTime) : 0;
        m_videoLastDtsMs = pktPtr->dts_;
        m_videoPktCache.push_back(pktPtr);
    } else if (MEDIA_AUDIO_TYPE == pktPtr->av_type_) {
        uint32_t dfTime  = (pktPtr->dts_ - m_audioLastDtsMs);
        m_audioFps       = dfTime > 0 ? (1000 / dfTime) : 0;
        m_audioLastDtsMs = pktPtr->dts_;
        m_audioPktCache.push_back(pktPtr);
    } else {
        LOG_W("unknown ptk=%d", pktPtr->av_type_);
    }
}

bool FileDemuxNative::isNeedread() {
    if (!m_isBitrateCtrl) {
        return true;
    }
    if (m_videoPktCache.size() <= 0) {
        return true;
    }

    if (m_audioPktCache.size() <= 0) {
        return true;
    }
    return false;
}

/**
 * @brief 主动读取数据，主动调用回调，向外送数据
 */
FileDemuxNative::Status FileDemuxNative::get_frame() {
    m_fmtDatProcInter.m_processPktCbk = std::bind(
        &FileDemuxNative::processFmtDatInter, this, std::placeholders::_1);
    // FlvDemuxer demuxer(m_fmtCbk.get());
    FlvDemuxer demuxer;
    demuxer.m_media_cbk = [&](MediaPkt::Ptr _pkt){
        m_fmtDatProcInter.output_packet(_pkt);
    };

    FILE *fh_p = fopen(m_filename.c_str(), "r");
    if (!fh_p) {
        LOG_E("fail to open filename:%s\r\n", m_filename.c_str());
        return Status::Error;
    }
    char buffer[2048];
    int  n = 0;
    do {
        // 读取数据，送入解码
        if (isNeedread()) {
            n                        = fread(buffer, 1, sizeof(buffer), fh_p);
            // auto pkt_ptr = std::make_shared<MediaPkt>();
            // pkt_ptr->fmt_type_       = MEDIA_FORMAT_FLV;
            // pkt_ptr->key_            = "2001/10000";
            // pkt_ptr->app_            = "2001";
            // pkt_ptr->streamname_     = "10000";
            // pkt_ptr->buffer_ptr_->append_data(buffer, n);
            demuxer.handle_input(buffer, n);
        }

        {
            // 消费解码数据
            auto nowMs = now_millisec();
            if ((nowMs - m_lastUpdateVideoMs > getVideoCycleMs()) ||
                (!m_isBitrateCtrl)) {
                if (m_videoPktCache.size() > 0) {
                    auto curPkt = m_videoPktCache[0];
                    m_videoPktCache.erase(m_videoPktCache.begin());
                    m_lastUpdateVideoMs = now_millisec();
        if(m_pkt_out_cbk){
            m_pkt_out_cbk(curPkt);
        }
                }
            }

            if ((nowMs - m_lastUpdateAudioMs > getAudioCycleMs()) ||
                (!m_isBitrateCtrl)) {
                if (m_audioPktCache.size() > 0) {
                    auto curPkt = m_audioPktCache[0];
                    m_audioPktCache.erase(m_audioPktCache.begin());
                    m_lastUpdateAudioMs = now_millisec();
        if(m_pkt_out_cbk){
            m_pkt_out_cbk(curPkt);
        }
                }
            }
        }

        // 码率控制，延时等待
        if (m_isBitrateCtrl) {
            usleep(1 * 1000);
        }
    } while (n > 0);
    fclose(fh_p);

    // flush cache
    while (m_audioPktCache.size() > 0) {
        auto curPkt = m_audioPktCache[0];
        m_audioPktCache.erase(m_audioPktCache.begin());
        if(m_pkt_out_cbk){
            m_pkt_out_cbk(curPkt);
        }
    }

    while (m_videoPktCache.size() > 0) {
        auto curPkt = m_videoPktCache[0];
        m_videoPktCache.erase(m_videoPktCache.begin());
        if(m_pkt_out_cbk){
            m_pkt_out_cbk(curPkt);
        }
    }
    return Status::Ok;
}

// 代码暂存，获取sps和pps的
// char sps_buf[256];
// int sps_buf_len = 0;
// char pps_buf[256];
// int pps_buf_len = 0;
// int ParseExtradata(AVStream* _stream)
// {
//     uint8_t* start_data = _stream->codecpar->extradata;
//     uint8_t* extradata  = _stream->codecpar->extradata;
//     int extradata_size  = _stream->codecpar->extradata_size;
//     std::cout << "extradata_size:" << extradata_size << std::endl;
//     for (int i = 0; i < extradata_size; ++i) {
//         printf(" %02x", *(extradata+i));
//     }
//     std::cout << std::endl;
//     // 1. 跳过前4个字节
//     extradata = extradata +4;

//     // 2. byte_5：获取nalu length所占字节数
//     int nalu_length_bytes = (*extradata++ & 0x03) + 1;
//     std::cout << "nalu_length_bytes:" << (int)nalu_length_bytes << std::endl;

//     int sps_seen = 0, pps_seen = 0;
//     while ((extradata - start_data) < extradata_size) {
//         // 3. byte_6：获取下面sps/pps个数
//         uint8_t item_nb = *extradata++ & 0x1f;
//         std::cout << "item_nb:" << (int)item_nb << std::endl;
//         if (!item_nb) {
//             continue;
//         }

//         int ret;
//         while(item_nb--){
//             // 4. byte_7 byte_8: 表示sps或者pps长度
//             uint16_t uint_size = (extradata[0] << 8) | extradata[1];
//             std::cout << "uint_size: " << uint_size << std::endl;

//             // 5. 数据异常
//             if ((extradata - start_data + uint_size + 2) > extradata_size) {
//                  std::cout << "extradata exception " << uint_size <<
//                  std::endl; goto failed;
//             }

//             // 6. byte_9: 检查包类型
//             uint8_t nalu_type =  extradata[2];
//             nalu_type = nalu_type & 0x1f;
//             std::cout << "nalu_type: " << (int)nalu_type << std::endl;

//             // 7. sps
//             if (nalu_type == 7 && !sps_seen) {
//                 std::cout << "--sps--" << std::endl;
//                 // b.数据拷贝
//                 memcpy(sps_buf, extradata + 2, uint_size);
//                 sps_seen = 1;
//                 sps_buf_len = uint_size;
//             }

//             // 8. pps
//             if (nalu_type == 8 && !pps_seen) {
//                 std::cout << "--pps--" << std::endl;

//                 // b.数据拷贝
//                 memcpy(pps_buf, extradata + 2, uint_size);
//                 pps_seen = 1;
//                 pps_buf_len = uint_size;
//             }
//             extradata = extradata + 2 + uint_size;
//         }
//     }
//     if (pps_seen && sps_seen) {
//         std::cout << "sps:";
//         for (int i = 0; i < sps_buf_len; ++i) {
//             printf(" %02x", sps_buf[i]);
//         }
//         std::cout << std::endl;

//         std::cout << "pps:";
//         for (int i = 0; i < pps_buf_len; ++i) {
//             printf(" %02x", pps_buf[i]);
//         }
//         std::cout << std::endl;
//         return 0;
//     }
// failed:
//     std::cout << "VideoSend::ParseExtradata failed." << std::endl;
//     return -1;
// }
}