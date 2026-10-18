
// 自己写的ts解析，有问题


#include "TsMux.h"
#include "Dvr.h"
#include "H264Header.hpp"
#include "MediaPkt.hpp"
#include "AudioPub.hpp"

#ifdef _TS_USE_CUSTOM_

static std::string g_filenameOut_tsMux_handle_video_h264 = "ts-muxer-video.h264";
static std::string g_filenameOut_tsMux_handle_audio_opus = "log-ts-muxer-audio.opus";
namespace nsMedia {

namespace nsFormat {

extern bool AnnexB2Nalus(uint8_t* data, size_t len, std::vector<std::shared_ptr<DataBuffer>>& nalus);

static const uint32_t crc32table[256] = {
    0x00000000, 0xB71DC104, 0x6E3B8209, 0xD926430D, 0xDC760413, 0x6B6BC517,
    0xB24D861A, 0x0550471E, 0xB8ED0826, 0x0FF0C922, 0xD6D68A2F, 0x61CB4B2B,
    0x649B0C35, 0xD386CD31, 0x0AA08E3C, 0xBDBD4F38, 0x70DB114C, 0xC7C6D048,
    0x1EE09345, 0xA9FD5241, 0xACAD155F, 0x1BB0D45B, 0xC2969756, 0x758B5652,
    0xC836196A, 0x7F2BD86E, 0xA60D9B63, 0x11105A67, 0x14401D79, 0xA35DDC7D,
    0x7A7B9F70, 0xCD665E74, 0xE0B62398, 0x57ABE29C, 0x8E8DA191, 0x39906095,
    0x3CC0278B, 0x8BDDE68F, 0x52FBA582, 0xE5E66486, 0x585B2BBE, 0xEF46EABA,
    0x3660A9B7, 0x817D68B3, 0x842D2FAD, 0x3330EEA9, 0xEA16ADA4, 0x5D0B6CA0,
    0x906D32D4, 0x2770F3D0, 0xFE56B0DD, 0x494B71D9, 0x4C1B36C7, 0xFB06F7C3,
    0x2220B4CE, 0x953D75CA, 0x28803AF2, 0x9F9DFBF6, 0x46BBB8FB, 0xF1A679FF,
    0xF4F63EE1, 0x43EBFFE5, 0x9ACDBCE8, 0x2DD07DEC, 0x77708634, 0xC06D4730,
    0x194B043D, 0xAE56C539, 0xAB068227, 0x1C1B4323, 0xC53D002E, 0x7220C12A,
    0xCF9D8E12, 0x78804F16, 0xA1A60C1B, 0x16BBCD1F, 0x13EB8A01, 0xA4F64B05,
    0x7DD00808, 0xCACDC90C, 0x07AB9778, 0xB0B6567C, 0x69901571, 0xDE8DD475,
    0xDBDD936B, 0x6CC0526F, 0xB5E61162, 0x02FBD066, 0xBF469F5E, 0x085B5E5A,
    0xD17D1D57, 0x6660DC53, 0x63309B4D, 0xD42D5A49, 0x0D0B1944, 0xBA16D840,
    0x97C6A5AC, 0x20DB64A8, 0xF9FD27A5, 0x4EE0E6A1, 0x4BB0A1BF, 0xFCAD60BB,
    0x258B23B6, 0x9296E2B2, 0x2F2BAD8A, 0x98366C8E, 0x41102F83, 0xF60DEE87,
    0xF35DA999, 0x4440689D, 0x9D662B90, 0x2A7BEA94, 0xE71DB4E0, 0x500075E4,
    0x892636E9, 0x3E3BF7ED, 0x3B6BB0F3, 0x8C7671F7, 0x555032FA, 0xE24DF3FE,
    0x5FF0BCC6, 0xE8ED7DC2, 0x31CB3ECF, 0x86D6FFCB, 0x8386B8D5, 0x349B79D1,
    0xEDBD3ADC, 0x5AA0FBD8, 0xEEE00C69, 0x59FDCD6D, 0x80DB8E60, 0x37C64F64,
    0x3296087A, 0x858BC97E, 0x5CAD8A73, 0xEBB04B77, 0x560D044F, 0xE110C54B,
    0x38368646, 0x8F2B4742, 0x8A7B005C, 0x3D66C158, 0xE4408255, 0x535D4351,
    0x9E3B1D25, 0x2926DC21, 0xF0009F2C, 0x471D5E28, 0x424D1936, 0xF550D832,
    0x2C769B3F, 0x9B6B5A3B, 0x26D61503, 0x91CBD407, 0x48ED970A, 0xFFF0560E,
    0xFAA01110, 0x4DBDD014, 0x949B9319, 0x2386521D, 0x0E562FF1, 0xB94BEEF5,
    0x606DADF8, 0xD7706CFC, 0xD2202BE2, 0x653DEAE6, 0xBC1BA9EB, 0x0B0668EF,
    0xB6BB27D7, 0x01A6E6D3, 0xD880A5DE, 0x6F9D64DA, 0x6ACD23C4, 0xDDD0E2C0,
    0x04F6A1CD, 0xB3EB60C9, 0x7E8D3EBD, 0xC990FFB9, 0x10B6BCB4, 0xA7AB7DB0,
    0xA2FB3AAE, 0x15E6FBAA, 0xCCC0B8A7, 0x7BDD79A3, 0xC660369B, 0x717DF79F,
    0xA85BB492, 0x1F467596, 0x1A163288, 0xAD0BF38C, 0x742DB081, 0xC3307185,
    0x99908A5D, 0x2E8D4B59, 0xF7AB0854, 0x40B6C950, 0x45E68E4E, 0xF2FB4F4A,
    0x2BDD0C47, 0x9CC0CD43, 0x217D827B, 0x9660437F, 0x4F460072, 0xF85BC176,
    0xFD0B8668, 0x4A16476C, 0x93300461, 0x242DC565, 0xE94B9B11, 0x5E565A15,
    0x87701918, 0x306DD81C, 0x353D9F02, 0x82205E06, 0x5B061D0B, 0xEC1BDC0F,
    0x51A69337, 0xE6BB5233, 0x3F9D113E, 0x8880D03A, 0x8DD09724, 0x3ACD5620,
    0xE3EB152D, 0x54F6D429, 0x7926A9C5, 0xCE3B68C1, 0x171D2BCC, 0xA000EAC8,
    0xA550ADD6, 0x124D6CD2, 0xCB6B2FDF, 0x7C76EEDB, 0xC1CBA1E3, 0x76D660E7,
    0xAFF023EA, 0x18EDE2EE, 0x1DBDA5F0, 0xAAA064F4, 0x738627F9, 0xC49BE6FD,
    0x09FDB889, 0xBEE0798D, 0x67C63A80, 0xD0DBFB84, 0xD58BBC9A, 0x62967D9E,
    0xBBB03E93, 0x0CADFF97, 0xB110B0AF, 0x060D71AB, 0xDF2B32A6, 0x6836F3A2,
    0x6D66B4BC, 0xDA7B75B8, 0x035D36B5, 0xB440F7B1};

uint32_t  mpeg_crc32(uint32_t crc, const uint8_t *buffer, uint32_t size) {
    unsigned int i;

    for (i = 0; i < size; i++) {
        crc = crc32table[(crc ^ buffer[i]) & 0xff] ^ (crc >> 8);
    }
    return crc;
}


uint32_t mpeg_crc32_tttt(uint32_t crc, const uint8_t *buffer, uint32_t size){
    return mpeg_crc32(crc, buffer, size);
}



// uint8_t TsMux::H264_AUD_DATA[] = {0x00, 0x00, 0x00, 0x01, 0x09, 0xff};
//[todo] 测试ts mux时使用的
uint8_t TsMux::H264_AUD_DATA[] = {0x00, 0x00, 0x00, 0x01, 0x09, 0xf0};
uint8_t TsMux::H265_AUD_DATA[] = {0x00, 0x00, 0x00, 0x01, 0x46, 0x01, 0x50};

uint8_t *TsMux::GetH264AudData(size_t &len) {
    len = sizeof(H264_AUD_DATA);
    return H264_AUD_DATA;
}

uint8_t *TsMux::GetH265AudData(size_t &len) {
    len = sizeof(H265_AUD_DATA);
    return H265_AUD_DATA;
}

TsMux::TsMux() {
    m_name = "mpegtsmux";

    // memset(pat_data_, 0xff, TS_PACKET_SIZE);
    memset(pmt_data_, 0xff, TS_PACKET_SIZE);

    pmt_data_[0] = 0x47; //sync_byte(8): 0x47
    pmt_data_[1] = 0x50; //transport_error_indicator(1): 0
                         //payload_unit_start_indicator(1): 1
                         //transport_priority(1): 0
    pmt_data_[2] = 0x00; //PID(13): 0x1001, 4097
    pmt_data_[3] = 0x10; //transport_scrambling_control(2): 0
    //adaptation_field_control(2): 0b01, not AdaptationField and only payload
    //continuity_counter(4): 0
    pmt_data_[4] = 0x00; //adaptation_field_length(8):0
}

void TsMux::ReportEvent(const std::string &type, const std::string &value) {
    // if (report_) { report_->OnReport(name_, type, value); }
    if(m_report_cbk){
        m_report_cbk(m_name, type, value);
    }
}

int TsMux::WritePat() {
    uint8_t datBuf[TS_PACKET_SIZE];
    memset(datBuf, 0xff, TS_PACKET_SIZE);
    {
        TsHeader tsHdr;
        {
            tsHdr._transport_error_indicator = 0;
            tsHdr._payload_unit_start_indicator = 1;
            tsHdr._transport_priority = 0;
            tsHdr._PID = 0;
            tsHdr._transport_scrambling_control = 0;
            tsHdr._adaptation_field_control = 1;
            tsHdr._continuity_counter = m_pmtCnt++;
            tsHdr.genFrame(datBuf);
        }

        PatInfo patHdr;
        patHdr._table_id = 0;

        patHdr._section_syntax_indicator = 1;
        patHdr._reserved0 = 0;
        patHdr._reserved1 = 3;
        patHdr._section_length = 13;
        patHdr._transport_stream_id = 1;
        patHdr._reserved3 = 3;
        patHdr._version_number = 0;
        patHdr._current_next_indicator = 1;
        patHdr._section_number = 0;
        patHdr._last_section_number = 0;

        PID_INFO pidInfo;
        pidInfo._program_number = 1;
        pidInfo._pid = 0x1000;
        patHdr._pid_vec.push_back(pidInfo);
        datBuf[4] = 0;
        patHdr.genFrame(datBuf + 5);
    }
    LOG_I("ts_out %s", __FUNCTION__);
    MediaPkt::Ptr pkt_ptr;
    TsOutput(pkt_ptr, datBuf);
    return 0;
}

int TsMux::WritePmt() {
    static int cnt = 0;
    TsHeader tsHdr;
    {
        tsHdr._transport_error_indicator = 0;

        tsHdr._payload_unit_start_indicator = 1;
        tsHdr._transport_priority = 0;
        tsHdr._PID = 4096;

        tsHdr._transport_scrambling_control = 0;
        tsHdr._adaptation_field_control = 1;
        tsHdr._continuity_counter = cnt++;
        tsHdr.genFrame(pmt_data_);
        pmt_data_[4] = 0;
    }

    PmtInfo pmtInfo;
    pmtInfo._table_id = PAT_TID_PMS;
    pmtInfo._section_syntax_indicator = 1;
    pmtInfo._reserved1 = 0;
    pmtInfo._reserved2 = 3;
    pmtInfo._reserved = 3;
    pmtInfo._reserved3 = 7;
    pmtInfo._reserved4 = 0xf;

    pmtInfo._version_number = 0;

    pmtInfo._program_number = pmt_pn;

    pmtInfo._current_next_indicator = 1;
    pmtInfo._section_number = 0;
    pmtInfo._last_section_number = 0;

    pmtInfo._program_info_length = pminfo_len_;

    StreamPidInfo sInfoVideo;
    switch (getVideoCodec()) {
    case MEDIA_CODEC_H264: {
        sInfoVideo._reserved1 = 0x7;
        sInfoVideo._reserved = 0xf;
        sInfoVideo._elementary_PID = 256;
        sInfoVideo._stream_type = 27;
        pmtInfo._stream_pid_vec.push_back(sInfoVideo);
    } break;
    default: FATAL("unknown code=%d\n"); break;
    }

    switch (getAudioCodec()) {
    case MEDIA_CODEC_OPUS: {
        StreamPidInfo sInfoAudio;
        sInfoAudio._reserved1 = 0x7;
        sInfoAudio._reserved = 0xf;
        sInfoAudio._elementary_PID = 257;
        sInfoAudio._stream_type = 6;
        sInfoAudio._ES_info_length = 0x10;

        ES_INFO esInfo;
        esInfo.descriptor_tag_ = 5;
        esInfo.descriptor_length = 4;
        esInfo.desc_ = "Opus";
        sInfoAudio.es_info_vec.push_back(esInfo);
        esInfo.descriptor_tag_ = 127;
        esInfo.descriptor_length = 2;
        esInfo.desc_.clear();
        esInfo.desc_.push_back(0x80);
        esInfo.desc_.push_back(0x02);
        sInfoAudio.es_info_vec.push_back(esInfo);
        esInfo.descriptor_tag_ = 10;
        esInfo.descriptor_length = 4;
        esInfo.desc_ = "und";
        sInfoAudio.es_info_vec.push_back(esInfo);

        pmtInfo._stream_pid_vec.push_back(sInfoAudio);

        pmtInfo._reserved3 = 0x7;
        pmtInfo._PCR_PID = pcr_id_;
    } break;
    case MEDIA_CODEC_AAC: {
        StreamPidInfo sInfoAudio;
        sInfoAudio._reserved1 = 0x7;
        sInfoAudio._reserved = 0xf;
        sInfoAudio._elementary_PID = 257;
        sInfoAudio._stream_type = 15;
        pmtInfo._stream_pid_vec.push_back(sInfoAudio);

        pmtInfo._reserved3 = 0x7;
        pmtInfo._PCR_PID = pcr_id_;
    } break;
    default: FATAL("unknown code=%d\n"); break;
    }

    pmtInfo.genFrame(pmt_data_ + 5);

    LOG_I("ts_out %s", __FUNCTION__);
    MediaPkt::Ptr pkt_ptr;
    TsOutput(pkt_ptr, pmt_data_);
    return 0;
}

bool TsMux::bNeedWratePatPmt(){
    static bool bIsWrPatPmt = false;
    if(!bIsWrPatPmt){
        bIsWrPatPmt = true;
        return true;
    }
    return false;
}

// This entry is used to receive media data
int TsMux::InputPacket(MediaPkt::Ptr pkt_ptr) {
    handle_pkt(pkt_ptr);
    return 0;
}

void TsMux::handle_pkt(MediaPkt::Ptr pkt_ptr) {
    if (pkt_ptr->av_type_ == MEDIA_METADATA_TYPE) {
        LINE_LOG_I("mpegts mux discard metadata packet");
        return;
    }
    // LOG_I("mux handle pkt:%s", pkt_ptr->dump().c_str() );
    if (pkt_ptr->codec_type_ == MEDIA_CODEC_H264) {
        Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(g_filenameOut_tsMux_handle_video_h264), (uint8_t*)pkt_ptr->data(), pkt_ptr->buffer_ptr_->data_len());
    }

