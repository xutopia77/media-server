#ifndef MEDIA_PACKET_HPP
#define MEDIA_PACKET_HPP
#include "MsTypedef.h"
#include "av.hpp"
#include "DataBuffer.hpp"
#include "timeex.hpp"
#include <cstdint>
#include <cstring>
#include <stdint.h>
#include <string>
#include <memory>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <vector>

namespace nsMedia {
class MediaPkt
{
public:
    using Ptr = std::shared_ptr<MediaPkt>;
    MediaPkt() { buffer_ptr_ = std::make_shared<DataBuffer>();
        // LOG_I("media pkt alloc %p", buffer_ptr_.get() );
     }
    MediaPkt(size_t len) { buffer_ptr_ = std::make_shared<DataBuffer>(len); 
        // LOG_I("media pkt alloc %p", buffer_ptr_.get() );
    }
    ~MediaPkt() {
        //LOG_I("media pkt free %p", buffer_ptr_.get() );
        buffer_ptr_ = nullptr;
    }
    std::shared_ptr<MediaPkt> copy() {
        std::shared_ptr<MediaPkt> pkt_ptr = std::make_shared<MediaPkt>(this->buffer_ptr_->data_len() + 1024);
        pkt_ptr->copy_properties(*this);
        pkt_ptr->buffer_ptr_->append_data(this->buffer_ptr_->data(), this->buffer_ptr_->data_len());
        return pkt_ptr;
    }

    struct Properties{
        // 从包中解析出来的原始的dts和pts,目前只是在ts中使用
        int64_t m_shadow_dts = -1;
        int64_t m_shadow_pts = -1;
        // 在ps流中使用
        int flags=0;

        MEDIA_PKT_TYPE av_type_      = MEDIA_UNKOWN_TYPE;
        MEDIA_CODEC_TYPE codec_type_ = MEDIA_CODEC_UNKOWN;
        MEDIA_FORMAT_TYPE fmt_type_  = MEDIA_FORMAT_UNKOWN;
        int64_t dts_ = 0;// time ms
        int64_t pts_ = 0;// time ms
        bool is_key_frame_ = false;
        bool is_seq_hdr_   = false;
        uint32_t streamid_ = 0;
        uint8_t typeid_ = 0;
    };

    std::vector<uint8_t> dump_properties_buf(){
        if(0){
            std::vector<uint8_t> re_vec;
            uint8_t tmp_buf[512]={0};
            // Properties p(*this);
            Properties p;
            p.av_type_      = this->av_type_;
            p.codec_type_   = this->codec_type_;
            p.fmt_type_     = this->fmt_type_;
            p.dts_          = this->dts_;
            p.pts_          = this->pts_;
            p.is_key_frame_ = this->is_key_frame_;
            p.is_seq_hdr_   = this->is_seq_hdr_;//1
            p.streamid_     = this->streamid_;
            p.typeid_       = this->typeid_;
            p.m_shadow_dts  = this->m_shadow_dts;
            p.m_shadow_pts  = this->m_shadow_pts;

            memcpy(tmp_buf, &p, sizeof(Properties));
            uint8_t* ptr = tmp_buf;
            re_vec.insert(re_vec.end(), ptr, ptr+sizeof(Properties));
            return re_vec;
        }

        std::vector<uint8_t> re_vec;
        BufTuple buft;
        #define MAKE_ELE_TO_BUF_NUM(x)  \
            buft.ptr = (uint8_t*)&x; \
            buft.len = sizeof(x); \
            re_vec.insert(re_vec.end(), (uint8_t*)&buft.len, ((uint8_t*)&buft.len)+sizeof(buft.len));\
            re_vec.insert(re_vec.end(), buft.ptr, buft.ptr+buft.len);

        #define MAKE_ELE_TO_BUF_STR(x)  \
            buft.ptr = (uint8_t*)x.c_str(); \
            buft.len = x.size(); \
            re_vec.insert(re_vec.end(), (uint8_t*)&buft.len, ((uint8_t*)&buft.len)+sizeof(buft.len));\
            re_vec.insert(re_vec.end(), buft.ptr, buft.ptr+buft.len);

        MAKE_ELE_TO_BUF_NUM(this->av_type_);
        MAKE_ELE_TO_BUF_NUM(this->codec_type_);
        MAKE_ELE_TO_BUF_NUM(this->fmt_type_);
        MAKE_ELE_TO_BUF_NUM(this->dts_);
        MAKE_ELE_TO_BUF_NUM(this->pts_);
        MAKE_ELE_TO_BUF_NUM(this->is_key_frame_);
        MAKE_ELE_TO_BUF_NUM(this->is_seq_hdr_);


        MAKE_ELE_TO_BUF_STR(this->key_);
        MAKE_ELE_TO_BUF_STR(this->vhost_);
        MAKE_ELE_TO_BUF_STR(this->app_);
        MAKE_ELE_TO_BUF_STR(this->streamname_);
        MAKE_ELE_TO_BUF_NUM(this->streamid_);
        MAKE_ELE_TO_BUF_NUM(this->typeid_);
        MAKE_ELE_TO_BUF_NUM(this->m_shadow_dts);
        MAKE_ELE_TO_BUF_NUM(this->m_shadow_pts);
        return re_vec;
    }

