
// 自己写的ts解析，有问题


#ifndef __TS_PUB_H
#define __TS_PUB_H
#include "MpegtsPub.hpp"
#include "logger.hpp"
#include "DataBuffer.hpp"

#include <cstdint>
#include <ratio>
#include <sstream>
#include <string>
#include <memory>
#include <map>

namespace nsMedia {
namespace nsFormat {

typedef struct {
    int descriptor_tag_;
    int descriptor_length;
    std::string desc_;
} ES_INFO;

typedef struct {
    unsigned char  _stream_type;
    unsigned short _reserved1:3;
    unsigned short _elementary_PID:13;
    unsigned short _reserved:4;
    unsigned short _ES_info_length=0;
    std::vector<ES_INFO> es_info_vec;
    unsigned int   _crc_32;
} StreamPidInfo;



class AdaptationField {
    public:
        // Adaptation Field Length (AFL)，表示Adaptation Field的长度（不包括这1字节）
        unsigned char _adaptation_field_length;

        // 以下为1字节的Adaptation Field控制信息
        unsigned char _discontinuity_indicator:1;// DI，表示时间戳或PCR的不连续性
        unsigned char _random_access_indicator:1;// RAI，随机接入点标识
        unsigned char _elementary_stream_priority_indicator:1;// ESPI，Elementary Stream优先级
        unsigned char _PCR_flag:1;// PCI，PCR字段存在标志
        unsigned char _OPCR_flag:1;// OPI，OPCR字段存在标志
        unsigned char _splicing_point_flag:1;// SPF，与剪接点计数有关
        unsigned char _transport_private_data_flag:1;// TPDF，传输私有数据存在标志
        unsigned char _adaptation_field_extension_flag:1;// AFEF，Adaptation Field扩展存在标志

        //if(PCR_flag == '1')
        uint64_t _program_clock_reference_base;//33 bits
       uint16_t _program_clock_reference_extension;//9bits
                                                          //if (OPCR_flag == '1')
        unsigned long _original_program_clock_reference_base;//33 bits
        unsigned short _original_program_clock_reference_extension;//9bits
                                                                   //if (splicing_point_flag == '1')
        unsigned char _splice_countdown;
        //if (transport_private_data_flag == '1') 
        unsigned char _transport_private_data_length;
        unsigned char _private_data_byte[256];
        //if (adaptation_field_extension_flag == '1')
        unsigned char _adaptation_field_extension_length;
        unsigned char _ltw_flag;
        unsigned char _piecewise_rate_flag;
        unsigned char _seamless_splice_flag;
        unsigned char _reserved0;
        //if (ltw_flag == '1')
        unsigned short _ltw_valid_flag:1;
        unsigned short _ltw_offset:15;
        //if (piecewise_rate_flag == '1')
        unsigned int _piecewise_rate;//22bits
                                     //if (seamless_splice_flag == '1')
        unsigned char _splice_type;//4bits
        unsigned char _DTS_next_AU1;//3bits
        unsigned char _marker_bit1;//1bit
        unsigned short _DTS_next_AU2;//15bit
        unsigned char _marker_bit2;//1bit
        unsigned short _DTS_next_AU3;//15bit

        std::string dump(){
            std::stringstream ss;
            const std::string eleEndStr=",";
            const std::string eleEndStrLine="\n  ";
            ss << "length="<<  static_cast<int>(_adaptation_field_length) << eleEndStr;
            ss << eleEndStrLine;
            ss << "discontinuity_indicator=" << static_cast<int>(_discontinuity_indicator) << eleEndStr;
            ss << "random_access_indicator=" << static_cast<int>(_random_access_indicator) << eleEndStr;
            ss << "elementary_stream_priority_indicator=" << static_cast<int>(_elementary_stream_priority_indicator) << eleEndStr;
            ss << "PCR_flag=" << static_cast<int>(_PCR_flag) << eleEndStr;
            if (_PCR_flag) {
                ss << "{pcr Base=0x" << std::hex << 
                static_cast<int64_t>(_program_clock_reference_base)  << ",ext=0x"<<
                static_cast<int64_t>(_program_clock_reference_extension) <<"}"<<eleEndStr;
                ss << std::dec;

                ss << "{pcr Base=" << std::dec << 
                static_cast<int64_t>(_program_clock_reference_base)  << ",ext=0x"<<
                static_cast<int64_t>(_program_clock_reference_extension) <<"}"<<eleEndStr;
                ss << std::dec;

            }
            ss << "OPCR_flag=" << static_cast<int>(_OPCR_flag) << eleEndStr;
            if (_OPCR_flag) {
                ss << "{opcr Base=" << _original_program_clock_reference_base << ",ext="<<_original_program_clock_reference_extension<<"}"<<eleEndStr;
            }
            ss << eleEndStrLine;
            ss << "splicing_point_flag=" << static_cast<int>(_splicing_point_flag) << eleEndStr;
            ss << "transport_private_data_flag=" << static_cast<int>(_transport_private_data_flag) << eleEndStr;
            ss << "adaptation_field_extension_flag=" << static_cast<int>(_adaptation_field_extension_flag) << eleEndStr;
            return ss.str();
        }

        void genFrame(uint8_t* _buf ){
            uint32_t idx=0;
            _buf[idx++] = _adaptation_field_length;
            uint8_t& tmp1 = _buf[idx++];

            tmp1 = (_discontinuity_indicator << 7) &0x80;
            tmp1 |= (_random_access_indicator<<6) &0x40;
            tmp1 |= (_elementary_stream_priority_indicator<<5)&0x20;
            tmp1 |= (_PCR_flag<<4)&0x10;
            tmp1 |= (_OPCR_flag<<3)&0x08;
            tmp1 |= (_splicing_point_flag<<2)&0x04;
            tmp1 |= (_transport_private_data_flag<<1)&0x02;
            tmp1 |= (_adaptation_field_extension_flag)&0x01;

            if( 1==_PCR_flag ){
                auto pcrBase = _program_clock_reference_base;
                auto pcrExtension = _program_clock_reference_extension;

                uint8_t* tmpBuf = _buf+idx;
                bzero(tmpBuf, 6);
                idx+=6;
                tmpBuf[0] = static_cast<uint8_t>((pcrBase >> 25));
                tmpBuf[1] = static_cast<uint8_t>((pcrBase >> 17));
                tmpBuf[2] = static_cast<uint8_t>((pcrBase >> 9));
                tmpBuf[3] = static_cast<uint8_t>((pcrBase >> 1));
                // ISO/IEC 13818-1 PCR(): byte4 = base[0] | reserved(6) | ext[8],
                // byte5 = ext[7:0]
                tmpBuf[4] = static_cast<uint8_t>(((pcrBase & 0x01) << 7) | ((pcrExtension >> 8) & 0x01));
                tmpBuf[5] = static_cast<uint8_t>(pcrExtension & 0xFF);

                // LOG_I("mux_mux_mux_mux_mux_mux_mux_mux_mux_mux_==============%x,%x", pcrBase, pcrExtension );
                // LOG_HEX(_buf+idx-6, 6, "mux_mux_mux_mux_mux_mux_mux_mux_mux_mux_=============");
            }
        }
        