    if (!ready_ && (!video_ready_ || !audio_ready_) && (wait_queue_.size() < 30)) {
        if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
            video_ready_ = true;
            SetVideoCodec(pkt_ptr->codec_type_);
            LINE_LOG_I("set video codec type:%s", codectype_tostring(pkt_ptr->codec_type_).c_str());
        }
        else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
            audio_ready_ = true;
            LINE_LOG_I("set audio codec type:%s", codectype_tostring(pkt_ptr->codec_type_).c_str());
            SetAudioCodec(pkt_ptr->codec_type_);
        }
        wait_queue_.push(pkt_ptr);
        return;
    }
    ready_ = true;
    // if (last_patpmt_ts_ < 0 || (pkt_ptr->dts_ - last_patpmt_ts_) >= patpmt_interval_) {
    //     WritePat();
    //     WritePmt();
    //     last_patpmt_ts_ = pkt_ptr->dts_;
    // }

    while (wait_queue_.size() > 0) {
        auto current_pkt_ptr = wait_queue_.front();
        wait_queue_.pop();
        // LOG_HEX((uint8_t *)current_pkt_ptr->buffer_ptr_->data(),
        //         current_pkt_ptr->buffer_ptr_->data_len(), "out_to_ts_data");
        HandlePacket(current_pkt_ptr);
    }
    HandlePacket(pkt_ptr);
}

