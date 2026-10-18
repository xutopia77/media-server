#include "FlvPub.hpp"
#ifndef _USE_CUSTOM_FLV_

#ifndef FLV_DEMUXER_HPP
#define FLV_DEMUXER_HPP
#include "DataBuffer.hpp"
#include "MediaPkt.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include "flv-parser.h"

/************************************************************************************************************
header部分记录了flv的类型、版本等信息，是flv的开头，一般都差不多，占9bytes.

具体格式如下;
文件类型	3 bytes		"FLV";
版本		1 byte		一般为0x01;
流信息		1 byte		倒数第一位是1表示有视频，倒数第三位是1表示有音频，倒数第二、四位必须为0;
header长度	4 bytes		整个header的长度，一般为9；大于9表示下面还有扩展信息;
************************************************************************************************************/
struct FlvFileHeader{
	uint8_t type[3];
	uint8_t version;
	uint8_t stream_info;
	uint8_t hdr_size[4];
    std::string dump();
};


/************************************************************************************************************
每个Tag由也是由两部分组成的：Tag Header和Tag Data;
Tag Header里存放的是当前Tag的类型、数据区（Tag Data）长度等信息;
具体如下;

名称			长度					介绍;
Tag类型			1 bytes					8：音频 \ 9：视频 \ 18：脚本 \  其他：保留;
数据区长度		3 bytes					在数据区的长度;
时间戳			3 bytes					整数，单位是毫秒 对于脚本型的tag总是0;
时间戳扩展		1 bytes					将时间戳扩展为4bytes,代表高8位 很少用到;
StreamsID		3 bytes					总是0;
数据区(data)	由数据区长度决定		数据实体;
************************************************************************************************************/
struct FlvTagHdr{
    struct{
        uint8_t pre_tag_size [4];
        uint8_t type = 0;
        uint8_t size[3]={0};
        uint8_t timestamp[3]={0};
        uint8_t time_extend=0;
        uint8_t streams_id[3]={0};
    }byte;

    uint32_t pre_tag_size;
    uint8_t type = 0;
    uint32_t size = 0;
    uint32_t timestamp = 0;
    uint8_t time_extend=0;
    uint32_t streams_id = 0;

    std::string dump();
};

class FlvDemuxer {
public:
    using Ptr = std::shared_ptr<FlvDemuxer>;
    std::function<void(MediaPkt::Ptr _pkt)> m_media_cbk;
    std::function<void(std::string _type, std::string _content)> m_report_cbk;
    void handle_input(const char *_buf, size_t _len);
    // bool has_video() { return has_video_; }
    // bool has_audio() { return has_audio_; }

public:
    FlvFileHeader m_file_hdr;
    FlvTagHdr m_cur_tag_hdr;
    FlvDemuxer(){};
    ~FlvDemuxer(){};
private:
    std::shared_ptr<flv_parser_t> m_parse;

    int handle_packet();
    void do_out_pkt(MediaPkt::Ptr& _pkt);
    static int on_media_pkt(void* param, int codec, const void* data, size_t bytes, uint32_t pts, uint32_t dts, int flags);
    void on_media_pkt(int codec, const void* data, size_t bytes, uint32_t pts, uint32_t dts, int flags);

    // DataBuffer m_buffer;
    // std::string key_;
    // bool has_video_ = false;
    // bool has_audio_ = false;

    // bool flv_header_ready_ = false;
    // bool tag_header_ready_ = false;

    // uint8_t tag_type_ = 0;
    // uint32_t tag_data_size_ = 0;
    // uint32_t tag_timestamp_ = 0;
};





#endif


#else

#ifndef FLV_DEMUXER_HPP
#define FLV_DEMUXER_HPP
#include "DataBuffer.hpp"
#include "MediaPkt.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
namespace nsMedia {
#define FLV_RET_NEED_MORE    1

#define FLV_HEADER_LEN     9
#define FLV_TAG_PRE_SIZE   4
#define FLV_TAG_HEADER_LEN 11



class FlvDemuxer {
public:
    using Ptr = std::shared_ptr<FlvDemuxer>;
    std::function<void(MediaPkt::Ptr _pkt)> m_media_cbk;
    std::function<void(std::string _type, std::string _content)> m_report_cbk;
    void handle_input(const char *_buf, size_t _len);
    bool has_video() { return has_video_; }
    bool has_audio() { return has_audio_; }

public:
    FlvFileHeader m_file_hdr;
    FlvTagHdr m_cur_tag_hdr;
    FlvDemuxer(){};
    ~FlvDemuxer(){};
private:
    int handle_packet();
    void do_out_pkt(MediaPkt::Ptr& _pkt);

    DataBuffer m_buffer;
    std::string key_;
    bool has_video_ = false;
    bool has_audio_ = false;

    bool flv_header_ready_ = false;
    bool tag_header_ready_ = false;

    // uint8_t tag_type_ = 0;
    // uint32_t tag_data_size_ = 0;
    // uint32_t tag_timestamp_ = 0;
};

class FlvPktDemuxer {
private:
    uint8_t aac_type_ = 0; //不用外部设置，根据传入的包自动获取
    int sample_rate_ = 0;  //不用外部设置，根据传入的包自动获取
    uint8_t channel_ = 0;  //不用外部设置，根据传入的包自动获取

    std::vector<uint8_t> m_sps;
    std::vector<uint8_t> m_pps;
    std::vector<uint8_t> m_meta_data;
    std::vector<uint8_t> m_audio_hdr;

public:
    using Ptr = std::shared_ptr<FlvPktDemuxer>;
    std::list<MediaPkt::Ptr> m_pkt_lst;
    bool handle_flv_pkt(MediaPkt::Ptr _pkt);
};
}

#endif //FLV_DEMUXER_HPP

#endif