        int32_t parse(const uint8_t* _buf ){
            int idx=0;

            _adaptation_field_length = _buf[idx];
            idx++;
            if (_adaptation_field_length > 0) {
                _discontinuity_indicator = (_buf[idx] & 0x80) >> 7;
                _random_access_indicator = (_buf[idx] & 0x40) >> 6;
                _elementary_stream_priority_indicator = (_buf[idx] & 0x20) >> 5;
                _PCR_flag = (_buf[idx] & 0x10) >> 4;
                _OPCR_flag = (_buf[idx] & 0x08) >> 3;
                _splicing_point_flag = (_buf[idx] & 0x04) >> 2;
                _transport_private_data_flag = (_buf[idx] & 0x02) >> 1;
                _adaptation_field_extension_flag = (_buf[idx] & 0x01);
                idx++;

                if (_PCR_flag == 1) { // PCR info
                    {
                        /*
                            在MPEG-2传输流（Transport Stream，TS）包中，Adaptation Field是一个可选的部分，它包含了额外的控制和同步信息。当adaptation_field_control字段的值表明存在Adaptation Field时，该字段中可能包含多种类型的标志和数据，包括PCR_flag（Program Clock Reference flag）。

                            如果PCR_flag被设置为1，那么Adaptation Field中会包含一个Program Clock Reference（PCR）字段，它是一个非常重要的时间参考点，用于同步接收端的系统时钟与发送端的系统时钟。PCR允许接收端校准其内部时钟，确保解码和呈现媒体数据的定时准确性。

                            PCR的具体格式如下：

                            program_clock_reference_base：33位，表示PCR的时间戳的基本部分，以27MHz的时钟周期为单位（即每90kHz有27个时钟周期，每个周期大约等于37ns）。
                            reserved：6位，通常是未使用的，通常应被设置为全0。
                            program_clock_reference_extension：9位，表示PCR时间戳的扩展部分，同样是27MHz时钟周期的倍数，用于提供更高的时间精度。
                            PCR的完整值是由program_clock_reference_base和program_clock_reference_extension组合而成的42位数字，它代表了自一个参考时刻以来经过的时间，这个参考时刻通常是在传输流开始时的一个已知点。

                            如何解析PCR：

                            解析PCR涉及到将program_clock_reference_base和program_clock_reference_extension合并成一个42位的数值，然后将其转换为实际的时间。以下是解析PCR的一般步骤：

                            将program_clock_reference_base和program_clock_reference_extension分别从Adaptation Field中读取出来。
                            将program_clock_reference_base和program_clock_reference_extension合并成一个42位的数字。这通常涉及到将program_clock_reference_base左移9位，然后加上program_clock_reference_extension。
                            使用得到的42位数值来计算自参考时刻以来的时间，通常转换为毫秒或秒，考虑到27MHz时钟频率。
                            例如，如果program_clock_reference_base是935936（0x0E1008），program_clock_reference_extension是0x123，那么PCR的完整值就是将这两个数合并，然后转换为实际的时间。

                            在实际编程中，你可能需要使用位操作来处理这些值。例如，在C/C++中，你可以这样合并两个值：
                            uint64_t pcr_full = ((static_cast<uint64_t>(program_clock_reference_base) << 9) | program_clock_reference_extension);
                            然后，要将PCR转换为毫秒，你可以使用以下公式：
                            double milliseconds = static_cast<double>(pcr_full) / 27.0 * 1000.0;
                            注意，实际的实现细节可能会根据具体的编程环境和语言而有所不同。在处理PCR时，确保你了解时间戳的精度和单位，以及如何适当地转换这些值以匹配你的应用需求。
                        */
                        auto parsePCR = [](const uint8_t* adaptationFieldBuf, uint64_t& pcrBase, uint16_t& pcrExtension)
                        {
                            pcrBase = 0;
                            pcrExtension = 0;

                            const uint8_t* buf = adaptationFieldBuf;

                            // Unpack the base from the buffer.
                            pcrBase = static_cast<uint64_t>(buf[0]) << 25;
                            pcrBase |= static_cast<uint64_t>(buf[1]) << 17;
                            pcrBase |= static_cast<uint64_t>(buf[2]) << 9;
                            pcrBase |= static_cast<uint64_t>(buf[3]) << 1;
                            pcrBase |= static_cast<uint64_t>(buf[4]) >> 7;
                            
                            pcrExtension = (static_cast<uint64_t>(buf[4]) & 0x01) << 8;
                            pcrExtension |= static_cast<uint64_t>(buf[5]);
                        };
                        parsePCR(_buf+idx, _program_clock_reference_base
                            , _program_clock_reference_extension );
                    }

                    //program_clock_reference_base 33 uimsbf
                    //reserved 6 bslbf
                    //program_clock_reference_extension 9 uimsbf
                    // LOG_I("AdaptationField _PCR_flag=\n%s", makeHexPrtTestDat(&_buf[idx-1], 6).c_str() );
                    idx += 6;
                }
                if (_OPCR_flag == 1) {
                    //original_program_clock_reference_base 33 uimsbf
                    //reserved 6 bslbf
                    //original_program_clock_reference_extension 9 uimsbf
                    idx += 6;
                }
                if (_splicing_point_flag == 1) {
                    //splice_countdown 8 tcimsbf
                    idx++;
                }
                if (_transport_private_data_flag == 1) {
                    //transport_private_data_length 8 uimsbf
                    _transport_private_data_length = _buf[idx];
                    idx++;
                    memcpy(_private_data_byte, _buf + idx, _transport_private_data_length);
                }
                if (_adaptation_field_extension_flag == 1) {
                    //adaptation_field_extension_length 8 uimsbf
                    _adaptation_field_extension_length = _buf[idx];
                    idx++;
                    //ltw_flag 1 bslbf
                    _ltw_flag = (_buf[idx] & 0x80) >> 7;
                    //piecewise_rate_flag 1 bslbf
                    _piecewise_rate_flag = (_buf[idx] & 0x40) >> 6;
                    //seamless_splice_flag 1 bslbf
                    _seamless_splice_flag = (_buf[idx] & 0x20) >> 5;
                    //reserved 5 bslbf
                    idx++;
                    if (_ltw_flag == 1) {
                        //ltw_valid_flag 1 bslbf
                        //ltw_offset 15 uimsbf
                        idx += 2;
                    }
                    if (_piecewise_rate_flag == 1) {
                        //reserved 2 bslbf
                        //piecewise_rate 22 uimsbf
                        idx += 3;
                    }
                    if (_seamless_splice_flag == 1) {
                        //splice_type 4 bslbf
                        //DTS_next_AU[32..30] 3 bslbf
                        //marker_bit 1 bslbf
                        //DTS_next_AU[29..15] 15 bslbf
                        //marker_bit 1 bslbf
                        //DTS_next_AU[14..0] 15 bslbf
                        //marker_bit 1 bslbf
                        idx += 5;
                    }
                }
            }

            uint32_t reIdx = sizeof(_adaptation_field_length) + _adaptation_field_length;
            return reIdx;
        } 

};

uint32_t mpeg_crc32_tttt(uint32_t crc, const uint8_t *buffer, uint32_t size);




static inline bool ts_get_transporterror(const uint8_t *p_ts)
{
    return !!(p_ts[1] & 0x80);
}

static inline bool ts_get_unitstart(const uint8_t *p_ts)
{
    return !!(p_ts[1] & 0x40);
}
static inline bool ts_get_transportpriority(const uint8_t *p_ts)
{
    return !!(p_ts[1] & 0x20);
}
static inline uint16_t ts_get_pid(const uint8_t *p_ts)
{
    return ((p_ts[1] & 0x1f) << 8) | p_ts[2];
}
static inline uint8_t ts_get_scrambling(const uint8_t *p_ts)
{
    return (p_ts[3] & 0xc0) >> 6;
}
static inline bool ts_has_adaptation(const uint8_t *p_ts)
{
    return !!(p_ts[3] & 0x20);
}
static inline bool ts_has_payload(const uint8_t *p_ts)
{
    return !!(p_ts[3] & 0x10);
}



/**
    ts hdr 4 bytes
*/
class TsHeader {
    public:
        unsigned char _sync_byte=0x47;