int TsMux::HandlePacket(MediaPkt::Ptr pkt_ptr) {

    if (bNeedWratePatPmt()) {
        WritePat();
        WritePmt();
        last_patpmt_ts_ = pkt_ptr->dts_;
    }
    // LOG_I("bNeedWratePatPmt=%d,%d", m_cur_pkt_cnt, bNeedWratePatPmt());

    static uint32_t videoPktCnt=0, audioPktCnt=0;
    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        // LOG_I("ts_mux_handle: media_pkt=cnt=%d %s", videoPktCnt++, pkt_ptr->dump().c_str());
        SetVideoCodec(pkt_ptr->codec_type_);
        return HandleVideo(pkt_ptr);
    }
    else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        // LOG_I("ts_mux_handle: media_pkt=cnt=%d %s", audioPktCnt++, pkt_ptr->dump().c_str());
        SetAudioCodec(pkt_ptr->codec_type_);
        return HandleAudio(pkt_ptr);
    }
    else {
        char error_sz[128];
        snprintf(error_sz, sizeof(error_sz), "packet av type(%d) is unkown",
                 pkt_ptr->av_type_);
        ReportEvent("error", error_sz);
        LINE_LOG_E("packet av type(%d) is unkown", pkt_ptr->av_type_);
    }
    return 0;
}
int TsMux::HandleVideo(MediaPkt::Ptr pkt_ptr) {
    if (pkt_ptr->codec_type_ == MEDIA_CODEC_H264) { return HandleH264(pkt_ptr); }
    else if (pkt_ptr->codec_type_ == MEDIA_CODEC_VP8) { return HandleVpx(pkt_ptr); }
    else if (pkt_ptr->codec_type_ == MEDIA_CODEC_H265) { return HandleH265(pkt_ptr); }
    else {
        std::string strTmp = "handle video can't handle codec type:"+std::to_string(pkt_ptr->codec_type_);
        ReportEvent("error", strTmp);
    }
    return 0;
}

int GetSpsPpsFromExtraData(uint8_t *pps, size_t& pps_len, 
                           uint8_t *sps, size_t& sps_len, 
                           const uint8_t *extra_data, size_t extra_len)
{
    if (extra_len == 0) {
        return -1;
    }
    const unsigned char * body= nullptr;
    int iIndex = 0;
    
    body = extra_data;

    if(extra_len >4){
        if(body[4] != 0xff || body[5] != 0xe1) {
            return -1;
        }
    }

    iIndex += 4;//0xff
    
    /*sps*/
    iIndex += 1;//0xe1
    iIndex += 1;//sps len start
    sps_len = (size_t)body[iIndex++] << 8;
    sps_len += body[iIndex++];
    memcpy(sps, &body[iIndex], sps_len);
    iIndex +=  sps_len;

    /*pps*/
    iIndex++;//0x01
    pps_len = body[iIndex++] << 8;
    pps_len += body[iIndex++];
    memcpy(pps, &body[iIndex], pps_len);
    iIndex +=  pps_len;
    extra_len = iIndex;

    return 0;
}


inline bool H264_IS_SEI(uint8_t nalu_type) {
    return ((nalu_type & 0x1f) == kSei);
}

bool Avcc2Nalus(uint8_t* data, size_t len, std::vector<std::shared_ptr<DataBuffer>>& nalus) {
    const uint32_t kMaxLen = 10*1000*1000;

    if (len < 4) {
        return false;
    }

    int64_t data_len = (int64_t)len;
    uint8_t* p = data;

    while(data_len > 0) {
        uint32_t nalu_len = read_4bytes(p);
        if (nalu_len > kMaxLen) {
            return false;
        }
        p += 4;
        data_len -= 4;

        std::shared_ptr<DataBuffer> nalu_ptr = std::make_shared<DataBuffer>(4 + nalu_len + 1024);
        uint8_t nalu_data[4];
        nalu_data[0] = 0x00;
        nalu_data[1] = 0x00;
        nalu_data[2] = 0x00;
        nalu_data[3] = 0x01;

        nalu_ptr->append_data((char*)nalu_data, sizeof(nalu_data));
        nalu_ptr->append_data((char*)p, nalu_len);

        nalus.push_back(nalu_ptr);
        p += nalu_len;
        data_len -= nalu_len;
    }
    return true;
}