    void get_properties_buf(const uint8_t* _buf){
        if(0){
            Properties* p;
            p = (Properties*)_buf;

            this->av_type_      = p->av_type_      ;
            this->codec_type_   = p->codec_type_   ;
            this->fmt_type_     = p->fmt_type_     ;
            this->dts_          = p->dts_          ;
            this->pts_          = p->pts_          ;
            this->is_key_frame_ = p->is_key_frame_ ;
            this->is_seq_hdr_   = p->is_seq_hdr_   ;
            this->streamid_     = p->streamid_     ;
            this->typeid_       = p->typeid_       ;
            this->m_shadow_dts  = p->m_shadow_dts  ;
            this->m_shadow_pts  = p->m_shadow_pts  ;
            return;            
        }
        uint8_t* ptr = (uint8_t*)_buf;
        BufTuple buft;

        #define MAKE_ELE_NUM_FROM_BUF(x) {\
        buft.len = *(decltype(buft.len)*)ptr;\
        ptr += sizeof(buft.len);\
        auto xx = x;\
        x = *(decltype(xx)*)ptr; \
        ptr += buft.len;}

        #define MAKE_ELE_STR_FROM_BUF(x) {\
        buft.len = *(decltype(buft.len)*)ptr;\
        ptr += sizeof(buft.len);\
        x = (char*)ptr; \
        ptr += buft.len;}

        MAKE_ELE_NUM_FROM_BUF(this->av_type_);
        MAKE_ELE_NUM_FROM_BUF(this->codec_type_);
        MAKE_ELE_NUM_FROM_BUF(this->fmt_type_);
        MAKE_ELE_NUM_FROM_BUF(this->dts_);
        MAKE_ELE_NUM_FROM_BUF(this->pts_);
        MAKE_ELE_NUM_FROM_BUF(this->is_key_frame_);
        MAKE_ELE_NUM_FROM_BUF(this->is_seq_hdr_);

        MAKE_ELE_STR_FROM_BUF(this->key_);
        MAKE_ELE_STR_FROM_BUF(this->vhost_);
        MAKE_ELE_STR_FROM_BUF(this->app_);
        MAKE_ELE_STR_FROM_BUF(this->streamname_);