        unsigned short _transport_error_indicator:1;
        unsigned short _payload_unit_start_indicator:1;
        unsigned short _transport_priority:1;
        unsigned short _PID:13;

        unsigned char _transport_scrambling_control:2;
        unsigned char _adaptation_field_control:2;
        unsigned char _continuity_counter:4;

        AdaptationField _adaptation_field_info;

        bool b_has_adaptation_field(){
            return _adaptation_field_control==2||_adaptation_field_control==3;
        }


        void genFrame(uint8_t* _buf) {
            _buf[0]=_sync_byte;
            uint8_t& tmpDat = _buf[1];
            tmpDat = _transport_error_indicator<<7&0x80;
            tmpDat |= (uint8_t)(_payload_unit_start_indicator<<6 &0x40);
            tmpDat |= (uint8_t)(_transport_priority<<5&0x20);
            tmpDat |= (uint8_t)(_PID>>8)&0x1F;

            _buf[2] = _PID;

            uint8_t& tmpDat1 = _buf[3];
            tmpDat1 = _transport_scrambling_control<<6&0xC0;
            tmpDat1 |= (_adaptation_field_control<<4&0x30);
            tmpDat1 |= (_continuity_counter&0xF);
        }

        std::string dump(bool _bAutoLine=true) {
            const std::string eleEndStr=",";
            const std::string eleEndStrLine=",\n  ";
            std::stringstream ss;
            ss << "sync=" << std::hex << std::setw(2) << std::setfill('0')
               << static_cast<int>(_sync_byte) << eleEndStr;
            ss << std::dec;
            ss << "transport_error=" << _transport_error_indicator << eleEndStr;
            ss << "payload_unit_start=" << _payload_unit_start_indicator << eleEndStr;
            ss << "transport_priority=" << _transport_priority << eleEndStrLine;
            ss << "PID=" << static_cast<int>(_PID) << eleEndStr;
            ss << "transport_scrambling_control="
               << static_cast<int>(_transport_scrambling_control) << eleEndStr;
            ss << "adaptation_field_control="
               << static_cast<int>(_adaptation_field_control) << eleEndStr;
            ss << "continuity_counter=0x" << std::hex << static_cast<int>(_continuity_counter)
               << eleEndStr;
            return ss.str();
        }
        void parse(const uint8_t *data_p) {
            #if 1
            // Packet Header（包头）信息说明
            // 1 sync_byte 8bits 同步字节
            _sync_byte = data_p[0];
            // 2 transport_error_indicator 1bit 错误指示信息（1：该包至少有1bits传输错误）错误将丢弃此包
            _transport_error_indicator = ts_get_transporterror(data_p);
            // 3 payload_unit_start_indicator 1bit 负载单元开始标志（packet不满188字节时需填充）
            _payload_unit_start_indicator = ts_get_unitstart(data_p);
            // 4 transport_priority 1bit 传输优先级标志（1：优先级高）
            _transport_priority = ts_get_transportpriority(data_p);
            // 5 PID 13bits Packet ID号码，唯一的号码对应不同的包
            _PID = ts_get_pid(data_p);
            // 6 transport_scrambling_control 2bits 加密标志（00：未加密；其他表示已加密）
            _transport_scrambling_control = ts_get_scrambling(data_p);
            // 7 adaptation_field_control 2bits 自适应控制 01仅含有效负载，10仅含调整字段，11含有调整字段和有效负载。为00解码器不进行处理
            _adaptation_field_control =
                ts_has_adaptation(data_p) << 1 | ts_has_payload(data_p);
            // 8 continuity_counter 4bits 包递增计数器 范围0-15
            _continuity_counter = (data_p[3]&0x0F);
            #endif
        }
};



class PatInfo {
    public:
        PatInfo(){};
        ~PatInfo(){};

    public:
        unsigned char _table_id;//固定为0x00 ，标志是该表是PAT表

        unsigned short _section_syntax_indicator:1;//段语法标志位，固定为1  
        unsigned short _reserved0:1;//0  
        unsigned short _reserved1:2;// 保留位  
        unsigned short _section_length:12;//表示从下一个字段开始到CRC32(含)之间有用的字节数  

        unsigned short _transport_stream_id;//该传输流的ID，区别于一个网络中其它多路复用的流  

        unsigned char _reserved3:2;// 保留位  
        unsigned char _version_number:5;//范围0-31，表示PAT的版本号  
        unsigned char _current_next_indicator:1;//发送的PAT是当前有效还是下一个PAT有效  

        unsigned char _section_number;//分段的号码。PAT可能分为多段传输，第一段为00，以后每个分段加1，最多可能有256个分段  
        unsigned char _last_section_number;//最后一个分段的号码  
        std::vector<PID_INFO> _pid_vec;

        int genFrame(uint8_t* __buf){
            int idx=0;
            uint32_t len = 0;
            len = _pid_vec.size() * 4 + 5 + 4; //12bytes
            uint8_t *p = __buf;
            uint8_t *_buf = __buf;

            _buf[idx++] = PAT_TID_PAS; //shall be 0x00

            uint8_t& tmpDat = _buf[idx++];
            tmpDat = _section_syntax_indicator << 7;
            tmpDat |= (_reserved0 << 6)&0x40;
            tmpDat |= (_reserved1 << 4)&0x30;
            tmpDat |= (_section_length >> 8)&0x0F;
            uint8_t& tmpDat1 = _buf[idx++];
            tmpDat1 = _section_length;
                
            _buf[idx++] = _transport_stream_id>>8;
            _buf[idx++] = _transport_stream_id;

            uint8_t& tmpDat2 = _buf[idx++];
            tmpDat2 = (_reserved3<<6)&0xC0;
            tmpDat2 |= (_version_number<<1)&0x3e;
            tmpDat2 |= _current_next_indicator;

            _buf[idx++] = _section_number;
            _buf[idx++] = _last_section_number;

            p = _buf+idx;

            for (size_t i = 0; i < _pid_vec.size(); i++) {
                auto& pidInfo = _pid_vec[i];
                uint8_t* tmpPtr = p + i * 4 + 0;
                tmpPtr[0] = (uint8_t)(pidInfo._program_number>>8);
                tmpPtr[1] = (uint8_t)pidInfo._program_number;

                tmpPtr = p + i * 4 + 2;
                tmpPtr[0] = ((uint16_t)(0xE000 | pidInfo._pid))>>8;
                tmpPtr[1] = (uint16_t)(0xE000 | pidInfo._pid);
            }
            p += 4 * _pid_vec.size();

            len = p - __buf;
            uint32_t crc = mpeg_crc32_tttt(0xffffffff, __buf, len);

            const uint8_t *tmpPtr = (uint8_t *)&crc;
            memcpy(p, tmpPtr, 4);
            p += 4;
            memset(p, 0xff, __buf + TS_PACKET_SIZE - p);
            return (int)(p - __buf);
        }