int TsMux::HandleH264(MediaPkt::Ptr pkt_ptr) {
    uint8_t *p = (uint8_t *)pkt_ptr->buffer_ptr_->data();
    // LOG_HEX((uint8_t *)pkt_ptr->buffer_ptr_->data(), pkt_ptr->buffer_ptr_->data_len(), "handle_h264:");
    // LOG_I("%s", pkt_ptr->Dump().c_str() );
    if (!is_annexb_) {
        if (p[0] == 0 && p[1] == 0 && p[2] == 0 && p[3] == 1) { is_annexb_ = true; }
        else { is_annexb_ = false; }
    }

    static uint8_t bufH264Sei[1024] = {0};
    static uint32_t bufH264SeiLen = 0;
    if (pkt_ptr->buffer_ptr_->data_len() == 2) { FATAL("unknown ts pkt\n"); }

    if (pkt_ptr->is_seq_hdr_) {
        uint8_t *data = (uint8_t *)pkt_ptr->buffer_ptr_->data();
        size_t data_len = pkt_ptr->buffer_ptr_->data_len();
        if (!is_annexb_) {
            int ret = GetSpsPpsFromExtraData(pps_, pps_len_, sps_, sps_len_, data, data_len);
            if (ret != 0) {
                LINE_LOG_E("get pps/sps from extra data error");
                pps_len_ = 0;
                sps_len_ = 0;
                return 0;
            }
        }
        else {
            int pos = GetNaluTypePos(data);
            uint8_t nalu_type = data[pos] & 0x1f;
            if (H264_IS_PPS(nalu_type)) {
                pps_len_ = data_len;
                memcpy(pps_, data, pps_len_);
                LOG_I("mux_handle h264 pps");
                return 0;
            }
            if (H264_IS_SPS(nalu_type)) {
                sps_len_ = data_len;
                memcpy(sps_, data, sps_len_);
                LOG_I("mux_handle h264 sps");
                return 0;
            }
            else if (H264_IS_SEI(nalu_type)) {
                LOG_I("mux_handle h264 sei");
                bufH264SeiLen = data_len;
                memcpy(bufH264Sei, data, bufH264SeiLen);
            }
        }
        return 0;
    }

    {
        uint8_t *data = (uint8_t *)pkt_ptr->buffer_ptr_->data();
        size_t data_len = pkt_ptr->buffer_ptr_->data_len();
        if (!is_annexb_) {}
        else {
            int pos = GetNaluTypePos(data);
            uint8_t nalu_type = data[pos] & 0x1f;
            if (H264_IS_SEI(nalu_type)) {
                LOG_I("mux_handle handle h264 sei 1== %d", data_len);
                bufH264SeiLen = data_len;
                memcpy(bufH264Sei, data, bufH264SeiLen);
            }
        }
    }
    if (sps_len_ < 0 || pps_len_ < 0) { return 0; }

    std::vector<std::shared_ptr<DataBuffer>> nalus;
    bool ret = false;
    if (is_annexb_) {
        ret = AnnexB2Nalus((uint8_t *)pkt_ptr->buffer_ptr_->data(),
                           pkt_ptr->buffer_ptr_->data_len(), nalus);
    }
    else {
        ret = Avcc2Nalus((uint8_t *)pkt_ptr->buffer_ptr_->data(),
                         pkt_ptr->buffer_ptr_->data_len(), nalus);
    }
    if (!ret) {
        ReportEvent("error", "avcc/annexb to nalus error");
        return -1;
    }

    MediaPkt::Ptr nalu_pkt_ptr = std::make_shared<MediaPkt>();

    nalu_pkt_ptr->copy_properties(pkt_ptr);
    
    bool has_keyframe = false;
    for (std::shared_ptr<DataBuffer> item : nalus) {
        uint8_t *data = (uint8_t *)item->data();
        size_t data_len = (size_t)item->data_len();
        int pos = GetNaluTypePos(data);

        if (pos != 4) { LINE_LOG_I("nale type pos:%d", pos); }
        uint8_t nalu_type = data[pos] & 0x1f;
        if (H264_IS_AUD(nalu_type)) { continue; }
        if (H264_IS_PPS(nalu_type)) {
            pps_len_ = data_len - pos;
            memcpy(pps_, data + pos, pps_len_);
            continue;
        }
        if (H264_IS_SPS(nalu_type)) {
            sps_len_ = data_len - pos;
            memcpy(sps_, data + pos, sps_len_);
            continue;
        }
        if (H264_IS_SEI(nalu_type)) {
            bufH264SeiLen = data_len - pos;
            memcpy(bufH264Sei, data + pos, bufH264SeiLen);
            continue;
        }

        if (H264_IS_KEYFRAME(nalu_type)) {
            has_keyframe = true;
            keyframe_ready_ = true;
        }
    }

    if (!keyframe_ready_) {
        return 0;
    }

    nalu_pkt_ptr->buffer_ptr_->reset();

    size_t aud_data_len = 0;
    uint8_t *aud_data = GetH264AudData(aud_data_len);
    nalu_pkt_ptr->buffer_ptr_->append_data((char *)aud_data, aud_data_len);

    for (std::shared_ptr<DataBuffer> item : nalus) {
        uint8_t *data = (uint8_t *)item->data();
        size_t data_len = (size_t)item->data_len();
        int pos = GetNaluTypePos(data);
        uint8_t nalu_type = data[pos] & 0x1f;
        
        LOG_I("NALU: type=%d, data_len=%zu, pos=%d, nalu_len=%zu", nalu_type, data_len, pos, data_len - pos);
        
        if (H264_IS_AUD(nalu_type) || H264_IS_PPS(nalu_type) || H264_IS_SPS(nalu_type) || H264_IS_SEI(nalu_type)) {
            continue;
        }

        if (H264_IS_KEYFRAME(nalu_type)) {
            uint8_t start_code[4] = {0, 0, 0, 1};
            LOG_I("Keyframe: sps_len=%d, pps_len=%d, sei_len=%d", sps_len_, pps_len_, bufH264SeiLen);
            nalu_pkt_ptr->buffer_ptr_->append_data((char *)start_code, 4);
            nalu_pkt_ptr->buffer_ptr_->append_data((char *)sps_, sps_len_);
            nalu_pkt_ptr->buffer_ptr_->append_data((char *)start_code, 4);
            nalu_pkt_ptr->buffer_ptr_->append_data((char *)pps_, pps_len_);
            
            if (bufH264SeiLen > 0) {
                nalu_pkt_ptr->buffer_ptr_->append_data((char *)start_code, 4);
                nalu_pkt_ptr->buffer_ptr_->append_data((char *)bufH264Sei, bufH264SeiLen);
                bufH264SeiLen = 0;
            }
        }

        uint8_t start_code[4] = {0, 0, 0, 1};
        nalu_pkt_ptr->buffer_ptr_->append_data((char *)start_code, 4);
        LOG_I("Appending NALU data: type=%d, data_len=%zu, pos=%d, append_len=%zu, first_bytes=%02x %02x %02x %02x", 
              nalu_type, data_len, pos, data_len - pos, 
              (data + pos)[0], (data + pos)[1], (data + pos)[2], (data + pos)[3]);
        nalu_pkt_ptr->buffer_ptr_->append_data((char *)data + pos, data_len - pos);
    }

    WritePes(nalu_pkt_ptr);

    return 0;
}

