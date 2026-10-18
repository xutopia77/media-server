
// 自己写的ts解析，有问题

#include "H264Header.hpp"
#include "MediaPkt.hpp"
#include <cstddef>
#include <cstdint>
#include <fstream>
#ifdef _TS_USE_CUSTOM_

#include "TsDemux.h"
namespace nsMedia {
namespace nsFormat {

static std::string g_datoutTsDbgFilename=  "log_ts_demux_dbg.txt";
static std::string g_filenameOut_ts_opus=  "log_ts_demux_ts_opus.opus";

TsDemux::TsDemux() :
    _data_total(0), _last_pid(0), m_last_dts(0), m_last_pts(0) {
    init();
}

TsDemux::~TsDemux() {}


void TsDemux::handle_adaptation_field(AdaptationField *_field){

}

void TsDemux::ReportEvent(const std::string &type, const std::string &value) {
    if(m_report_cbk){
        m_report_cbk("ts_demux", type, value);
    }
}

void TsDemux::handle_data(const char* _buf, size_t _len) {
    Decode(_buf, _len);
}

static uint64_t g_test_last_pts=0;
static uint64_t g_test_last_dts=0;

int TsDemux::DecodeUnit(unsigned char *data_p) {

    int pos = 0;
    int npos = 0;
    TsHeader ts_header_info;
    ts_header_info.parse(data_p);
    pos = 4; //4
    npos = pos;

    m_cur_pkt_cnt++;
    char tmpBuf[1024]={0};
    char tmp_buf[1024]={0};
    snprintf(tmpBuf, sizeof(tmpBuf),"ts_hdr=cnt=%d %s\n", m_cur_pkt_cnt, ts_header_info.dump().c_str());
    // LOG_I("demux cnt=%d hdr=%s", m_cur_pkt_cnt, ts_header_info.dump().c_str());
    if(ts_header_info._PID == 0){
        // LOG_I("last_dts_pts=%llu,%llu, %lld,%lld", mVideoLastdts,mVideoLastpts,
        //     (int64_t)( mVideoLastdts-g_test_last_dts), (int64_t)(mVideoLastpts-g_test_last_pts) );
        g_test_last_dts = mVideoLastdts;
        g_test_last_pts = mVideoLastpts;
    }
    std::stringstream parsePrt;
    parsePrt << "ts_demux_cnt=" << m_cur_pkt_cnt << ",";
    parsePrt << "pid="<<ts_header_info._PID << ",";
    writeDbgBuf(g_datoutTsDbgFilename, data_p, 188, tmpBuf );

    {
        MediaPkt::Ptr mediaTsPtr = std::make_shared<MediaPkt>();
        mediaTsPtr->append_data((char*)data_p, 188);
        mediaTsPtr->av_type_ = MEDIA_METADATA_TYPE;
        Output(mediaTsPtr);
    }

    // AdaptationField *field_p = &(ts_header_info._adaptation_field_info);
    // adaptation field
    // 0x01 No AdaptationField, payload only
    // 0x02 Adaptation_field only, no payload
    // 0x03 Adaptation_field followed by payload
    if (ts_header_info._adaptation_field_control == 2
        || ts_header_info._adaptation_field_control == 3) {

        parsePrt << "satrt_parse_adf_idx=" << pos << ",";
        AdaptationField *field_p = &(ts_header_info._adaptation_field_info);
        int reIdx = field_p->parse(&data_p[pos]);
        npos += reIdx;
        pos = npos;
        // LOG_I("demux AdaptationField dump=%s", field_p->dump().c_str() );
        // {
        //     snprintf(tmp_buf, sizeof(tmp_buf), "adaptation_field[%d~%d]", npos-reIdx, reIdx);
        //     LOG_HEX_D(&data_p[pos-reIdx], reIdx, tmp_buf);
        // }


        // if (field_p->_adaptation_field_length == 1 && field_p->_random_access_indicator == 1) {
        //     LOG_I("0140=+: case %d:", m_cur_pkt_cnt);
        // }

        static uint64_t last_program_clock_reference_base = 0;
        if(last_program_clock_reference_base !=  field_p->_program_clock_reference_base  ){
        // LOG_I("pkt cnt=%d: pid=%d,cur program_clock_reference_base = %d sub = %d"
        //     , m_cur_pkt_cnt , 
        //     ts_header_info._PID,
        //     field_p->_program_clock_reference_base
        //     , field_p->_program_clock_reference_base - last_program_clock_reference_base );
            last_program_clock_reference_base =  field_p->_program_clock_reference_base ;
        }
    }

    if (ts_header_info._adaptation_field_control == 1
        || ts_header_info._adaptation_field_control == 3) {
        // data_byte with placeholder
        // payload parser
        if (ts_header_info._PID == 0x00) {

            if (ts_header_info._payload_unit_start_indicator) { pos++; }
            int32_t reIdx = _pat.parse(&data_p[pos], npos);
            if (reIdx == -1) {
                ReportEvent("error", _pat.m_parseRe);
                LINE_LOG_E("%s", _pat.m_parseRe.c_str());
                return -1;
            }
            pos += reIdx;
            // LOG_I("pat_info=%s", _pat.dump().c_str() );
        } else if (ts_header_info._PID == 0x01) {
            // CAT // conditional access table
            LOG_I("pkt_is_conditional access table ignore");
        } else if (ts_header_info._PID == 0x02) {
            //TSDT  // transport stream description table
        } else if (ts_header_info._PID == 0x03) {
            //IPMP // IPMP control information table
            // 0x0004-0x000F Reserved
            // 0x0010-0x1FFE May be assigned as network_PID, Program_map_PID, elementary_PID, or for other purposes
        } else if (ts_header_info._PID == 0x11) {
            // SDT // https://en.wikipedia.org/wiki/Service_Description_Table / https://en.wikipedia.org/wiki/MPEG_transport_stream
        } else if (IsPmt(ts_header_info._PID)) {
            // LOG_I("parse pid=%d", ts_header_info._PID );
            parsePrt << "start_parse_pmt_idx=" << pos << ",";
            if (ts_header_info._payload_unit_start_indicator) pos++;

            int32_t reIdx = _pmt.parse(data_p+pos, npos);
            if(reIdx==-1){
                ReportEvent("error", _pmt.m_parseRe);
                LINE_LOG_E("%s", _pmt.m_parseRe.c_str());
                return -1;
            }
            // LOG_I("pmt_info=%s", _pmt.dump().c_str() );
            pos+=reIdx;
        } else if (ts_header_info._PID == 0x0042) {
            // USER
        } else if (ts_header_info._PID == 0x1FFF) {
            // Null packet
        } else { //pes packet or pure data packet
            // LOG_I("parse pid=%d,%d", ts_header_info._PID, ts_header_info._payload_unit_start_indicator );
            parsePrt << "start_parse_pkt_idx=" << npos << ",";
            bool isFound = false;
            for (size_t i = 0; i < _pmt._stream_pid_vec.size(); i++) {
                if (ts_header_info._PID == _pmt._stream_pid_vec[i]._elementary_PID) {
                    isFound = true;
                    if (ts_header_info._payload_unit_start_indicator) {
                        parsePrt << "payload_unit_start_indicator1,";
                        unsigned char *ret_data_p = nullptr;
                        size_t ret_size = 0;
                        uint64_t dts = 0;
                        uint64_t pts = 0;

                        //callback last media data in data buffer
                        OnCallback(_last_pid, m_last_dts, m_last_pts);

                        int ret = PesParse(data_p + npos, npos, &ret_data_p, ret_size, dts, pts,
                                           parsePrt);
                        if (ret > 188) {
                            char error_sz[128];
                            snprintf(error_sz, sizeof(error_sz), "pes length(%d) error", ret);
                            ReportEvent("error", error_sz);
                            LINE_LOG_E("pes length(%d) error", ret);
                            return -1;
                        }
                        {
                            snprintf(tmp_buf, sizeof(tmp_buf), "pes[%d,%d]",npos, ret);
                            // LOG_HEX_D(data_p + npos, ret, tmp_buf);
                        }
                        // LOG_I("pes_info=%s", )
                        parsePrt << "ret_size="<<ret_size<<",";
                        // if(ts_header_info._PID==257){LOG_HEX(ret_data_p, ret_size, "parse_aac:");}

                        m_last_pts = pts;
                        m_last_dts = (dts == 0) ? pts : dts;

                        if ((ret_data_p != nullptr) && (ret_size > 0)) {
                            InsertIntoDatabuf(ret_data_p, ret_size, ts_header_info._PID);
                        }
                    } else {
                        //fwrite(p, 1, 188-(npos+pos), pes_info[i].fd);
                        InsertIntoDatabuf(data_p + npos, 188 - npos, ts_header_info._PID);
                    }
                }
            }
            if(!isFound){
               LOG_W("unknown PID = %X ", ts_header_info._PID);
            }
        }
    }

    // LOG_I("%s", parsePrt.str().c_str() );
    return 0;
}

/**
 * @brief Decode ts data
 * 
 * @param _len data len, must be divided by 188
 * @return int 0 success, -1 error
 */
int TsDemux::Decode(const char* _buf, size_t _len) {
    int ret = -1;
    std::string path;
    // char* _buf = data_ptr->data();
    // size_t _len = data_ptr->data_len();

    if (!_buf || (_len < 188)
        || (_len % 188 != 0)) {
        char error_sz[128];
        snprintf(error_sz, sizeof(error_sz),
                 "mpegts len must be divided evenly by 188");
        ReportEvent("error", error_sz);
        LINE_LOG_E("input data error, data len:%d", _len);
        return -1;
    }

    unsigned int count = _len / 188;
    for (unsigned int index = 0; index < count; index++) {
        unsigned char *data = (uint8_t *)_buf + 188 * index;
        // todo why 0x47 continue
        if (data[0] != 0x47) { continue; }
        ret = DecodeUnit(data);
        if (ret < 0) { break; }
    }
    return ret;
}

void TsDemux::InsertIntoDatabuf(unsigned char *data_p, size_t data_size,
                                    unsigned short pid) {
    _last_pid = pid;
    _data_total += data_size;

    DATA_BUFFER_PTR data_ptr = std::make_shared<DataBuffer>();
    data_ptr->append_data((char *)data_p, data_size);
    _data_buffer_vec.push_back(data_ptr);
    return;
}

inline void String2Lower(std::string& data) {
    for (auto& c : data) {
        c = ::tolower(c);
    }
}

int TsDemux::GetMediaInfoByPid(uint16_t pid, MEDIA_PKT_TYPE &media_type,
                                   MEDIA_CODEC_TYPE &codec_type) {
    media_type = MEDIA_UNKOWN_TYPE;
    codec_type = MEDIA_CODEC_UNKOWN;

    auto iter = _pmt._pid2steamtype.find(pid);
    if (iter != _pmt._pid2steamtype.end()) {
        unsigned char stream_type = iter->second;

        GetMediaInfoByStreamtype(stream_type, media_type, codec_type);
        if ((media_type != MEDIA_UNKOWN_TYPE) && (codec_type != MEDIA_CODEC_UNKOWN)) {
            return 0;
        }
    }

    for (StreamPidInfo &info : _pmt._stream_pid_vec) {
        for (ES_INFO &es_info : info.es_info_vec) {
            std::string desc(es_info.desc_);

            String2Lower(desc);
            if ((info._elementary_PID == pid) && (desc == "opus")) {
                media_type = MEDIA_AUDIO_TYPE;
                codec_type = MEDIA_CODEC_OPUS;
            }
        }
    }
    return 0;
}








bool AnnexB2Nalus(uint8_t* data, size_t len, std::vector<std::shared_ptr<DataBuffer>>& nalus) {
    if (len < 4) {
        return false;
    }
    std::vector<size_t> pos_vec;
    uint8_t* p = data;

    while (p < data + len) {
        size_t left_len = data + len - p;

        if (left_len >= 4) {
            if (p[0] == 0 && p[1] == 0 && p[2] == 0 && p[3] == 1) {
                pos_vec.push_back((size_t)p);
                p += 4;
                continue;
            }
        }
        if (left_len >= 3) {
            if (p[0] == 0 && p[1] == 0 && p[2] == 1) {
                pos_vec.push_back((size_t)p);
                p += 3;
                continue;
            }
        }
        p++;
    }

    uint8_t* end_pos = data + len;
    for(size_t index = 0; index < pos_vec.size(); index++) {
        size_t current_pos = pos_vec[index];
        size_t nalu_len = 0;
        if ((index + 1) < pos_vec.size()) {
            nalu_len = pos_vec[index + 1] - pos_vec[index];
        } else {
            nalu_len = (size_t)end_pos - current_pos;
        }
        std::shared_ptr<DataBuffer> data_ptr = std::make_shared<DataBuffer>();
        data_ptr->append_data((char*)current_pos, nalu_len);
        nalus.push_back(data_ptr);
    }
    return true;
}

void TsDemux::OnCallback(unsigned short pid, uint64_t dts, uint64_t pts) {
    if ((_data_total <= 0) || (_data_buffer_vec.empty())) { return; }
    MEDIA_PKT_TYPE media_type = MEDIA_UNKOWN_TYPE;
    MEDIA_CODEC_TYPE codec_type = MEDIA_CODEC_UNKOWN;

    GetMediaInfoByPid(pid, media_type, codec_type);

    {
        std::stringstream ss;
        ss << avtype_tostring(media_type) << " codec=";
        ss << codectype_tostring(codec_type) << " pid=";
        ss << pid;
        // LOG_I("media_pid: %s", ss.str().c_str() );
    }

    auto pkt_ptr = std::make_shared<MediaPkt>();

    pkt_ptr->av_type_ = media_type;
    pkt_ptr->codec_type_ = codec_type;
    pkt_ptr->fmt_type_ = MEDIA_FORMAT_RAW;
    pkt_ptr->dts_ = dts / 90;
    pkt_ptr->pts_ = pts / 90;

    pkt_ptr->m_shadow_dts = dts;
    pkt_ptr->m_shadow_pts = pts;

    // LOG_I("demux m_shadow_dts=%d,%d", pkt_ptr->m_shadow_dts, pkt_ptr->m_shadow_pts);

    switch (media_type) {
    case MEDIA_VIDEO_TYPE:
        mVideoLastdts = dts;
        mVideoLastpts = pts;
        break;
    case MEDIA_AUDIO_TYPE:
        mAudioLastdts = dts;
        mAudioLastpts = pts;
        break;
    default: break;
    }

    for (size_t index = 0; index < _data_buffer_vec.size(); index++) {
        uint8_t *p = (uint8_t *)_data_buffer_vec[index]->data();
        int len = _data_buffer_vec[index]->data_len();
        if (len > 0) { pkt_ptr->buffer_ptr_->append_data((char *)p, len); }
    }
    _data_buffer_vec.clear();
    _data_total = 0;

    if (media_type == MEDIA_VIDEO_TYPE) {
        std::vector<std::shared_ptr<DataBuffer>> databuffers;
        bool ret = AnnexB2Nalus((uint8_t *)pkt_ptr->buffer_ptr_->data(),
                                pkt_ptr->buffer_ptr_->data_len(), databuffers);
        if (ret) {
            for (auto &DataBuffer : databuffers) {
                uint8_t *p = (uint8_t *)DataBuffer->data();
                int nalu_len = DataBuffer->data_len();
                int nalu_type_pos = -1;

                if (nalu_len < 5) { continue; }

                nalu_type_pos = GetNaluTypePos(p);

                if (H264_IS_AUD(p[nalu_type_pos])) { continue; }
                MediaPkt::Ptr output_ptr = std::make_shared<MediaPkt>();
                output_ptr->copy_properties(*(pkt_ptr.get()));
                output_ptr->buffer_ptr_->reset();

                output_ptr->is_seq_hdr_ =
                    H264_IS_SPS(p[nalu_type_pos]) || H264_IS_PPS(p[nalu_type_pos]);
                output_ptr->is_key_frame_ = H264_IS_KEYFRAME(p[nalu_type_pos]);

                output_ptr->buffer_ptr_->append_data((char *)p, nalu_len);
                Output(output_ptr);
            }
        }
        return;
    }

    if (media_type == MEDIA_AUDIO_TYPE) {
        if (codec_type == MEDIA_CODEC_OPUS) {
            {
                std::ofstream ofile(g_filenameOut_ts_opus, std::ios_base::app);
                if(!ofile.is_open()){
                    FATAL("open file err %s\n", g_filenameOut_ts_opus.c_str() );
                }
                ofile.write( (char*)pkt_ptr->data() , pkt_ptr->buffer_ptr_->data_len() );
                ofile.close();
            }

            // 1 不在这里分opus的包 0 在这里分开opus的包之后，再放出去
            #if 1
            Output(pkt_ptr);
            return;
            #else
            uint8_t *data = (uint8_t *)pkt_ptr->buffer_ptr_->data();
            int total = (int)pkt_ptr->buffer_ptr_->data_len();
            int64_t dts = pkt_ptr->dts_;
            std::vector<std::pair<uint8_t *, int>> data_vec;
            if (opus_dts_ < 0) { opus_dts_ = pkt_ptr->dts_; }

            //LogInfoData(nullptr, data, total, "opus raw data");
            bool ret = GetOpusFrameVector(data, total, data_vec);
            if (!ret) {
                LINE_LOG_E("GetOpusFrameVector error");
                return;
            }
            opus_count_++;
            for (size_t i = 0; i < data_vec.size(); i++) {
                uint8_t *data_p = data_vec[i].first;
                size_t len = data_vec[i].second;

                //LINE_LOG_I("opus data index:%lu, data_p:%p, len:%lu",
                //        i, data_p, len);

                LOG_HEX(data_p, len, "================opus");

                MediaPkt::Ptr new_pkt_ptr = std::make_shared<MediaPkt>();
                new_pkt_ptr->copy_properties(pkt_ptr);
                new_pkt_ptr->buffer_ptr_->Reset();
                new_pkt_ptr->buffer_ptr_->append_data((char *)data_p, len);
                new_pkt_ptr->dts_ = dts + 20 * i;
                new_pkt_ptr->pts_ = dts + 20 * i;
                opus_dts_ += 20;
                Output(new_pkt_ptr);
            }
            return;
            #endif
        }
        else if (codec_type == MEDIA_CODEC_AAC) {
        
        }
    }

    Output(pkt_ptr);
    return;
}

// void TsDemux::outTsPkt(MediaPkt::Ptr pkt_ptr) {

// }

void TsDemux::Output(MediaPkt::Ptr pkt_ptr) {
    // if (options_["re"] == "true") { waiter_.Wait(pkt_ptr); }

    // LOG_I("ts_demux_out_media_data:%s", pkt_ptr->Dump().c_str() );

    /*
    if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        LINE_LOG_I("audio packet len:%lu", pkt_ptr->buffer_ptr_->data_len());
        LogInfoData(nullptr, (uint8_t*)pkt_ptr->buffer_ptr_->data(),
                pkt_ptr->buffer_ptr_->data_len(),
                "media audio");
    }
    */

    if( m_pkt_out_cbk ){
        m_pkt_out_cbk(pkt_ptr);
    }
    // for (auto &sinker : sinkers_) { sinker.second->SourceData(pkt_ptr); }
}

bool TsDemux::IsPmt(unsigned short pid) {
    for (size_t index = 0; index < _pat._pid_vec.size(); index++) {
        if (_pat._pid_vec[index]._program_number != 0) {
            if (_pat._pid_vec[index]._pid == pid) { return true; }
        }
    }
    return false;
}

int TsDemux::PesParse(unsigned char *p, size_t npos, unsigned char **ret_pp,
                          size_t &ret_size, uint64_t &_dts, uint64_t &_pts, std::stringstream& _parsePrt) {
    TsPesHdr tsPesHdr;
    int32_t reIdx = tsPesHdr.parse(p, npos);
    if(reIdx>188){
        return reIdx;
    }
    *ret_pp = tsPesHdr.m_datPtr;
    ret_size = tsPesHdr.m_datLen;
    _pts = tsPesHdr.m_pts;
    _dts = tsPesHdr.m_dts;

    // LOG_HEX(tsPesHdr.m_datPtr, tsPesHdr.m_datLen, "================tsPesHdr.m_datLen");

    // LOG_HEX(p, 16, "ts_pes_hdr_____________________");
    // LOG_I("demux pes=%s", tsPesHdr.dump().c_str() );

    return reIdx;
}

bool TsDemux::init() {
    return true;
}







}

}

#endif