        std::string m_parseRe="";
        int32_t parse(const uint8_t* _buf, int32_t leftLen_ ){
            auto data_p =  _buf;
            int32_t idx=0;
            _table_id = data_p[idx];
            idx++; //1
            _section_syntax_indicator = (data_p[idx] >> 7) & 0x01;
            // skip 3 bits of 1 zero and 2 reserved
            _section_length = ((data_p[idx] << 8) | data_p[idx + 1]) & 0x0FFF;
            idx += 2; //3
            _transport_stream_id = (data_p[idx] << 8) | data_p[idx + 1];
            idx += 2; //5
            // reserved 2 bits
            _version_number = (data_p[idx] & 0x3E) >> 1;
            _current_next_indicator = data_p[idx] & 0x01;
            idx++; //6
            _section_number = data_p[idx];
            idx++; //7
            _last_section_number = data_p[idx];
            if (_table_id != 0x00) {
                char error_sz[128];
                snprintf(error_sz, sizeof(error_sz),
                         "pat tableid:0x%02x error, it must be 0x00", _table_id);
                m_parseRe = error_sz;
                return -1;
            }
            // PAT = section_length + 3
            if ((188 - leftLen_) <= (_section_length + 3)) {
                char error_sz[128];
                snprintf(error_sz, sizeof(error_sz),
                         "pat section length:0x%d error, the left length:%d",
                         _table_id, 188 - leftLen_);
                m_parseRe = error_sz;
                return -1;
            }
            idx++; //8
            _pid_vec.clear();
            // program entries (4 bytes each) live in [8, section_length-2];
            // CRC_32 is the last 4 bytes [section_length-1, section_length+2]
            for (; idx + 4 <= _section_length - 1;) {
                PID_INFO pid_info;
                //program_number 16 uimsbf
                pid_info._program_number = data_p[idx] << 8 | data_p[idx + 1];
                idx += 2;
                // reserved 3 bslbf
                if (pid_info._program_number == 0) {
                    // network_PID 13 uimsbf
                    pid_info._network_id =
                        (data_p[idx] << 8 | data_p[idx + 1]) & 0x1FFF;
                    //printf("#### network id:%d.\r\n", pid_info._network_id);
                    idx += 2;
                } else {
                    // program_map_PID 13 uimsbf
                    pid_info._pid = (data_p[idx] << 8 | data_p[idx + 1]) & 0x1FFF;
                    //printf("#### pmt id:%d.\r\n", pid_info._pid);
                    idx += 2;
                }
                _pid_vec.push_back(pid_info);
                // network_PID and program_map_PID save to list
                // std::stringstream ssPrt;
                // for (auto &x : _pid_vec) {
                //     ssPrt << "[network_id=" << x._network_id
                //           << ",program_number=" << x._program_number
                //           << ",pid=" << x._pid << "], ";
                // }
                // LOG_D("pat info=%s", ssPrt.str().c_str());
                // ssPrt.clear();
            }
            // CRC_32 use pat to calc crc32, eq
            idx += 4;
            // if (1) { LOG_I("pat_info_test=%s", _pat.dump().c_str()); }
            return idx;
        }

        std::string dump(bool _bAutoLine=true){
            const std::string eleEndStr=",";
            const std::string eleEndStrLine="\n  ";
            std::stringstream ss;
            // DumpMake dumpMake(ss, _bAutoLine );
            ss << "table_id=" << static_cast<int>(_table_id) << eleEndStr;
            ss << "section_syntax_indicator=" << static_cast<int>(_section_syntax_indicator) << eleEndStr;
            ss << "res0=" << static_cast<int>(_reserved0) << eleEndStr;
            ss << "res1=" << static_cast<int>(_reserved1) << eleEndStrLine;
            ss << "section_length=" << static_cast<int>(_section_length) << eleEndStr;
            ss << "transport_stream_id=" << static_cast<int>(_transport_stream_id) << eleEndStrLine;
            ss << "res3=" << static_cast<int>(_reserved3) << eleEndStr;
            ss << "version_number=" << static_cast<int>(_version_number) << eleEndStr;
            ss << "current_next_indicator=" << static_cast<int>(_current_next_indicator) << eleEndStr;
            ss << "section_number=" << static_cast<int>(_section_number) << eleEndStr;
            ss << "last_section_number=" << static_cast<int>(_last_section_number) << eleEndStrLine;
            ss << "pid_vec_size=" << _pid_vec.size() << eleEndStrLine;
            std::string preStr="  ";
            for(auto& pid : _pid_vec ){
                ss << preStr << "program_number=" << static_cast<int>(pid._program_number) << eleEndStr;
                ss << preStr << "pid=" << static_cast<int>(pid._pid) << eleEndStr;
                ss << preStr << "network_id=" << static_cast<int>(pid._network_id) << eleEndStr;
                ss << eleEndStrLine;
            }
            return ss.str();
        }
};

class PmtInfo {
    public:
        PmtInfo(){};
        ~PmtInfo(){};
    public:
        unsigned char _table_id;//固定为0x02, 表示PMT表  
        unsigned short _section_syntax_indicator:1;//固定为0x01  
        unsigned short _reserved1:1;//0x01  
        unsigned short _reserved2:2;//0x03  
        unsigned short _section_length:12;//首先两位bit置为00，它指示段的byte数，由段长度域开始，包含CRC。  
        unsigned short _program_number:16;// 指出该节目对应于可应用的Program map PID  
        unsigned char  _reserved:2;//0x03  
        unsigned char  _version_number:5;//指出TS流中Program map section的版本号  
        unsigned char  _current_next_indicator:5;//当该位置1时，当前传送的Program map section可用；//当该位置0时，指示当前传送的Program map section不可用，下一个TS流的Program map section有效。  
        unsigned char  _section_number;//固定为0x00  
        unsigned char  _last_section_number;//固定为0x00  
        unsigned short _reserved3:3;//0x07  
        unsigned short _PCR_PID:13; //指明TS包的PID值，该TS包含有PCR域，//该PCR值对应于由节目号指定的对应节目。//如果对于私有数据流的节目定义与PCR无关，这个域的值将为0x1FFF。  
        unsigned short _reserved4:4;//预留为0x0F  
        unsigned short _program_info_length:12;//前两位bit为00。该域指出跟随其后对节目信息的描述的byte数。
        unsigned char  _dscr[4096];

        std::map<unsigned short, unsigned char> _pid2steamtype;
        std::vector<StreamPidInfo> _stream_pid_vec;