int GetHevcDecInfoFromExtradata(HEVC_DEC_CONF_RECORD* hevc_dec_info, 
                                const uint8_t *extra_data, size_t extra_len)
{
    const uint8_t* p = extra_data;
    const uint8_t* end = extra_data + extra_len;

    hevc_dec_info->configuration_version = *p;
    if (hevc_dec_info->configuration_version != 1) {
        return -1;
    }
    p++;

    //general_profile_space(2bits), general_tier_flag(1bit), general_profile_idc(5bits)
    hevc_dec_info->general_profile_space = (*p >> 6) & 0x03;
    hevc_dec_info->general_tier_flag = (*p >> 5) & 0x01;
    hevc_dec_info->general_profile_idc = *p & 0x1F;
    p++;

    //general_profile_compatibility_flags: 32bits
    hevc_dec_info->general_profile_compatibility_flags = read_4bytes(p);
    p += 4;

    //general_constraint_indicator_flags: 48bits
    int64_t general_constraint_indicator_flags = read_4bytes(p);
    p += 4;
    general_constraint_indicator_flags = (general_constraint_indicator_flags << 16) | (read_2bytes(p));
    p += 2;
    hevc_dec_info->general_constraint_indicator_flags = general_constraint_indicator_flags;

    //general_level_idc: 8bits
    hevc_dec_info->general_level_idc = *p;
    p++;

    //min_spatial_segmentation_idc: xxxx 14bits
    hevc_dec_info->min_spatial_segmentation_idc = read_2bytes(p) & 0x0fff;
    p += 2;

    //parallelismType: xxxx xx 2bits
    hevc_dec_info->parallelism_type = *p & 0x03;
    p++;

    //chromaFormat: xxxx xx 2bits
    hevc_dec_info->chroma_format = *p & 0x03;
    p++;

    //bitDepthLumaMinus8: xxxx x 3bits
    hevc_dec_info->bitdepth_lumaminus8 = *p & 0x07;
    p++;

    //bitDepthChromaMinus8: xxxx x 3bits
    hevc_dec_info->bitdepth_chromaminus8 = *p & 0x07;
    p++;

    //avgFrameRate: 16bits
    hevc_dec_info->avg_framerate = read_2bytes(p);
    p += 2;

    //8bits: constantFrameRate(2bits), numTemporalLayers(3bits), 
    //       temporalIdNested(1bit), lengthSizeMinusOne(2bits)
    hevc_dec_info->constant_frameRate  = (*p >> 6) & 0x03;
    hevc_dec_info->num_temporallayers  = (*p >> 3) & 0x07;
    hevc_dec_info->temporalid_nested   = (*p >> 2) & 0x01;
    hevc_dec_info->lengthsize_minusone = *p & 0x03;
    p++;

    uint8_t arrays_num = *p;
    p++;

    //parse vps/pps/sps
    for (int index = 0; index < arrays_num; index++) {
        HEVC_NALUnit hevc_unit;

        if ((p + 5) > end) {
            return -1;
        }
        hevc_unit.array_completeness = (*p >> 7) & 0x01;
        hevc_unit.nal_unit_type = *p & 0x3f;
        p++;
        hevc_unit.num_nalus = read_2bytes(p);
        p += 2;

        for (int i = 0; i < hevc_unit.num_nalus; i++) {
            HEVC_NALU_DATA data_item;
            uint16_t nalUnitLength = read_2bytes(p);
            p += 2;

            if ((p + nalUnitLength) > end) {
                return -1;
            }
            //copy vps/pps/sps data
            data_item.nalu_data.resize(nalUnitLength);
            memcpy((uint8_t*)(&data_item.nalu_data[0]), p, nalUnitLength);
            p += nalUnitLength;

            hevc_unit.nal_data_vec.push_back(data_item);
        }
        hevc_dec_info->nalu_vec.push_back(hevc_unit);
    }
    return 0;
}


int GetVpsSpsPpsFromHevcDecInfo(HEVC_DEC_CONF_RECORD* hevc_dec_info,
                                uint8_t* vps, size_t& vps_len,
                                uint8_t* sps, size_t& sps_len,
                                uint8_t* pps, size_t& pps_len)
{
    vps_len = 0;
    sps_len = 0;
    pps_len = 0;

    for(size_t i = 0; i < hevc_dec_info->nalu_vec.size(); i++) {
        HEVC_NALUnit nalu_unit = hevc_dec_info->nalu_vec[i];
        if (nalu_unit.nal_unit_type == NAL_UNIT_VPS) {
            vps_len = nalu_unit.nal_data_vec[0].nalu_data.size();
            memcpy(vps, (uint8_t*)(&nalu_unit.nal_data_vec[0].nalu_data[0]), vps_len);
        }
        if (nalu_unit.nal_unit_type == NAL_UNIT_SPS) {
            sps_len = nalu_unit.nal_data_vec[0].nalu_data.size();
            memcpy(sps, (uint8_t*)(&nalu_unit.nal_data_vec[0].nalu_data[0]), sps_len);
        }
        if (nalu_unit.nal_unit_type == NAL_UNIT_PPS) {
            pps_len = nalu_unit.nal_data_vec[0].nalu_data.size();
            memcpy(pps, (uint8_t*)(&nalu_unit.nal_data_vec[0].nalu_data[0]), pps_len);
        }
    }

    if ((vps_len == 0) || (sps_len == 0) || (pps_len == 0)) {
        return -1;
    }
    return 0;
}

int TsMux::HandleH265(MediaPkt::Ptr pkt_ptr) {
    if (pkt_ptr->is_seq_hdr_) {
        uint8_t *data = (uint8_t *)pkt_ptr->buffer_ptr_->data();
        size_t data_len = pkt_ptr->buffer_ptr_->data_len();
        HEVC_DEC_CONF_RECORD hevc_info;

        int ret = GetHevcDecInfoFromExtradata(&hevc_info, data, data_len);
        if (ret == 0) {
            GetVpsSpsPpsFromHevcDecInfo(&hevc_info, vps_, vps_len_, sps_, sps_len_,
                                        pps_, pps_len_);
        }
        return ret;
    }

    std::vector<std::shared_ptr<DataBuffer>> nalus;
    bool ret = Avcc2Nalus((uint8_t *)pkt_ptr->buffer_ptr_->data(),
                          pkt_ptr->buffer_ptr_->data_len(), nalus);
    if (!ret) {
        ReportEvent("error", "Avcc to Nalus error");
        return -1;
    }
// static const uint8_t H264_START_CODE[4] = {0x00, 0x00, 0x00, 0x01};
static const uint8_t H265_START_CODE[4] = {0x00, 0x00, 0x00, 0x01};

    MediaPkt::Ptr nalu_pkt_ptr = std::make_shared<MediaPkt>();
    bool append_vps_pps_sps = false;

    for (std::shared_ptr<DataBuffer> item : nalus) {
        uint8_t *data = (uint8_t *)item->data();
        size_t data_len = (size_t)item->data_len();

        uint8_t nalu_type = GET_HEVC_NALU_TYPE(data[4]);
        if (nalu_type == NAL_UNIT_ACCESS_UNIT_DELIMITER) { continue; }

        nalu_pkt_ptr->copy_properties(pkt_ptr);
        nalu_pkt_ptr->buffer_ptr_->reset();

        size_t aud_data_len = 0;
        uint8_t *aud_data = GetH265AudData(aud_data_len);
        nalu_pkt_ptr->buffer_ptr_->append_data((char *)aud_data, aud_data_len);
        if ((nalu_type >= NAL_UNIT_CODED_SLICE_BLA)
            && (nalu_type <= NAL_UNIT_RESERVED_23) && !append_vps_pps_sps) {
            nalu_pkt_ptr->buffer_ptr_->append_data((char *)H265_START_CODE,
                                                  sizeof(H265_START_CODE));
            nalu_pkt_ptr->buffer_ptr_->append_data((char *)vps_, vps_len_);
            nalu_pkt_ptr->buffer_ptr_->append_data((char *)H265_START_CODE,
                                                  sizeof(H265_START_CODE));
            nalu_pkt_ptr->buffer_ptr_->append_data((char *)sps_, sps_len_);
            nalu_pkt_ptr->buffer_ptr_->append_data((char *)H265_START_CODE,
                                                  sizeof(H265_START_CODE));
            nalu_pkt_ptr->buffer_ptr_->append_data((char *)pps_, pps_len_);
            append_vps_pps_sps = true;
        }
        nalu_pkt_ptr->buffer_ptr_->append_data((char *)H265_START_CODE,
                                              sizeof(H265_START_CODE));
        nalu_pkt_ptr->buffer_ptr_->append_data((char *)data + 4, data_len - 4);

        WritePes(nalu_pkt_ptr);
    }

    return 0;
}

int TsMux::HandleVpx(MediaPkt::Ptr pkt_ptr) { return WritePes(pkt_ptr); }

int TsMux::HandleAudio(MediaPkt::Ptr pkt_ptr) {
    if (pkt_ptr->codec_type_ == MEDIA_CODEC_AAC) { return HandleAudioAac(pkt_ptr); }
    else if (pkt_ptr->codec_type_ == MEDIA_CODEC_OPUS) { return HandleAudioOpus(pkt_ptr); }
    char error_sz[128];
    snprintf(error_sz, sizeof(error_sz), "not support audio codec type:%s",
             codectype_tostring(pkt_ptr->codec_type_).c_str());
    ReportEvent("error", error_sz);
    return -1;
}

