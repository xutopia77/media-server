
#include "FlvPub.hpp"
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <ios>
#include <sstream>
#include <string>
#include <strings.h>
#include <vector>
#include "ByteStream.hpp"
#include "logger.hpp"
#include "mpeg4-aac.h"
#include "flv-header.h"
#include "flv-proto.h"
#include "mpeg4-avc.h"
namespace nsMedia {
bool FlvFileHeader::parse(const uint8_t *_buf, size_t _len){
    auto& p = _buf;
    if ((p[0] != 'F') || (p[1] != 'L') || (p[2] != 'V')) {
        return -1;
    }
    std::copy(p, p+3, type);
    stream_info = p[4];
    size = read_4bytes(p+5);
    if(size != 9){
        return false;
    }
    return true;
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
    ss << "file hdr len="<<size;
    return ss.str();
}

bool FlvTagHdr::parse(const uint8_t *_buf, size_t _len){
    auto& p = _buf;
    pre_tag_size = read_4bytes(p);
    p+=4;//4
    type = p[0];
    p++;//5
    size = read_3bytes(p);
    p += 3;//8
    timestamp = read_3bytes(p);
    p += 3;//11
    timestamp |= ((uint32_t)p[0]) << 24;
    p+=1;
    // 12
    streams_id = read_3bytes(p);
    // 15
    return true;
}

std::string FlvTagHdr::dump(){
    // auto func_make_hex = [](const uint8_t *_buf, size_t _len) -> std::string {
    //     std::stringstream ss;

    //     if(_len <= 0){
    //         return "";
    //     }        
    //     ss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(_buf[0]);
    //     for (size_t i = 1; i < _len; i++) {
    //         ss << ",";
    //         ss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(_buf[i]);
    //     }
    //     return ss.str();
    // };
    std::stringstream ss;
    ss << "type="<<static_cast<int>(type)<<",";
    ss << "size="<<size<<",";
    ss << "timestamp="<<timestamp<<",";
    ss << "time_extend="<<static_cast<int>(time_extend)<<",";
    ss << "streams_id="<<streams_id<<",";
    return ss.str();
}

bool FlvAudioTagHdr::parse(const uint8_t* _buf, size_t _len){
    flv_audio_tag_header_t a;
    auto ire = flv_audio_tag_header_read(&a, _buf, _len);
    if(ire < 0 ){
        return false;
    }

    switch (a.codecid) {
    case FLV_AUDIO_AAC:
        codecid = FLV_AUDIO_AAC_CODEC;
        break;
    case FLV_AUDIO_OPUS:
        codecid = FLV_AUDIO_OPUS_CODEC;
        break;
    default:
        FATAL("not support\n");
        break;
    }
    rate = a.rate;
    bits = a.bits;
    channels = a.channels;
    b_seq_hdr = a.avpacket == FLV_SEQUENCE_HEADER; 

    multitrack = a.multitrack;
    channelorder = a.channelorder;
    channelflags = a.channelflags;
    memcpy(channelmapping, a.channelmapping, sizeof(a.channelmapping));

    return true;
}

std::string FlvAudioTagHdr::dump(){
    std::stringstream ss;
    ss << "codecid=" <<  static_cast<int>(codecid) << ",";
    ss << "rate=" <<  static_cast<int>(rate) << ",";
    ss << "bits=" <<  static_cast<int>(bits) << ",";
    ss << "channels=" <<  static_cast<int>(channels) << ",";
    ss << "avpacket=" <<  b_seq_hdr << "";
    return ss.str();
}

std::string FlvTagH264Hdr::dump(){
    std::stringstream ss;
    ss << "type_codec=" << static_cast<int>(codec) << ",";
    ss << "frame_t=" << static_cast<int>(frame_t) << ",";
    ss << "cts=" << cts << ",";
    ss << "len=" << len << ",";
    return ss.str();
}

bool FlvTagH264Hdr::parse(const uint8_t* _buf, size_t _len){
	int n;
	struct flv_video_tag_header_t video;
	n = flv_video_tag_header_read(&video, _buf, _len);
	if (n < 0)
		return false;
    
    switch (video.codecid) {
        case FLV_VIDEO_H264:
            codec = FLV_VIDEO_H264_CODEC;
        break;
        case FLV_VIDEO_H265:
            codec = FLV_VIDEO_H265_CODEC;
        break;
        case FLV_VIDEO_AVS3:
            codec = FLV_VIDEO_VP8_CODEC;
        break;
        case FLV_VIDEO_H266:
            codec = FLV_VIDEO_VP9_CODEC;
        break;
        default:
        FATAL("unknown \n");
        break;
    }
    frame_t = (FLV_VIDEO_KEY_FRAME==video.keyframe) ?FLV_VIDEO_KEY_FLAG :0;
    avpacket = video.avpacket;
    cts = video.cts;
    return true;
}

std::string FlvAudioSpecificConfig::dump(){
    std::stringstream ss;
    ss << "profile=" << static_cast<int>(profile) << ",";
    ss << "freq_idx=" << static_cast<int>(sampling_frequency_index) << ",";
    ss << "ch=" << static_cast<int>(channel_configuration) << ",";
    return  ss.str();
}

int FlvAudioSpecificConfig::gen(uint8_t* _buf, size_t _buf_len){
    _buf[0] = (profile+1)<<3;
    _buf[0] |= (sampling_frequency_index&0xf)>>1;
    _buf[1] = ((sampling_frequency_index&0x1)<<7)&0x80;
    _buf[1] |= (channel_configuration&0xf) << 3;
    return 2;
}

bool FlvAudioSpecificConfig::parse(const uint8_t* _buf, size_t _len){
    mpeg4_aac_t aac;
    int ire = mpeg4_aac_audio_specific_config_load(_buf, _len, &aac);
    if(ire < 0 ){
        return false;
    }
    if(ire != 2){
        LOG_W("unknown size aac");
    }

    profile = (aac.profile-1);
    sampling_frequency_index = aac.sampling_frequency_index;
    channel_configuration = aac.channel_configuration;
    return true;
}

bool AVCDecoderConfigurationRecord::parse(const uint8_t* _buf, size_t _len){
    struct mpeg4_avc_t avc;
    auto ire = mpeg4_avc_decoder_configuration_record_load(_buf, _len, &avc);
    if(ire != _len){
        return false;
    }

    version = 1;
    profile = avc.profile;
    compatibility = avc.compatibility;
    level = avc.level;
    nalu = avc.nalu;
    chroma_format_idc = avc.chroma_format_idc;
    compatibility = avc.compatibility;
    bit_depth_luma_minus8 = avc.bit_depth_luma_minus8;
    bit_depth_chroma_minus8 = avc.bit_depth_chroma_minus8;

    for(int i=0; i<avc.nb_sps; i++){
        auto sps = avc.sps[i];
        std::vector<uint8_t> avc_body;
        avc_body.insert(avc_body.end(), sps.data, sps.data+sps.bytes);
        sps_lst.push_back(avc_body);
    }

    for(int i=0; i<avc.nb_pps; i++){
        auto sps = avc.pps[i];
        std::vector<uint8_t> avc_body;
        avc_body.insert(avc_body.end(), sps.data, sps.data+sps.bytes);
        pps_lst.push_back(avc_body);
    }

	// struct mpeg4_avc_sps_t
	// {
	// 	uint16_t bytes;
	// 	uint8_t* data;
	// }  sps[32]; // [0-31]

	// struct mpeg4_avc_pps_t
	// {
	// 	uint16_t bytes;
	// 	uint8_t* data;
	// } pps[256];

	// // extension
	// uint8_t ;
	// uint8_t ;
	// uint8_t ;

    // uint8_t data[4 * 1024];
	// size_t off;


    return true;
}

std::string AVCDecoderConfigurationRecord::dump(){
    std::stringstream ss;
    ss << "v=0x" << std::hex << static_cast<int>(version) << ",";
    ss << "profile=0x" << static_cast<int>(profile) << ",";
    ss << "compatibility=0x" << static_cast<int>(compatibility) << ",";
    ss << "level=0x" << static_cast<int>(level) << ",";
    ss << "nalu=0x" << static_cast<int>(nalu) << ",";
    ss << "chroma_format_idc=0x" << static_cast<int>(chroma_format_idc) << ",";
    ss << "bit_depth_luma_minus8=0x" << static_cast<int>(bit_depth_luma_minus8) << ",";
    ss << "bit_depth_chroma_minus8=0x" << static_cast<int>(bit_depth_chroma_minus8) << "\n";
    ss << "sps num=" << std::dec << sps_lst.size() << ":";
    
    {
        std::stringstream ss_sps;
        for(auto& sps : sps_lst ){
            for(auto& x : sps ){
                ss_sps  << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(x) << ",";
            }
            ss << "size="<< sps.size() <<"{" << ss_sps.str() << "}\n" ;
        }
    }
    ss << "pps num=" << std::dec << pps_lst.size() << ",";
    {
        std::stringstream ss_sps;
        for(auto& sps : pps_lst ){
            for(auto& x : sps ){
                ss_sps  << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(x) << ",";
            }
            ss << "size="<< sps.size() <<"{" << ss_sps.str() << "}\n" ;
        }
    }
    return ss.str();
}

int AVCDecoderConfigurationRecord::gen(uint8_t* _buf, size_t _buf_len){
    struct mpeg4_avc_t avc;
    bzero(&avc, sizeof(avc));
	avc.profile = profile;
	avc.compatibility = compatibility;
	avc.level   = level;
	avc.nalu    = nalu;

	avc.nb_sps = sps_lst.size();
	avc.nb_pps = pps_lst.size();

    uint32_t sps_pps_size = 0;
    int idx = 0;
    for(auto& sps : sps_lst){
        avc.sps[idx].bytes = sps.size();
        avc.sps[idx].data = sps.data();
        idx++;
        sps_pps_size += sps.size();
    }
    idx = 0;
    for(auto& pps : pps_lst){
        avc.pps[idx].bytes = pps.size();
        avc.pps[idx].data = pps.data();
        idx++;
        sps_pps_size += pps.size();
    }

    _buf_len = sps_pps_size + 11 +1;

	// avc.chroma_format_idc = chroma_format_idc;
	// avc.bit_depth_luma_minus8 = bit_depth_luma_minus8;
	// avc.bit_depth_chroma_minus8 = bit_depth_chroma_minus8;
    int ire = mpeg4_avc_decoder_configuration_record_save(&avc, _buf, _buf_len);
    return ire;
}


namespace nsTest_AVCDecoderConfigurationRecord {
/*
    https://blog.csdn.net/yu_yuan_1314/article/details/12159959

    0x01,0x42,0xe0,0x1e, 解析出来的

    0xff,0xe1,
            recv 6bit : 111111
            nalu len 2bit 
            recv 3bit : 111
            sps num 5bit

    0x00, 0x21, sps长度

    0x67,0x42,0xe0,0x1e,0xab,0x40,0xf0,0x28,
    0xd0,0x80,0x00,0x00,0x00,0x80,0x00,0x00,
    0x19,0x70,0x20,0x00,0x78,0x00,0x00,0x0f,
    0x00,0x16,0xb1,0xb0,0x3c,0x50,0xaa,0x80,
    0x80, sps

    0x01, 1个pps
    0x00,0x04, pps长度
    0x28,0xce,0x3c,0x80  pps
*/

int main_test_AVCDecoderConfigurationRecord(int argc, char const *argv[]) {

	const unsigned char src[] = {
		0x01,0x42,0xe0,0x1e,0xff,0xe1,0x00,0x21,0x67,0x42,0xe0,0x1e,0xab,0x40,0xf0,0x28,
		0xd0,0x80,0x00,0x00,0x00,0x80,0x00,0x00,0x19,0x70,0x20,0x00,0x78,0x00,0x00,0x0f,
		0x00,0x16,0xb1,0xb0,0x3c,0x50,0xaa,0x80,0x80,0x01,0x00,0x04,0x28,0xce,0x3c,0x80
	};
	// const unsigned char nalu[] = {
	// 	0x00,0x00,0x00,0x01,0x67,0x42,0xe0,0x1e,0xab,0x40,0xf0,0x28,0xd0,0x80,0x00,0x00,
	// 	0x00,0x80,0x00,0x00,0x19,0x70,0x20,0x00,0x78,0x00,0x00,0x0f,0x00,0x16,0xb1,0xb0,
	// 	0x3c,0x50,0xaa,0x80,0x80,0x00,0x00,0x00,0x01,0x28,0xce,0x3c,0x80
	// };
	// unsigned char data[sizeof(src)];

    AVCDecoderConfigurationRecord avc_cfg;
    avc_cfg.parse(src, sizeof(src));
    LOG_I("parse src size=%d", sizeof(src));
    LOG_I("AVCDecoderConfigurationRecord=%s", avc_cfg.dump().c_str() );
    uint8_t tmp_buf[512]={0};
    auto ire = avc_cfg.gen(tmp_buf, sizeof(tmp_buf));
    auto desc = std::string("gen avc cfg size=")+std::to_string(ire);
    LOG_HEX_I(tmp_buf, ire, desc.c_str() );
    if( ire != sizeof(src) ){
        LOG_E("gen err %d!=%d", ire, sizeof(src) );
    }
    else if(memcmp(src, tmp_buf, sizeof(src)) != 0 ){
        LOG_E("gen err src buf != gen buf");
    }
    else{
        LOG_I("parse, gen success");
    } 
    return 0;
}



int main_test_AVCDecoderConfigurationRecord_2(int argc, char const *argv[]) {

	const unsigned char src[] = {
		  0x01,0x64,0x00,0x1e,
          0xff,0xe1,
          0x00,0x17,
          0x67,0x64,0x00,0x1e,0xac,0xd9,0x40,0xa0,0x2d,0xa1,0x00,0x00,0x03,0x03,
          0xe9,0x00,0x00,0xbb,0x80,0x0f,0x16,0x2d,0x96,
          0x01,
        0x00,0x06,
        0x68,0xeb,0xe3,0xcb,0x22,0xc0
	};

    AVCDecoderConfigurationRecord avc_cfg;
    avc_cfg.parse(src, sizeof(src));
    LOG_I("parse src size=%d", sizeof(src));
    LOG_I("AVCDecoderConfigurationRecord=%s", avc_cfg.dump().c_str() );
    uint8_t tmp_buf[512]={0};
    int ire = 0;
    {
        AVCDecoderConfigurationRecord cfg1;
        cfg1.profile=0x64;
        cfg1.compatibility = 0x0;
        cfg1.level = 0x1e;
        cfg1.nalu = 4;
        std::vector<uint8_t> sps = {0x67,0x64,0x00,0x1e,0xac,0xd9,0x40,0xa0,0x2d,0xa1,0x00,0x00,0x03,0x03,
          0xe9,0x00,0x00,0xbb,0x80,0x0f,0x16,0x2d,0x96};
        std::vector<uint8_t> pps = {0x68,0xeb,0xe3,0xcb,0x22,0xc0};
        cfg1.sps_lst.push_back(sps);
        cfg1.pps_lst.push_back(pps);

        ire = cfg1.gen(tmp_buf, sizeof(tmp_buf));
        auto desc = std::string("gen avc cfg size=")+std::to_string(ire);
        LOG_HEX_I(tmp_buf, ire, desc.c_str() );
    }

    if( ire != sizeof(src) ){
        LOG_E("gen err %d!=%d", ire, sizeof(src) );
    }
    else if(memcmp(src, tmp_buf, sizeof(src)) != 0 ){
        LOG_E("gen err src buf != gen buf");
    }
    else{
        LOG_I("parse, gen success");
    } 
    return 0;
}

}



namespace nsTest_FlvAudioSpecificConfig {
    int main_test_FlvAudioSpecificConfig(int argc, char const *argv[]) {
        {
            FlvAudioSpecificConfig a_cfg;
            uint8_t tmp_buf[] = {0x15,0x88};
            a_cfg.parse(tmp_buf, sizeof(tmp_buf));
            LOG_I("parse:%s", a_cfg.dump().c_str() );
        }
        {
            FlvAudioSpecificConfig a_cfg;
            uint8_t tmp_buf[] = {0x12,0x10};
            a_cfg.parse(tmp_buf, sizeof(tmp_buf));
            LOG_I("parse:%s", a_cfg.dump().c_str() );
        }

        {
            FlvAudioSpecificConfig a_cfg;
            a_cfg.channel_configuration = 1;
            a_cfg.profile = 1;
            a_cfg.sampling_frequency_index = 11;
            uint8_t tmp_buf[] = {0x12,0x10};
            a_cfg.gen(tmp_buf, sizeof(tmp_buf));
            LOG_HEX_I(tmp_buf, 2, "mux");
        }


        return 0;
    }

}
}

namespace nsMedia_tools {
    using namespace nsMedia;
int main_AVCDecoderConfigurationRecord(int argc, char const *argv[]) {
    LOG_I("====================================== test 1");
    nsTest_AVCDecoderConfigurationRecord::main_test_AVCDecoderConfigurationRecord_2(argc, argv);
    LOG_I("====================================== test 2");
    nsTest_AVCDecoderConfigurationRecord::main_test_AVCDecoderConfigurationRecord(argc, argv);
    return 0;
}
}

namespace nsMedia_tools {

int main_FlvAudioSpecificConfig(int argc, char const *argv[]) {
    LOG_I("====================================== test 1");
    nsMedia::nsTest_FlvAudioSpecificConfig::main_test_FlvAudioSpecificConfig(argc, argv);
    return 0;
}
}