        std::string dump(bool _bAuto=true){
            const std::string eleEndStr=",";
            const std::string eleEndStrLine="\n  ";
            std::stringstream ss;
            ss << "_table_id=" << static_cast<int>(_table_id) << eleEndStr;
            ss << "syntax=" << static_cast<int>(_section_syntax_indicator) << eleEndStr;
            ss << "res1=" << static_cast<int>(_reserved1) << eleEndStr;
            ss << "res2=" << static_cast<int>(_reserved2) << eleEndStr;
            ss << "len=" << static_cast<int>(_section_length) << eleEndStr;
            ss << "num=" << static_cast<int>(_program_number) << eleEndStr;
            ss << "res=" << static_cast<int>(_reserved) << eleEndStr;
            ss << "ver=" << static_cast<int>(_version_number) << eleEndStr;
            ss << "next=" << static_cast<int>(_current_next_indicator) << eleEndStr;
            ss << "sectionNum=" << static_cast<int>(_section_number) << eleEndStr;
            ss << eleEndStrLine;
            ss << "lastSectionNum=" << static_cast<int>(_last_section_number) << eleEndStr;
            ss << "res3=" << static_cast<int>(_reserved3) << eleEndStr;
            ss << "pcr=" << static_cast<int>(_PCR_PID) << eleEndStr;
            ss << "res4=" << static_cast<int>(_reserved4) << eleEndStr;
            ss << "programLen=" << static_cast<int>(_program_info_length) << eleEndStr;
            ss << eleEndStrLine;
            ss << "pid2streamType size=" << _pid2steamtype.size() << ":";
            for (auto& x : _pid2steamtype) {
                ss << "{ pid=" << static_cast<int>(x.first) << ",streamType=" << static_cast<int>(x.second) << "},";
            }
            ss << eleEndStrLine;
            ss << "streamPid size=" << _stream_pid_vec.size() << eleEndStrLine;
            std::string preStr="  ";
            for (auto& pid : _stream_pid_vec) {
                ss << preStr << "streamType=" << static_cast<int>(pid._stream_type) << eleEndStr;
                ss << "res1=" << static_cast<int>(pid._reserved1) << eleEndStr;
                ss << "elePid=" << static_cast<int>(pid._elementary_PID) << eleEndStr;
                ss << "res=" << static_cast<int>(pid._reserved) << eleEndStr;
                ss << "esLen=" << static_cast<int>(pid._ES_info_length) << eleEndStr;
                // ss  << eleEndStrLine << preStr ;
                ss << "es size=" << pid.es_info_vec.size() << eleEndStrLine;
                std::string preStr2="    ";
                for(auto& es : pid.es_info_vec){
                    ss << preStr2 << "descTag=" << static_cast<int>(es.descriptor_tag_) << eleEndStr;
                    ss << "desc=" << es.desc_ << eleEndStr;
                }
            }   
            return ss.str();
        }

        int genFrame(uint8_t* __buf ){

            int idx = 0;
            auto _buf = __buf;

            _buf[idx++] =  _table_id;//1

            auto& tmpDat = _buf[idx++];
            _buf[idx++]=0;

            tmpDat = (_section_syntax_indicator<<7)&0x80;
            tmpDat |= (_reserved1<<6) &0x40;
            tmpDat |= (_reserved2<<4) &0x30;

            uint8_t* tmpLenPtr = &(_buf[idx-2]);


            _buf[idx++] = _program_number>>8;
            _buf[idx++] = _program_number;

            auto& tmpDat1 = _buf[idx++];
            tmpDat1 = (_reserved<<6)&0xc0;
            tmpDat1 |= (_version_number<<1)&0x3e;
            tmpDat1 |= _current_next_indicator;

            _buf[idx++] = _section_number; //7
            _buf[idx++] = _last_section_number; //8

            auto& tmpDat2 = _buf[idx++];
            tmpDat2 =(_reserved3<<5)&0xe0;
            tmpDat2 |=(_PCR_PID>>8)&0x1F;
            _buf[idx++] =_PCR_PID;

            auto& tmpDat3 = _buf[idx++];
            tmpDat3 = (_reserved4<<4)&0xF0;
            tmpDat3 |= (_program_info_length>>4)&0x0F;
            _buf[idx++] = (_program_info_length);

            for (auto& streamInfo : _stream_pid_vec ) {
                _buf[idx++] = streamInfo._stream_type;
                auto& tmpDat4 = _buf[idx++];
                tmpDat4 = (streamInfo._reserved1<<5)&0xE0;
                tmpDat4 |= (streamInfo._elementary_PID>>8)&0x1F;
                _buf[idx++] = streamInfo._elementary_PID;

                auto& tmpDat5 = _buf[idx++];
                tmpDat5 = (streamInfo._reserved<<4)&0xF0;
                tmpDat5 |= (streamInfo._ES_info_length>>8)&0x0F;
                _buf[idx++] = streamInfo._ES_info_length;

                for (auto& esInfo : streamInfo.es_info_vec) {
                    _buf[idx++] = esInfo.descriptor_tag_;
                    _buf[idx++] = esInfo.descriptor_length;
                    auto tmpBuf1 = _buf+idx;
                    memcpy(tmpBuf1, esInfo.desc_.c_str(),  esInfo.descriptor_length );
                    idx+=esInfo.descriptor_length;
                }
            }

            uint16_t frameLen = idx+1;
            tmpLenPtr[0] |= (frameLen>>8)&0xF;
            tmpLenPtr[1] = frameLen;

            uint32_t crc = mpeg_crc32_tttt(0xffffffff, _buf, idx);

            _buf[idx++] = crc & 0xFF;
            _buf[idx++] = (crc >> 8) & 0xFF;
            _buf[idx++] = (crc >> 16) & 0xFF;
            _buf[idx++] = (crc >> 24) & 0xFF;

            return idx;
        }