int TsMux::HandleAudioAac(MediaPkt::Ptr pkt_ptr) {
    audio_codec_type_ = MEDIA_CODEC_AAC;

    if ((aac_type_ == 0) || (sample_rate_ == 0) || (channel_ == 0)) {
        LINE_LOG_E("audio config is not ready");
        return 0;
    }

    uint8_t adts_data[7];
    int data_len = pkt_ptr->buffer_ptr_->data_len();
    int adts_len = make_adts(adts_data, aac_type_, sample_rate_, channel_, data_len);

    pkt_ptr->buffer_ptr_->consume_data(-adts_len);
    uint8_t* p = (uint8_t*)pkt_ptr->buffer_ptr_->data();
    memcpy(p, adts_data, adts_len);

    WritePes(pkt_ptr);

    return 0;
}

int TsMux::HandleAudioOpus(MediaPkt::Ptr pkt_ptr) { 
    // // LOG_HEX((uint8_t*)pkt_ptr->buffer_ptr_->data(), pkt_ptr->buffer_ptr_->data_len()  , "handle_opus:");
    // _writeBuf(g_filenameOut_tsMux_handle_audio_opus, (uint8_t*)pkt_ptr->data() , pkt_ptr->buffer_ptr_->data_len());
    return WritePes(pkt_ptr); }

#if 0 //1 新版本的组装

#else
/*
PMT:
table_id 8 
section_syntax_indicator 1 
'0' 1 
reserved 2
section_length 12
program_number 16
reserved 2
version_number 5
current_next_indicator 1
section_number 8
last_section_number 8
reserved 3
PCR_PID 13
reserved 4
program_info_length 12
for (i = 0; i < N; i++) {
    descriptor() 
}
for (i = 0; i < N1; i++) { 
    stream_type 8
    reserved 3
    elementary_PID 13
    reserved 4
    ES_info_length 12
    for (i = 0; i < N2; i++) {
        descriptor() 
    }
}
CRC_32 32
*/
int TsMux::GeneratePmt() {
    uint8_t *data = pmt_data_ + 5;
    uint8_t *p = data;

    p[0] = PAT_TID_PMS;
    p++; //1

    // skip section_length
    p += 2; //3
    // program_number
    write_2bytes(p, pmt_pn); //0x00 01
    p += 2;                             //5

    // reserved '11'
    // version_number 'xxxxx'
    // current_next_indicator '1'
    *p++ = (uint8_t)(0xC1 | (pmt_ver_ << 1)); //6

    // section_number/last_section_number
    *p++ = 0x00; //7
    *p++ = 0x00; //8

    // reserved '111'
    // PCR_PID 13-bits 0x1FFF
    write_2bytes(p, (uint16_t)(0xE000 | pcr_id_));
    p += 2; //10

    //assert(pmt->pminfo_len < 0x400);
    write_2bytes(p, (uint16_t)(0xF000 | pminfo_len_));
    p += 2; //12

    //TODO: set pminfo, there is no pm infor usually.

    //video
    if (has_video_) {
        switch (video_codec_type_) {
        case MEDIA_CODEC_H264: {
            video_stream_type_ = STREAM_TYPE_VIDEO_H264;
            break;
        }
        case MEDIA_CODEC_H265: {
            video_stream_type_ = STREAM_TYPE_VIDEO_HEVC;
            break;
        }
        case MEDIA_CODEC_VP8:
        case MEDIA_CODEC_VP9: {
            video_stream_type_ = STREAM_TYPE_PRIVATE_DATA;
            break;
        }
        default: {
            video_stream_type_ = STREAM_TYPE_PRIVATE_DATA;
        }
        }

        // stream_type
        *p++ = video_stream_type_;

        // reserved '111'
        // elementary_PID 13-bits
        write_2bytes(p, 0xE000 | video_pid_);
        p += 2;

        // reserved '1111'
        // ES_info_length 12-bits
        uint8_t *es_info_length_p = p;
        p += 2;

        if (video_codec_type_ == MEDIA_CODEC_VP8) {
            *p++ = 0x05; /* MPEG-2 registration descriptor*/
            *p++ = 4;
            *p++ = 'V';
            *p++ = 'p';
            *p++ = '8';
            *p++ = '0';

            *p++ = 0x7f; /* DVB extension descriptor */
            *p++ = 2;
            *p++ = 0x80;
            *p++ = 2; // channels == 2
        }
        else if (video_codec_type_ == MEDIA_CODEC_VP9) {
            *p++ = 0x05; /* MPEG-2 registration descriptor*/
            *p++ = 4;
            *p++ = 'V';
            *p++ = 'p';
            *p++ = '9';
            *p++ = '0';

            *p++ = 0x7f; /* DVB extension descriptor */
            *p++ = 2;
            *p++ = 0x80;
            *p++ = 2; // channels == 2
        }
        // reserved '1111'
        // ES_info_length 12-bits
        int val = 0xf000 | (p - es_info_length_p - 2);
        es_info_length_p[0] = val >> 8;
        es_info_length_p[1] = val;
    }

    //audio
    if (has_audio_) {
        switch (audio_codec_type_) {
        case MEDIA_CODEC_AAC: {
            audio_stream_type_ = STREAM_TYPE_AUDIO_AAC;
            break;
        }
        case MEDIA_CODEC_OPUS: {
            audio_stream_type_ = STREAM_TYPE_PRIVATE_DATA;
            break;
        }
        default: {
            audio_stream_type_ = STREAM_TYPE_PRIVATE_DATA;
        }
        }

        // stream_type
        *p++ = audio_stream_type_;

        // reserved '111'
        // elementary_PID 13-bits
        write_2bytes(p, 0xE000 | audio_pid_);
        p += 2;

        // reserved '1111'
        // ES_info_length 12-bits
        uint8_t *es_info_length_p = p;
        p += 2;

        if (audio_codec_type_ == MEDIA_CODEC_OPUS) {
            *p++ = 0x05; /* MPEG-2 registration descriptor*/
            *p++ = 4;
            *p++ = 'O';
            *p++ = 'p';
            *p++ = 'u';
            *p++ = 's';

            *p++ = 0x7f; /* DVB extension descriptor */
            *p++ = 2;
            *p++ = 0x80;
            *p++ = 2; // channels == 2
        }
        // reserved '1111'
        // ES_info_length 12-bits
        int val = 0xf000 | (p - es_info_length_p - 2);
        es_info_length_p[0] = val >> 8;
        es_info_length_p[1] = val;
    }

    uint16_t len = (uint16_t)(p + 4 - (data + 3)); // 4 bytes crc32

    /*
    section_syntax_indicator 1 
    '0' 1 
    reserved 2
    section_length 12
    */
    //update section_length...
    write_2bytes(data + 1, (uint16_t)(0xb000 | len));

    // crc32
    uint32_t crc = mpeg_crc32(0xffffffff, data, (uint32_t)(p - data));
    //put32(p, crc);
    p[3] = (crc >> 24) & 0xFF;
    p[2] = (crc >> 16) & 0xFF;
    p[1] = (crc >> 8) & 0xFF;
    p[0] = crc & 0xFF;
    p += 4;

    // LOG_HEX(pmt_data_, p - pmt_data_, "test___");

    memset(p, 0xff, TS_PACKET_SIZE - (p - pmt_data_));
    return (int)(p - pmt_data_);
}

#endif

