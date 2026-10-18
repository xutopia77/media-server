#ifndef FLV_PUB_HPP
#define FLV_PUB_HPP

#include <cstddef>
#include <cstdint>
#include <list>
#include <string>
#include <vector>
namespace nsMedia {
#define FLV_TAG_AUDIO 0x08
#define FLV_TAG_VIDEO 0x09
#define FLV_TAG_SCRIPT 0x12

#define FLV_VIDEO_KEY_FLAG   0x10
#define FLV_VIDEO_INTER_FLAG 0x20

#define FLV_VIDEO_AVC_SEQHDR 0x00
#define FLV_VIDEO_AVC_NALU   0x01

#define FLV_VIDEO_H264_CODEC 0x07
#define FLV_VIDEO_H265_CODEC 0x0c
#define FLV_VIDEO_AV1_CODEC  0x0d
#define FLV_VIDEO_VP8_CODEC  0x0e
#define FLV_VIDEO_VP9_CODEC  0x0f

#define FLV_AUDIO_OPUS_CODEC  0x90
#define FLV_AUDIO_AAC_CODEC   0xa0

/* offsets for packed values */
#define FLV_AUDIO_SAMPLESSIZE_OFFSET 1
#define FLV_AUDIO_SAMPLERATE_OFFSET  2
#define FLV_AUDIO_CODECID_OFFSET     4

enum {
    FLV_MONO   = 0,
    FLV_STEREO = 1,
};

enum {
    FLV_SAMPLESSIZE_8BIT  = 0,
    FLV_SAMPLESSIZE_16BIT = 1 << FLV_AUDIO_SAMPLESSIZE_OFFSET,
};

enum {
    FLV_SAMPLERATE_SPECIAL = 0, /**< signifies 5512Hz and 8000Hz in the case of NELLYMOSER */
    FLV_SAMPLERATE_11025HZ = 1 << FLV_AUDIO_SAMPLERATE_OFFSET,
    FLV_SAMPLERATE_22050HZ = 2 << FLV_AUDIO_SAMPLERATE_OFFSET,
    FLV_SAMPLERATE_44100HZ = 3 << FLV_AUDIO_SAMPLERATE_OFFSET,
};

/*
ASC flag：xxxx xyyy yzzz z000
x： aac type，类型2表示AAC-LC，5是SBR, 29是ps，5和29比较特殊ascflag的长度会变成4；
y:  sample rate, 采样率, 7表示22050采样率
z:  通道数，2是双通道
*/
inline void flv_audio_asc_decode(char* data, uint8_t& audio_type, uint8_t& sample_rate_index, uint8_t& channel) {
//2    b    9    2    0    8    0    0
//0010 1011 1001 0010 0000 1000 0000 0000
//aac type: 5
// samplerate index: 7
}


/*
header部分记录了flv的类型、版本等信息，是flv的开头，一般都差不多，占9bytes.

具体格式如下;
文件类型	3 bytes		"FLV";
版本		1 byte		一般为0x01;
流信息		1 byte		倒数第一位是1表示有视频，倒数第三位是1表示有音频，倒数第二、四位必须为0;
header长度	4 bytes		整个header的长度，一般为9；大于9表示下面还有扩展信息;
*/
struct FlvFileHeader{
	uint8_t type[3];
	uint8_t version;
	uint8_t stream_info;
	uint32_t size;
    std::string dump();
    bool parse(const uint8_t *_buf, size_t _len);
    bool b_has_video() { return ((stream_info & 0x01) == 0x01); }
    bool b_has_audio() { return ((stream_info & 0x04) == 0x04); }
};

/*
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
*/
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
    bool parse(const uint8_t *_buf, size_t _len);
};

/*
帧类型：
    1: keyframe (for AVC, a seekable frame)
    2: inter frame (for AVC, a non-seekable frame)
    3: disposable inter frame (H.263 only)
    4: generated keyframe (reserved for server use only)
    5: video info/command frame

编解码器标识：
    1: JPEG (currently unused)
    2: Sorenson H.263
    3: Screen video
    4: On2 VP6
    5: On2 VP6 with alpha channel
    6: Screen video version 2
    7: AVC

AVC帧类型：
    0 = AVC sequence header
    1 = AVC NALU
    2 = AVC end of sequence (lower level NALU sequence ender is not required or supported)


PTS 与 DTS 的时间偏移值，单位 ms，记作 CTS。参考 "ISO 14496-12, 8.15.3"

*/

// 5 byte
struct FlvTagH264Hdr{
    //
    uint8_t codec;//4bit
    uint8_t frame_t;//4bit
    uint8_t avpacket;
    uint32_t cts;//24bit
    uint32_t len; //4 byte;
    std::string dump();
    bool parse(const uint8_t* _buf, size_t _len);
};


struct FlvAudioTagHdr{
	uint8_t codecid;	
	uint8_t rate;		
	uint8_t bits;		
	uint8_t channels;	
    bool b_seq_hdr=false;

	uint8_t multitrack;	/// enhanced rtmp v2, e.g. FLV_AUDIO_MULTI_TRACK_MANY_CODECS
	uint8_t channelorder; /// enhanced rtmp v2, valid on FLV_AUDIO_PACKET_TYPE_MULTICHANNEL_CONFIG
	uint32_t channelflags; /// enhanced rtmp v2, valid on FLV_AUDIO_PACKET_TYPE_MULTICHANNEL_CONFIG
	uint8_t channelmapping[8]; /// enhanced rtmp v2, valid on FLV_AUDIO_PACKET_TYPE_MULTICHANNEL_CONFIG

    bool parse(const uint8_t* _buf, size_t _len);
    std::string dump();
};


struct FlvAudioSpecificConfig{
    uint8_t profile; //5bits 0-NULL, 1-AAC Main, 2-AAC LC, 2-AAC SSR, 3-AAC LTP
	uint8_t sampling_frequency_index; //4bit 0-96000, 1-88200, 2-64000, 3-48000, 4-44100, 5-32000, 6-24000, 7-22050, 8-16000, 9-12000, 10-11025, 11-8000, 12-7350, 13/14-reserved, 15-frequency is written explictly
	uint8_t channel_configuration; //4bit 0-AOT, 1-1channel,front-center, 2-2channels, front-left/right, 3-3channels: front center/left/right, 4-4channels: front-center/left/right, back-center, 5-5channels: front center/left/right, back-left/right, 6-6channels: front center/left/right, back left/right LFE-channel, 7-8channels
    std::string dump();
    bool parse(const uint8_t* _buf, size_t _len);
    int gen(uint8_t* _buf, size_t _buf_len);
};

struct AVCDecoderConfigurationRecord{

	uint8_t version = 1; // 1-only
	uint8_t profile;
	uint8_t compatibility; // constraint_set[0-5]_flag
	uint8_t level;
	uint8_t nalu=4; // NALUnitLength = (lengthSizeMinusOne + 1), default 4(0x03+1)

	uint8_t nb_sps;
	uint8_t nb_pps;

    std::list<std::vector<uint8_t>> sps_lst;
    std::list<std::vector<uint8_t>> pps_lst;
	// extension
	uint8_t chroma_format_idc=0;
	uint8_t bit_depth_luma_minus8=0;
	uint8_t bit_depth_chroma_minus8=0;

    bool parse(const uint8_t* _buf, size_t _len);
    int gen(uint8_t* _buf, size_t _buf_len);
    std::string dump();
};
}
#endif