        std::string m_parseRe="";
        int32_t parse(const uint8_t* _buf, int32_t leftLen_ ){
            int32_t idx=0;
            auto& data_p = _buf;
            _table_id = data_p[idx];
            idx++;//1
            _section_syntax_indicator = (data_p[idx] >> 7) & 0x01;
            // skip 3 bits of 1 zero and 2 reserved
            _section_length = ((data_p[idx] << 8) | data_p[idx + 1]) & 0x0FFF;
            idx += 2;//3
            _program_number = (data_p[idx] << 8) | data_p[idx + 1];
            idx += 2;//5
            // reserved 2 bits
            _version_number = (data_p[idx] & 0x3E) >> 1;
            _current_next_indicator = data_p[idx] & 0x01;
            idx++;//6
            _section_number = data_p[idx];
            idx++;//7
            _last_section_number = data_p[idx];
            idx++;//8
            // skip 3 bits for reserved 3 bslbf
            _PCR_PID = ((data_p[idx] << 8) | data_p[idx + 1]) & 0x1FFF; //PCR_PID 13 uimsbf
            idx += 2;//10

            //reserved 4 bslbf
            _program_info_length =
                ((data_p[idx] << 8) | data_p[idx + 1]) & 0x0FFF; //program_info_length 12 uimsbf
            idx += 2;//12
            //  0x02, // TS_program_map_section
            if (_table_id != 0x02) {
                char error_sz[128];
                snprintf(error_sz, sizeof(error_sz),
                         "pmt tableid(0x%02x) error, it must be 0x02", _table_id);
                m_parseRe = error_sz;
                return -1;
            }

            memcpy(_dscr, data_p + idx, _program_info_length);
            //               for (i = 0; i < N; i++) {
            //                   descriptor()
            //               }
            idx += _program_info_length;
            _stream_pid_vec.clear();
            _pid2steamtype.clear();

            for (; idx + 5 <= _section_length - 1;) {
                // stream entries (min 5 bytes each) must stay before CRC_32
                // which is the last 4 bytes of the section [section_length-1, section_length+2]
                StreamPidInfo pid_info;
                pid_info._stream_type = data_p[idx]; //stream_type 8 uimsbf  0x1B AVC video stream as defined in ITU-T Rec. H.264 | ISO/IEC 14496-10 Video
                idx++;
                //reserved 3 bslbf
                pid_info._elementary_PID =
                    ((data_p[idx] << 8) | data_p[idx + 1]) & 0x1FFF; //elementary_PID 13 uimsbf
                idx += 2;
                //reserved 4 bslbf
                pid_info._ES_info_length =
                    ((data_p[idx] << 8) | data_p[idx + 1]) & 0x0FFF; //ES_info_length 12 uimsbf
                idx += 2;
                if (idx + pid_info._ES_info_length > _section_length - 1) break;
                int absES_info_length = idx + pid_info._ES_info_length;
                for (; idx < absES_info_length;) {
                    char desc[4096];
                    ES_INFO info;

                    //descriptor()
                    int descriptor_tag = data_p[idx];
                    idx++;
                    int descriptor_length = data_p[idx];
                    idx++;
                    memcpy(desc, data_p + idx, descriptor_length);
                    desc[descriptor_length] = 0;

                    info.desc_ = desc;
                    info.descriptor_tag_ = descriptor_tag;

                    // LINE_LOG_D("descriptor_tag:0x%02x, es info:%s, pid:%d", descriptor_tag, desc, pid_info._elementary_PID);
                    idx += descriptor_length;
                    pid_info.es_info_vec.push_back(info);
                }
                // save program_number(stream num) elementary_PID(PES PID) stream_type(stream codec)
                //printf("pmt pid:%d, streamtype:%d, idx:%d\r\n", pid_info._elementary_PID, pid_info._stream_type, idx);
                _stream_pid_vec.push_back(pid_info);
                _pid2steamtype.insert(std::make_pair((unsigned short)pid_info._elementary_PID,
                                                     pid_info._stream_type));
            }
            // LOG_I("pmt info=%s", _pmt.dump().c_str());
            idx += 4; //CRC_32
            return idx;
        }


};

inline int GetNaluTypePos(uint8_t* data) {
    if ((data[0] == 0) && (data[1] == 0) && (data[2] == 0x01)) {
        return 3;
    }

    if ((data[0] == 0) && (data[1] == 0) && (data[2] == 0) && (data[3] == 0x01)) {
        return 4;
    }
    return -1;
}

static inline int GetMediaInfoByStreamtype(uint8_t streamtype, MEDIA_PKT_TYPE& media_type, MEDIA_CODEC_TYPE& codec_type) {
    int ret = 0;

    switch (streamtype) {
        case STREAM_TYPE_AUDIO_AAC:
            {
                media_type = MEDIA_AUDIO_TYPE;
                codec_type = MEDIA_CODEC_AAC;
                ret = 0;
                break;
            }
        case STREAM_TYPE_VIDEO_H264:
            {
                media_type = MEDIA_VIDEO_TYPE;
                codec_type = MEDIA_CODEC_H264;
                ret = 0;
                break;
            }
        case STREAM_TYPE_VIDEO_HEVC:
            {
                media_type = MEDIA_VIDEO_TYPE;
                codec_type = MEDIA_CODEC_H265;
                ret = 0;
                break;
            }
        case STREAM_TYPE_VIDEO_MPEG1:
        case STREAM_TYPE_VIDEO_MPEG2:
        case STREAM_TYPE_AUDIO_MPEG1:
        case STREAM_TYPE_AUDIO_MPEG2:
        case STREAM_TYPE_PRIVATE_SECTION:
        case STREAM_TYPE_PRIVATE_DATA:
        case STREAM_TYPE_AUDIO_AAC_LATM:
        case STREAM_TYPE_VIDEO_MPEG4:
        case STREAM_TYPE_METADATA:
        case STREAM_TYPE_VIDEO_CAVS:
        case STREAM_TYPE_VIDEO_VC1:
        case STREAM_TYPE_VIDEO_DIRAC:
        case STREAM_TYPE_AUDIO_AC3:
        case STREAM_TYPE_AUDIO_DTS:
        case STREAM_TYPE_AUDIO_TRUEHD:
        case STREAM_TYPE_AUDIO_EAC3:
            {
                ret = -1;
                break;
            }
        default:
            ret = -1;
    }
    return ret;
}










struct TsHdr{
    union {
        uint8_t buf[4];
        struct{
        unsigned char _sync_byte; // 1 sync_byte 8bits 同步字节
        unsigned short _transport_error_indicator:1;// 2 transport_error_indicator 1bit 错误指示信息（1：该包至少有1bits传输错误）错误将丢弃此包
        unsigned short _payload_unit_start_indicator:1;// 3 payload_unit_start_indicator 1bit 负载单元开始标志（packet不满188字节时需填充）
        unsigned short _transport_priority:1;// 4 transport_priority 1bit 传输优先级标志（1：优先级高）
        unsigned short _PID:13;// 5 PID 13bits Packet ID号码，唯一的号码对应不同的包
        unsigned char _transport_scrambling_control:2;// 6 transport_scrambling_control 2bits 加密标志（00：未加密；其他表示已加密）
        unsigned char _adaptation_field_control:2;// 7 adaptation_field_control 2bits 自适应控制 01仅含有效负载，10仅含调整字段，11含有调整字段和有效负载。为00解码器不进行处理
        unsigned char _continuity_counter:4;// 8 continuity_counter 4bits 包递增计数器 范围0-15
        }dat;
    }feild;
    std::string dump(){
        std::stringstream ss;
        return ss.str();
    }
};

struct TsPesHdr{
    uint32_t m_packet_start_code_prefix=0x000001;
    uint8_t m_stream_id = 0;
    uint16_t m_PES_packet_length = 0;


    uint8_t m_PES_scrambling_control = 0;
    uint8_t m_PES_priority = 0;
    uint8_t m_data_alignment_indicator = 0;
    uint8_t m_copyright = 0;
    uint8_t m_original_or_copy = 0;

    uint8_t m_PTS_DTS_flags = 0;
    uint8_t m_ESCR_flag = 0;
    uint8_t m_ES_rate_flag = 0;
    uint8_t m_DSM_trick_mode_flag = 0;
    uint8_t m_additional_copy_info_flag = 0;
    uint8_t m_PES_CRC_flag = 0;
    uint8_t m_PES_extension_flag = 0;
    uint8_t m_PES_header_data_length = 0;

    uint64_t m_dts=0;
    uint64_t m_pts=0;

    int genFrame(bool _bVideo, uint8_t* _buf){

        auto writeTsFuc = [](uint8_t *data, uint8_t flag, int64_t ts) {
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
        };

        uint8_t *p = _buf;
        int idx=0;
        p[idx++] = m_packet_start_code_prefix>>16;
        p[idx++] = m_packet_start_code_prefix>>8;
        p[idx++] = m_packet_start_code_prefix;
        //3
        p[idx++] = m_stream_id;
        //4
        p[idx++] = m_PES_packet_length>>8;
        //5
        p[idx++] = m_PES_packet_length;
        //6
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
        uint8_t& tmp7 = p[idx++];
        tmp7 = (m_PTS_DTS_flags << 6) & 0xC0;
        tmp7 |= (m_ESCR_flag << 5) & 0x20;
        tmp7 |= (m_ES_rate_flag << 4) & 0x10;
        tmp7 |= (m_DSM_trick_mode_flag << 3) & 0x08;
        tmp7 |= (m_additional_copy_info_flag << 2) & 0x04;
        tmp7 |= (m_PES_CRC_flag << 1) & 0x02;
        tmp7 |= m_PES_extension_flag & 0x01;
        //8
        p[idx++] = m_PES_header_data_length;
        //9
        uint8_t tmpflg = tmp7>>6;
        writeTsFuc(p+idx, tmpflg, m_pts);
        idx+= 5;//14
        if (_bVideo && (m_pts != m_dts)) {
            writeTsFuc(p+idx, 0x01, m_dts);
            idx += 5;//19
        }
        return idx;
    }


    uint8_t* m_datPtr=nullptr;
    int32_t m_datLen=0;