int TsMux::WritePesHeader(int64_t data_size, bool is_video, int64_t dts,
                              int64_t pts) {
    uint8_t *p = pes_header_;
    uint8_t pts_pts_flag = 0x80; //default enable pts
    uint8_t ptsdts_header_len = 5;
    int64_t pes_packet_length = 0;


    int idx=0;
    p[idx++] = 0x0;
    p[idx++] = 0x0;
    p[idx++] = 0x1;
    //3

    if (is_video) { p[idx++] = PES_SID_VIDEO + video_sid_; }
    else { p[idx++] = PES_SID_AUDIO + audio_sid_; }
    //4

    if (is_video && (dts != pts)) {
        pts_pts_flag |= 0x40;
        ptsdts_header_len += 5;
    }
    ptsdts_header_len=0xa;

    if( !is_video ){
        ptsdts_header_len=5;
        LOG_I("================ pts_pts_flag=%x", pts_pts_flag);
    }

    pes_packet_length = data_size + ptsdts_header_len + 3;

    LOG_I("pes_packet_length=%d,%d,%d,is_video=%d,dts=%d,%d"
        , pes_packet_length, data_size, ptsdts_header_len,
         is_video, dts,  pts );

    if (pes_packet_length > 0xffff) { pes_packet_length = 0; }
    p[idx++] = (uint8_t)(pes_packet_length >> 8) & 0xff;
    //5
    p[idx++] = pes_packet_length & 0xff;
    //6

    if(is_video ){
        p[4]=0;
        p[5]=0;   
    }

    // if(g_muxTsCntNum==12){
    //     ptsdts_header_len=0x5;
    // }

    switch (m_cur_pkt_cnt) {
        case 12:
        case 33:
            ptsdts_header_len=0x5;
        break;
        default:
        break;
    }

    // '10'
    // PES_scrambling_control '00'
    // PES_priority '0'
    // data_alignment_indicator '0'
    // copyright '0'
    // original_or_copy '0'
    p[idx++] = 0x80;
    //7

    // PTS_DTS_flags:             2bits
    // ESCR_flag:                 1bit
    // ES_rate_flag:              1bit
    // DSM_trick_mode_flag:       1bit
    // additional_copy_info_flag: 1bit
    // PES_CRC_flag:              1bit
    // PES_extension_flag:        1bit
    p[idx++] = pts_pts_flag;
    //8
    p[idx++] = ptsdts_header_len;
    //9

    if(35 == m_cur_pkt_cnt ){
        LOG_HEX(p, idx, "ptsdts_header_len=====");
    }

    WriteTs(p+idx, pts_pts_flag >> 6, pts);
    idx+= 5;
    //14
    if (is_video && (pts != dts)) {
        WriteTs(p+idx, 0x01, dts);
        idx += 5;
        //21
    }

    pes_header_size_ = idx;

    // if (1) {
    //     LOG_I("ps_hdr_test========:pts_pts_flag=%d, ptsdts_header_len=%d",
    //           pts_pts_flag, ptsdts_header_len);
    //     LOG_HEX(pes_header_, pes_header_size_, "ps_hdr_test=======");
    // }


    if( 35 == m_cur_pkt_cnt ){
        LOG_HEX(pes_header_, pes_header_size_, "AAAAAAAAAAAAAAAAAAAAA");
    }

    return pes_header_size_;
}

int TsMux::WritePcr(uint8_t *data, int64_t pcr) {
    uint8_t *p = data;

    *p++ = (uint8_t)(pcr >> 25);
    *p++ = (uint8_t)((pcr >> 17) & 0xff);
    *p++ = (uint8_t)((pcr >> 9) & 0xff);
    *p++ = (uint8_t)((pcr >> 1) & 0xff);
    *p++ = (uint8_t)(((pcr & 0x1) << 7) | 0x7e);
    *p++ = 0x00;
    return 0;
}

int TsMux::WriteTs(uint8_t *data, uint8_t flag, int64_t ts) {
    uint32_t val = 0;
    uint8_t *p = data;
    int idx=0;
    if (ts > 0x1ffffffff) { ts -= 0x1ffffffff; }

    val = (uint32_t)(flag << 4) | (((uint32_t)(ts >> 30) & 0x07) << 1) | 1;

    p[idx++] = (uint8_t)(val);

    val = ((uint32_t(ts >> 15) & 0x7fff) << 1) | 1;
    p[idx++] = (uint8_t)(val >> 8);

    p[idx++] = (uint8_t)(val);

    val = ((uint32_t)(ts & 0x7fff) << 1) | 1;
    p[idx++] = (uint8_t)(val >> 8);

    p[idx++] = (uint8_t)(val);
    // LOG_I("XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX==============================%x,%x", (uint8_t)(val), ts );
    return 0;
}

int TsMux::AdaptationBufInit(uint8_t *data, uint8_t data_size, uint8_t remain_bytes) {
    data[0] = remain_bytes - 1;
    if (remain_bytes != 1) {
        data[1] = 0x00;
        for (int i = 2; i < data_size; i++) { data[i] = 0xff; }
    }
    return 0;
}

/*
AdaptationField中的random_access_indicator
在MPEG传输流（Transport Stream, TS）的封装结构中，PES（Packetized Elementary Stream）包可以携带音视频数据或其他类型的数据。每个PES包都有一个可选的适应场（Adaptation Field），它提供了额外的信息，比如时间戳、版权信息等，帮助接收端更好地同步和处理数据。
random_access_indicator是PES包Adaptation Field中的一个标志位。它的主要作用是指示接收端当前的PES包是否可以作为一个新的解码起点，也就是说，是否可以从这个包开始解码而不必依赖于之前的数据包。这对于随机访问点（如I帧在视频编码中）特别重要，因为它们允许视频播放器或解码器在流媒体环境中跳到视频的任意部分开始播放，而无需从头开始解码整个视频流。
当random_access_indicator被设置时，接收端可以假设这个PES包以及之后的包构成了一个完整的、自包含的解码单元，不需要考虑之前的PES包。这在实时流媒体应用中非常重要，因为它支持快速通道切换、视频快进或快退等功能，提高了用户体验。
值得注意的是，random_access_indicator并不是所有类型的PES包都有的。它主要与那些能够独立解码的数据相关联，如视频中的I帧（关键帧）。在音频流中，也可能存在类似的标志，指示一个完整的解码周期的开始。
在实际的MPEG-2传输流规范中，random_access_indicator是Adaptation Field的一个标志，其具体位置和解释可能会随着标准的版本而略有不同，但核心概念保持一致。在处理TS流时，正确识别和使用这一标志对于实现高效和功能丰富的媒体播放系统至关重要。
*/ 


