
#ifndef _AAC_H
#define _AAC_H

#include <string>
#include <stdint.h>
#include "bitstream/aac.h"

struct AdtsHeader{
    unsigned int syncword;                     //       12 bit 同步字 '1111 1111 1111'，说明一个ADTS帧的开始
    unsigned int id;                           //13		1 bit MPEG 标示符， 0 for MPEG-4，1 for MPEG-2
    unsigned int layer;                        //15		2 bit 总是'00'
    unsigned int protectionAbsent;             //16		1 bit 1表示没有crc，0表示有crc
    unsigned int profile;                      //18[2]	2 bit 表示使用哪个级别的AAC
    unsigned int samplingFreqIndex;            //22		4 bit 表示使用的采样频率
    unsigned int privateBit;                   //23		1 bit//私有位，编码时设置为0，解码时忽略
    unsigned int channelCfg;                   //26		3 bit 表示声道数
    unsigned int originalCopy;                 //27		1 bit //编码时设置为0，解码时忽略
    unsigned int home;                         //28		1 bit //编码时设置为0，解码时忽略
    /*下面的为改变的参数即每一帧都不同*/
    unsigned int copyrightIdentificationBit;   //29		1 bit//编码时设置为0，解码时忽略
    unsigned int copyrightIdentificationStart; //30		1 bit//编码时设置为0，解码时忽略
    uint16_t aacFrameLength;               //43		13 bit 一个ADTS帧的长度包括ADTS头和AAC原始流
    uint16_t adtsBufferFullness;           //54		11 bit 0x7FF 说明是码率可变的码流

    /* number_of_raw_data_blocks_in_frame
            * 表示ADTS帧中有number_of_raw_data_blocks_in_frame + 1个AAC原始帧
            * 所以说number_of_raw_data_blocks_in_frame == 0 
            * 表示说ADTS帧中有一个AAC数据块并不是说没有。(一个AAC原始帧包含一段时间内1024个采样及相关数据)
            */
    uint8_t numberOfRawDataBlockInFrame; 	//56	2 bit

    std::string dump();
    void convertHeader2Buf(uint8_t* buf);
    bool getHeaderFromBuf( const uint8_t* buf);
    bool parse(const uint8_t* _buf);
};

#endif