    std::string m_parseRe;
    int32_t parse(const uint8_t *_buf, int32_t leftLen_) {
        auto &p = _buf;
        int idx = 0;
        //packet_start_code_prefix 24 bslbf
        m_packet_start_code_prefix = (p[idx] << 16) | (p[idx + 1] << 8) | p[idx + 2];
        idx += 3;//3
        m_stream_id = p[idx]; //stream_id 8 uimsbf
        idx++;//4
        m_PES_packet_length =
            ((uint32_t)p[idx] << 8) | p[idx + 1]; //PES_packet_length 16 uimsbf
        idx += 2;//6
        if (0x00000001 != m_packet_start_code_prefix) {
            char stre[128];
            snprintf(
                stre, sizeof(stre),
                "packet_start_code_prefix:0x%08x error, and streamid:%d, pes packet length:%d",
                m_packet_start_code_prefix, m_stream_id, m_PES_packet_length);
            m_parseRe = stre;
            return 255;
        }

        if (m_stream_id != 188    //program_stream_map 1011 1100
            && m_stream_id != 190 //padding_stream 1011 1110
            && m_stream_id != 191 //private_stream_2 1011 1111
            && m_stream_id != 240 //ECM 1111 0000
            && m_stream_id != 241 //EMM 1111 0001
            && m_stream_id != 255 //program_stream_directory 1111 1111
            && m_stream_id != 242 //DSMCC_stream 1111 0010
            && m_stream_id != 248 //ITU-T Rec. H.222.1 type E stream 1111 1000
        ) {
            if (0x80 != (p[idx] & 0xc0)) {
                char error_sz[128];
                snprintf(error_sz, sizeof(error_sz),
                         "the first 2 bits:0x%02x error, it must be 0x80.", (p[idx] & 0xc0));
                m_parseRe = error_sz;
                return 255;
            }

            // LOG_HEX(p+idx, 16, "test_dts11======================");

            //skip 2bits//'10' 2 bslbf
            m_PES_scrambling_control = (p[idx] & 30) >> 4; //PES_scrambling_control 2 bslbf
            m_PES_priority = (p[idx] & 0x08) >> 3; //PES_priority 1 bslbf
            m_data_alignment_indicator =
                (p[idx] & 0x04) >> 2; //data_alignment_indicator 1 bslbf
            m_copyright = (p[idx] & 0x02) >> 1; //copyright 1 bslbf
            m_original_or_copy = (p[idx] & 0x01); //original_or_copy 1 bslbf
            idx++;//7
            m_PTS_DTS_flags = (p[idx] & 0xC0) >> 6;       //PTS_DTS_flags 2 bslbf
            m_ESCR_flag = (p[idx] & 0x20) >> 5;           // ESCR_flag 1 bslbf
            m_ES_rate_flag = (p[idx] & 0x10) >> 4;        //ES_rate_flag 1 bslbf
            m_DSM_trick_mode_flag = (p[idx] & 0x08) >> 3; //DSM_trick_mode_flag 1 bslbf
            m_additional_copy_info_flag =(p[idx] & 0x04) >> 2; //additional_copy_info_flag 1 bslbf
            m_PES_CRC_flag = (p[idx] & 0x02) >> 1;  //PES_CRC_flag 1 bslbf
            m_PES_extension_flag = (p[idx] & 0x01); //PES_extension_flag 1 bslbf
            idx++;//8
            m_PES_header_data_length = p[idx]; //PES_header_data_length 8 uimsbf
            idx++;//9

            if (m_PTS_DTS_flags == 2) {
                // skip 4 bits '0010' 4 bslbf
                // PTS [32..30] 3 bslbf
                // marker_bit 1 bslbf
                // PTS [29..15] 15 bslbf
                // marker_bit 1 bslbf
                // PTS [14..0] 15 bslbf
                // marker_bit 1 bslbf
                m_pts = (((p[idx] >> 1) & 0x07) << 30) | (p[idx + 1] << 22)
                        | (((p[idx + 2] >> 1) & 0x7F) << 15) | (p[idx + 3] << 7)
                        | ((p[idx + 4] >> 1) & 0x7F);
                // LOG_HEX(p+idx, 16, "test_dts======================");
                idx += 5;
            }
            if (m_PTS_DTS_flags == 3) {
                // '0011' 4 bslbf
                // PTS [32..30] 3 bslbf
                // marker_bit 1 bslbf
                //PTS [29..15] 15 bslbf
                //marker_bit 1 bslbf
                // PTS [14..0] 15 bslbf
                // marker_bit 1 bslbf
                m_pts = (((p[idx] >> 1) & 0x07) << 30) | (p[idx + 1] << 22)
                        | (((p[idx + 2] >> 1) & 0x7F) << 15) | (p[idx + 3] << 7)
                        | ((p[idx + 4] >> 1) & 0x7F);
                idx += 5;
                // '0001' 4 bslbf
                // DTS [32..30] 3 bslbf
                // marker_bit 1 bslbf
                // DTS [29..15] 15 bslbf
                // marker_bit 1 bslbf
                // DTS [14..0] 15 bslbf
                // marker_bit 1 bslbf
                m_dts = (((p[idx] >> 1) & 0x07) << 30) | (p[idx + 1] << 22)
                        | (((p[idx + 2] >> 1) & 0x7F) << 15) | (p[idx + 3] << 7)
                        | ((p[idx + 4] >> 1) & 0x7F);
                idx += 5;
            }
            if (m_ESCR_flag == 1) {
                // reserved 2 bslbf
                // ESCR_base[32..30] 3 bslbf
                // marker_bit 1 bslbf
                // ESCR_base[29..15] 15 bslbf
                // marker_bit 1 bslbf
                // ESCR_base[14..0] 15 bslbf
                // marker_bit 1 bslbf
                // ESCR_extension 9 uimsbf
                // marker_bit 1 bslbf
                uint64_t ESCR_base = ((((uint64_t)p[idx] >> 3) & 0x07) << 30)
                                     | (((uint64_t)p[idx] & 0x03) << 28)
                                     | ((uint64_t)p[idx + 1] << 20)
                                     | ((((uint64_t)p[idx + 2] >> 3) & 0x1F) << 15)
                                     | (((uint64_t)p[idx + 2] & 0x3) << 13)
                                     | ((uint64_t)p[idx + 3] << 5) | ((p[idx + 4] >> 3) & 0x1F);
                int ESCR_extension = ((p[idx + 4] & 0x03) << 7) | ((p[idx + 5] >> 1) & 0x7F);
                (void)ESCR_base;
                (void)ESCR_extension;
                idx += 6;
            }
            if (m_ES_rate_flag == 1) {
                // marker_bit 1 bslbf
                // ES_rate 22 uimsbf
                // marker_bit 1 bslbf
                int ES_rate =
                    (p[idx] & 0x7F) << 15 | (p[idx + 1]) << 7 | (p[idx + 2] & 0x7F) >> 1;
                (void)ES_rate;
                idx += 3;
            }
            if (m_DSM_trick_mode_flag == 1) {                  // ignore
                int trick_mode_control = (p[idx] & 0xE0) >> 5; //trick_mode_control 3 uimsbf
                if (trick_mode_control == 0 /*fast_forward*/) {
                    // field_id 2 bslbf
                    // intra_slice_refresh 1 bslbf
                    // frequency_truncation 2 bslbf
                }
                else if (trick_mode_control == 1 /*slow_motion*/) {
                    //rep_cntrl 5 uimsbf
                }
                else if (trick_mode_control == 2 /*freeze_frame*/) {
                    // field_id 2 uimsbf
                    // reserved 3 bslbf
                }
                else if (trick_mode_control == 3 /*fast_reverse*/) {
                    // field_id 2 bslbf
                    // intra_slice_refresh 1 bslbf
                    // frequency_truncation 2 bslbf
                }
                else if (trick_mode_control == 4 /*slow_reverse*/) {
                    // rep_cntrl 5 uimsbf
                }
                else {
                    //reserved 5 bslbf
                }
                idx++;
            }
            if (m_additional_copy_info_flag == 1) { // ignore
                // marker_bit 1 bslbf
                // additional_copy_info 7 bslbf
                idx++;
            }
            if (m_PES_CRC_flag == 1) { // ignore
                // previous_PES_packet_CRC 16 bslbf
                idx += 2;
            }
            if (m_PES_extension_flag == 1) { // ignore
                int PES_private_data_flag =
                    (p[idx] & 0x80) >> 7; // PES_private_data_flag 1 bslbf
                int pack_header_field_flag =
                    (p[idx] & 0x40) >> 6; // pack_header_field_flag 1 bslbf
                int program_packet_sequence_counter_flag =
                    (p[idx] & 0x20) >> 5; // program_packet_sequence_counter_flag 1 bslbf
                int P_STD_buffer_flag = (p[idx] & 0x10) >> 4; // P-STD_buffer_flag 1 bslbf
                // reserved 3 bslbf
                int PES_extension_flag_2 = (p[idx] & 0x01); // PES_extension_flag_2 1 bslbf
                idx++;

                if (PES_private_data_flag == 1) {
                    // PES_private_data 128 bslbf
                    idx += 16;
                }
                if (pack_header_field_flag == 1) {
                    // pack_field_length 8 uimsbf
                    // pack_header()
                }
                if (program_packet_sequence_counter_flag == 1) {
                    // marker_bit 1 bslbf
                    // program_packet_sequence_counter 7 uimsbf
                    // marker_bit 1 bslbf
                    // MPEG1_MPEG2_identifier 1 bslbf
                    // original_stuff_length 6 uimsbf
                    idx += 2;
                }
                if (P_STD_buffer_flag == 1) {
                    // '01' 2 bslbf
                    // P-STD_buffer_scale 1 bslbf
                    // P-STD_buffer_size 13 uimsbf
                    idx += 2;
                }
                if (PES_extension_flag_2 == 1) {
                    // marker_bit 1 bslbf
                    int PES_extension_field_length =
                        (p[idx] & 0x7F); // PES_extension_field_length 7 uimsbf
                    idx++;
                    for (int i = 0; i < PES_extension_field_length; i++) {
                        // reserved 8 bslbf
                        idx++;
                    }
                }
            }

            //        for (int i = 0; i < N1; i++) {
            //stuffing_byte 8 bslbf
            //            rpos++;
            //        }
            //        for (int i = 0; i < N2; i++) {
            //PES_packet_data_byte 8 bslbf
            //        rpos++;
            //        }
            m_datPtr = (uint8_t *)p + idx;
            m_datLen = 188 - (leftLen_ + idx);
        }
        else if (m_stream_id == 188    //program_stream_map 1011 1100 BC
                 || m_stream_id == 191 //private_stream_2 1011 1111 BF
                 || m_stream_id == 240 //ECM 1111 0000 F0
                 || m_stream_id == 241 //EMM 1111 0001 F1
                 || m_stream_id == 255 //program_stream_directory 1111 1111 FF
                 || m_stream_id == 242 //DSMCC_stream 1111 0010 F2
                 || m_stream_id == 248 //ITU-T Rec. H.222.1 type E stream 1111 1000 F8
        ) {
            //        for (i = 0; i < PES_packet_length; i++) {
            //PES_packet_data_byte 8 bslbf
            //         rpos++;
            //        }
            m_datPtr = (uint8_t *)p + idx;
            m_datLen = 188 - (leftLen_ + idx);
            //fwrite(p, 1, 188-(npos+rpos), fd);
        }
        else if (m_stream_id == 190 //padding_stream 1011 1110
        ) {
            //        for (i = 0; i < PES_packet_length; i++) {
            // padding_byte 8 bslbf
            //            rpos++;
            m_datPtr = (uint8_t *)p + idx;
            m_datLen = 188 - (leftLen_ + idx);
            //        }
        }
        // if (1) { LOG_I("parse_pes_hdr=cnt=%d=%s", g_demuxPesCnt++, tsPesHdr.dump().c_str()); }
        return idx;
    }