int TsMux::WritePes(MediaPkt::Ptr pkt_ptr) {

    auto get_continuity_counter = [&](bool _bVideo) -> int {
        int cnt = 0;
        if (_bVideo) {
            cnt = video_cc_;
            video_cc_++;
            if (video_cc_ > 0xf) { video_cc_ = 0; }
        }
        else {
            cnt = audio_cc_;
            audio_cc_++;
            if (audio_cc_ > 0xf) { audio_cc_ = 0; }
        }
        return cnt;
    };

    // 信息整理
    video_pid_ = 0x100;
    audio_pid_ = 0x101;
    int64_t dts = pkt_ptr->m_shadow_dts;
    int64_t pts = pkt_ptr->m_shadow_pts;
    uint8_t *data = (uint8_t *)pkt_ptr->buffer_ptr_->data();
    int64_t data_size = pkt_ptr->buffer_ptr_->data_len();

    bool is_video = (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE);

    // LOG_HEX_I(data, data_size , "1231123=========");
    // LOG_I("mux m_shadow_dts=%d,%d", pkt_ptr->m_shadow_dts, pkt_ptr->m_shadow_pts);


    // 组装pes
    m_muxSsPrt.str("");

    TsPesHdr pesHdr;
    pesHdr.m_packet_start_code_prefix = 0x000001;
    if (is_video) { pesHdr.m_stream_id = PES_SID_VIDEO + video_sid_; }
    else {
        switch (getAudioCodec()) {
        case MEDIA_CODEC_OPUS: pesHdr.m_stream_id = PES_SID_PRIVATE_1 + audio_sid_; break;
        case MEDIA_CODEC_AAC: pesHdr.m_stream_id = PES_SID_AUDIO + audio_sid_; break;
        default: FATAL("unkown codec\n"); break;
        }
    }

    if (!is_video) {
        pesHdr.m_PES_packet_length = data_size + 5 + 3;
        pesHdr.m_PTS_DTS_flags = 2;             // PTS only
        pesHdr.m_PES_header_data_length = 5;
    }
    else {
        pesHdr.m_PES_packet_length = 0;
        pesHdr.m_PTS_DTS_flags = 2;             // PTS only
        pesHdr.m_PES_header_data_length = 5;
        if (dts != pts) {
            pesHdr.m_PTS_DTS_flags = 3;         // PTS + DTS
            pesHdr.m_PES_header_data_length = 5 + 5;
        }
    }
    if (pesHdr.m_PES_packet_length > 0xffff) { pesHdr.m_PES_packet_length = 0; }
    pesHdr.m_dts = dts;
    pesHdr.m_pts = pts;
    pes_header_size_ = pesHdr.genFrame(is_video, pes_header_);
    // LOG_I("mux_pes=%s", pesHdr.dump().c_str());

    // LOG_I("pes_header_size_=%d,%d", data_size, pes_header_size_ );
    m_muxSsPrt << "data_size="<< data_size<<",pes_header_size=" << pes_header_size_ << ",";
    int64_t packet_bytes_len = data_size + pes_header_size_;
    if(packet_bytes_len <=0){
        LOG_E("packet len err %d", packet_bytes_len);
        return -1;
    }

    uint8_t tmpLen = TS_PACKET_SIZE;
    int wBytes = 0;
    uint8_t data_len = 0;
    bool first = true;
    const int TS_DEF_DATALEN = 184;
    while (packet_bytes_len > 0) {
        uint8_t ts_packet[TS_PACKET_SIZE];
        int i = 0;
        // 1 头部 4字节
        TsHeader tsHdr;
        {
            tsHdr._transport_error_indicator=0;
            tsHdr._payload_unit_start_indicator=first?1:0;
            tsHdr._transport_priority=0;
            tsHdr._PID = is_video?video_pid_:audio_pid_;

            tsHdr._transport_scrambling_control = 0;
            tsHdr._adaptation_field_control= 1;
            tsHdr._continuity_counter= get_continuity_counter(is_video);
            tsHdr.genFrame(ts_packet);
            i+=4;
            m_muxSsPrt << "tsHdrOver_idx=" << i << ",";
        }

        // 2 AdaptationField
        int adaptation_len = 0;



        //frame data
        if (packet_bytes_len >= TS_DEF_DATALEN) {
            data_len = TS_DEF_DATALEN;
        }
        else {
            data_len = packet_bytes_len;
            if (adaptation_len <= 0) {
                uint8_t remain_bytes = TS_DEF_DATALEN - data_len;
                if (first) {
                    remain_bytes -= (i - 4);
                }
                tsHdr._adaptation_field_control = 3;
                tsHdr.genFrame(ts_packet);
                
                m_adaptation_field_buf[0] = remain_bytes - 1;
                if (remain_bytes > 1) {
                    m_adaptation_field_buf[1] = 0x00;
                    for (int a = 2; a < remain_bytes; a++) {
                        m_adaptation_field_buf[a] = 0xff;
                    }
                }
                memcpy(ts_packet + i, m_adaptation_field_buf, remain_bytes);
                i += remain_bytes;
            }
        }

        if (first && (i < TS_PACKET_SIZE)) {
            tmpLen = TS_PACKET_SIZE - i;
            if (pes_header_size_ <= tmpLen) { tmpLen = pes_header_size_; }
            memcpy(ts_packet + i, pes_header_, tmpLen);

            packet_bytes_len -= tmpLen;
            i += tmpLen;
            data_len -= tmpLen;
            m_muxSsPrt << "first_cur_idx=" << i << ",";
        }

        if (i < TS_PACKET_SIZE) {
            tmpLen = TS_PACKET_SIZE - i;
            if (tmpLen <= data_len) { data_len = tmpLen; }
            memcpy(ts_packet + i, data + wBytes, data_len);
            wBytes += data_len;
            packet_bytes_len -= data_len;
        }

        // LOG_I("ts_out_WritePes,tsCnt=%d,%d,wBytes=%d,avt=%d,pid=%d,packet_bytes_len=%d,mediaLen=0x%x,%d,i=%d"
        //     ,  m_cur_pkt_cnt, data_size, wBytes, pkt_ptr->av_type_, tsHdr._PID, packet_bytes_len
        //     , pkt_ptr->buffer_ptr_->data_len(), pkt_ptr->buffer_ptr_->data_len(), i );

        TsOutput(pkt_ptr, ts_packet);
        first = false;
    }
    return 0;
}

void TsMux::do_pkt_out(MediaPkt::Ptr pkt_ptr, uint8_t* data){
        if (m_pkt_out_cbk) {
            TsHeader tsHdr;
            tsHdr.parse(data);
            char tmpBuf[1024]={0};
            m_cur_pkt_cnt++;
            snprintf(tmpBuf, sizeof(tmpBuf),"ts_hdr=cnt=%d %s\n", m_cur_pkt_cnt, tsHdr.dump().c_str());
            writeDbgBuf("log_ts_2ts_dbg.log", data, (size_t)TS_PACKET_SIZE, tmpBuf);

            {
                MediaPkt::Ptr ts_pkt_ptr = std::make_shared<MediaPkt>(256);
                if (pkt_ptr.get() != nullptr) { ts_pkt_ptr->copy_properties(pkt_ptr); }

                ts_pkt_ptr->fmt_type_ = MEDIA_FORMAT_MPEGTS;
                ts_pkt_ptr->buffer_ptr_->append_data((char *)data, (size_t)TS_PACKET_SIZE);
                m_pkt_out_cbk(ts_pkt_ptr);
            }
        }
        else { LOG_I("ts_out:sink null"); }
}

void TsMux::TsOutput(MediaPkt::Ptr pkt_ptr, uint8_t *data) {
    do_pkt_out(pkt_ptr, data);
}

void makeBufLogDat(std::stringstream& ss, const uint8_t* _buf, int _len, std::string _desc){
    ss << _desc;
    for (int i=0; i<_len; i++) {

        if((i)%32==0 && i!=0){
           ss << "\n"; 
        }

        char tmpBuf[8]={0};
        snprintf(tmpBuf, sizeof(tmpBuf), "0x%02x,", _buf[i]);
        ss << tmpBuf;
    }
    ss << "\n";
}

void writeDbgBuf(const std::string& _filename, const uint8_t* _buf, int _len, std::string _desc){
    // std::stringstream ss;
    // ss << _desc;
    // makeBufLogDat(ss, _buf, _len, "");
    // Dvr::wr_by_rm_first(DVR_MAKE_FILE_NAME(_filename), (uint8_t*)ss.str().c_str(), ss.str().size() );
}



} // namespace nsFormat
}

#endif