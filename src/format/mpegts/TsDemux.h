// 自己写的ts解析，有问题

#ifndef _TSDEMUX_H
#define _TSDEMUX_H

#include "mpegts/TsPub.h"
#include <functional>
#include <memory>
namespace nsMedia {
namespace nsFormat {

#ifdef _TS_USE_CUSTOM_

class TsDemux {
public:
    using Ptr = std::shared_ptr<TsDemux>;
    uint32_t m_cur_pkt_cnt = 0;
    TsDemux();
    virtual ~TsDemux();
    // one decoded media pkt
    std::function<void(MediaPkt::Ptr _pkt)> m_pkt_out_cbk ;
    std::function<void(const std::string& _name, const std::string& _t, const std::string& _v)> m_report_cbk ;
    // data entry
    virtual void handle_data(const char* _buf, size_t _len);
public:
    bool init();
private:
    int Decode(const char* _buf, size_t _len);
    int DecodeUnit(unsigned char* data_p);
    bool IsPmt(unsigned short pmt_id);
    int PesParse(unsigned char* p, size_t npos, unsigned char** ret_pp, size_t& ret_size,
            uint64_t& dts, uint64_t& pts, std::stringstream& _parsePrt);
    void InsertIntoDatabuf(unsigned char* data_p, size_t data_size, unsigned short pid);
    void OnCallback(unsigned short pid, uint64_t dts, uint64_t pts);
    void ReportEvent(const std::string& type, const std::string& value);
    int GetMediaInfoByPid(uint16_t pid, MEDIA_PKT_TYPE& media_type, MEDIA_CODEC_TYPE& codec_type);
    void Output(MediaPkt::Ptr pkt_ptr);
    void handle_adaptation_field(AdaptationField *_field);
private:
    PatInfo _pat;
    PmtInfo _pmt;
    std::vector<DATA_BUFFER_PTR> _data_buffer_vec;
    size_t _data_total;
    unsigned short _last_pid;
    uint64_t m_last_dts=0;
    uint64_t m_last_pts=0;

    uint64_t mAudioLastdts=0;
    uint64_t mAudioLastpts=0;

    uint64_t mVideoLastdts=0;
    uint64_t mVideoLastpts=0;
private:
    // WaitBasedOnTimestamp waiter_;

private:
    int64_t opus_count_ = 0;
    int64_t opus_dts_ = -1;
};

}
}
#endif

#endif