    std::string dump(bool _bAuto=true){
        std::stringstream ss;
        const std::string eleEndStr=",";
        const std::string eleLineStr="\n";
        ss << "packet_start_code_prefix=" << std::hex << std::setw(6) << std::setfill('0') << m_packet_start_code_prefix << eleEndStr;
        ss << "stream_id=" << std::dec << static_cast<int>(m_stream_id) << eleEndStr;
        ss << eleLineStr;
        ss << "PES_packet_length=" << static_cast<int>(m_PES_packet_length) << eleEndStr;
        ss << "PES_scrambling_control=" << static_cast<int>(m_PES_scrambling_control) << eleEndStr;
        ss << "PES_priority=" << static_cast<int>(m_PES_priority) << eleEndStr;
        ss << "data_alignment_indicator=" << static_cast<int>(m_data_alignment_indicator) << eleEndStr;
        ss << "copyright=" << static_cast<int>(m_copyright) << eleEndStr;
        ss << "original_or_copy=" << static_cast<int>(m_original_or_copy) << eleEndStr;
        ss << eleLineStr;
        ss << "PTS_DTS_flags=" << static_cast<int>(m_PTS_DTS_flags) << eleEndStr;
        ss << "ESCR_flag=" << static_cast<int>(m_ESCR_flag) << eleEndStr;
        ss << "ES_rate_flag=" << static_cast<int>(m_ES_rate_flag) << eleEndStr;
        ss << "DSM_trick_mode_flag=" << static_cast<int>(m_DSM_trick_mode_flag) << eleEndStr;
        ss << "additional_copy_info_flag=" << static_cast<int>(m_additional_copy_info_flag) << eleEndStr;
        ss << "PES_CRC_flag=" << static_cast<int>(m_PES_CRC_flag) << eleEndStr;
        ss <<eleLineStr;
        ss << "PES_extension_flag=" << static_cast<int>(m_PES_extension_flag) << eleEndStr;
        ss << "PES_header_data_length=" << static_cast<int>(m_PES_header_data_length) << eleEndStr;
        ss << "pts=" << m_pts << eleEndStr;
        ss << "dts=" << m_dts << eleEndStr;
        return ss.str();
    }
};



/*
PES header layout (ISO/IEC 13818-1), see TsPesHdr below:
- start code prefix (3 bytes) 0x000001, stream_id (1 byte)
- PES_packet_length (2 bytes)
- flags byte: '10' + scrambling(2) + priority + alignment + copyright + original
- flags byte: PTS_DTS_flags(2) + ESCR_flag + ES_rate_flag + DSM_trick_mode_flag
  + additional_copy_info_flag + PES_CRC_flag + PES_extension_flag
- PES_header_data_length (1 byte), then optional PTS/DTS (5 bytes each)
*/




void makeBufLogDat(std::stringstream& ss, const uint8_t* _buf, int _len, std::string _desc="");
void writeDbgBuf(const std::string& _filename, const uint8_t* _buf, int _len, std::string _desc="");

}
}
#endif