        MAKE_ELE_NUM_FROM_BUF(this->streamid_);
        MAKE_ELE_NUM_FROM_BUF(this->typeid_);
        MAKE_ELE_NUM_FROM_BUF(this->m_shadow_dts);
        MAKE_ELE_NUM_FROM_BUF(this->m_shadow_pts);
    }

    void copy_properties(const MediaPkt& pkt) {
        this->av_type_      = pkt.av_type_;
        this->codec_type_   = pkt.codec_type_;
        this->fmt_type_     = pkt.fmt_type_;
        this->dts_          = pkt.dts_;
        this->pts_          = pkt.pts_;
        this->is_key_frame_ = pkt.is_key_frame_;
        this->is_seq_hdr_   = pkt.is_seq_hdr_;

        this->key_        = pkt.key_;
        this->vhost_      = pkt.vhost_;
        this->app_        = pkt.app_;
        this->streamname_ = pkt.streamname_;
        this->streamid_   = pkt.streamid_;
        this->typeid_     = pkt.typeid_;
        this->m_shadow_dts = pkt.m_shadow_dts;
        this->m_shadow_pts = pkt.m_shadow_pts;
    }

    void copy_properties(const std::shared_ptr<MediaPkt> pkt_ptr) {
        this->av_type_      = pkt_ptr->av_type_;
        this->codec_type_   = pkt_ptr->codec_type_;
        this->fmt_type_     = pkt_ptr->fmt_type_;
        this->dts_          = pkt_ptr->dts_;
        this->pts_          = pkt_ptr->pts_;
        this->is_key_frame_ = pkt_ptr->is_key_frame_;
        this->is_seq_hdr_   = pkt_ptr->is_seq_hdr_;

        this->key_        = pkt_ptr->key_;
        this->vhost_      = pkt_ptr->vhost_;
        this->app_        = pkt_ptr->app_;
        this->streamname_ = pkt_ptr->streamname_;
        this->streamid_   = pkt_ptr->streamid_;
        this->typeid_     = pkt_ptr->typeid_;
        this->m_shadow_dts = pkt_ptr->m_shadow_dts;
        this->m_shadow_pts = pkt_ptr->m_shadow_pts;
    }

    std::string dump() {
        // std::stringstream ss;
        // ss << "av type:" << avtype_tostring(av_type_) << ", codec type:" << codectype_tostring(codec_type_)
        //    << ", format type:" << formattype_tostring(fmt_type_) << ", dts:" << dts_ << ", pts:" << pts_
        //    << ", is key frame:" << is_key_frame_ << ", is seq frame:" << is_seq_hdr_
        //    << ", key:" << key_ << ", app:" << app_ << ", stream name:" << streamname_
        //    << ", data length:" << buffer_ptr_->data_len();
        // return ss.str();

        std::stringstream ss;
        ss << "t:";
        ss << avtype_tostring(av_type_);
        ss << ", codec:";
        ss << std::setw(4) << std::setfill(' ') << codectype_tostring(codec_type_);
        ss << ", fmt:";
        ss << formattype_tostring(fmt_type_);
        ss << ", dts:";
        ss << std::setw(5) << std::setfill(' ') << dts_;
        ss << ", pts:";
        ss << std::setw(5) << std::setfill(' ') << pts_;
        ss << "(" << time_con_stamp_2_str(pts_) <<")";
        ss << ", is key frame:";
        ss << is_key_frame_;
        ss << ", is seq frame:";
        ss << is_seq_hdr_;
        ss << ", key:" << key_;
        ss << ", app:" << app_;
        ss << ", stream name:" << streamname_;
        ss << ", len:" << buffer_ptr_->data_len();
        return ss.str();
    }

public:
    // 从包中解析出来的原始的dts和pts,目前只是在ts中使用
    int64_t m_shadow_dts = -1;
    int64_t m_shadow_pts = -1;
    // 在ps流中使用
    int flags=0;

    MEDIA_PKT_TYPE av_type_      = MEDIA_UNKOWN_TYPE;
    MEDIA_CODEC_TYPE codec_type_ = MEDIA_CODEC_UNKOWN;
    MEDIA_FORMAT_TYPE fmt_type_  = MEDIA_FORMAT_UNKOWN;
    int64_t dts_ = 0;// time ms
    int64_t pts_ = 0;// time ms
    bool is_key_frame_ = false;
    bool is_seq_hdr_   = false;
    std::shared_ptr<DataBuffer> buffer_ptr_;
    int append_data(const char* _buf, size_t _len){
        return buffer_ptr_->append_data(_buf, _len);
    }
    int append_data(const BufTuple _buf_tup){
        return buffer_ptr_->append_data((char*)_buf_tup.ptr, _buf_tup.len);
    }
    char* data(){
        return buffer_ptr_->data();
    }
    uint32_t data_len(){
        return buffer_ptr_->data_len();
    }
    BufTuple buf_tup(){
        BufTuple buf_tup;
        buf_tup.len = buffer_ptr_->data_len();
        buf_tup.ptr = (uint8_t*)buffer_ptr_->data();
        return buf_tup;
    }

//rtmp info:
public:
    std::string key_;//vhost(option)_appname_streamname
    std::string vhost_;
    // 用于房间名称 2001 
    std::string app_;
    // 用于用户id 16818
    std::string streamname_;
    uint32_t streamid_ = 0;
    uint8_t typeid_ = 0;
};

class AvWriterBase
{
public:
    virtual int write_packet(MediaPkt::Ptr) = 0;
    virtual std::string get_key() = 0;
    virtual std::string get_writerid() = 0;
    virtual void close_writer() = 0;
    virtual bool is_inited() = 0;
    virtual void set_init_flag(bool flag) = 0;
    // True for the rtc subscriber sink (RtcSinkWriter): lets StreamMgr keep
    // the per-stream rtc viewer counters updated on attach/detach without a
    // media-layer dependency on the webrtc writer type.
    virtual bool is_rtc_sink() { return false; }
};

// Callback interface for demux pipelines: implement output_packet() to
// receive the packets produced by a demuxer (mpegts/flv/ps).
class AvFormatCallback
{
public:
    virtual int output_packet(MediaPkt::Ptr _pkt) = 0;
};
}
#endif//MEDIA_PACKET_HPP