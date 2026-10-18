
#include "Aac.h"
#include <cstdint>
#include <string.h>

/**
 * @brief adts头转换进buf
 * 
 * @param[buf] buf  7个字节的长度
 * @param[buf] adtsHdrPtr  
 * 
 */


void AdtsHeader::convertHeader2Buf(uint8_t* buf ){
    const AdtsHeader* h = this;
    adts_set_sync(buf,h->syncword);
    adts_set_id(buf,h->id);
    adts_set_layer(buf,h->layer);
    adts_set_protection_absent(buf,h->protectionAbsent);
    adts_set_profile(buf,h->profile);
    adts_set_sampling_freq(buf,h->samplingFreqIndex);
    adts_set_private_bit(buf,h->privateBit);
    adts_set_channels(buf,h->channelCfg);
    adts_set_copy(buf,h->originalCopy);
    adts_set_home(buf,h->home);
    adts_set_cp_id(buf,h->copyrightIdentificationBit,h->copyrightIdentificationStart);
    adts_set_length(buf,h->aacFrameLength);
    adts_set_fullness(buf,h->adtsBufferFullness);
    adts_set_num_blocks(buf,h->numberOfRawDataBlockInFrame);
}

bool AdtsHeader::getHeaderFromBuf( const uint8_t* buf){
    AdtsHeader* adtsHdrPtr = this;
    memset(adtsHdrPtr,0,sizeof(*adtsHdrPtr));

    if ((buf[0] == 0xFF)&&((buf[1] & 0xF0) == 0xF0)){
        adtsHdrPtr->id = ((unsigned int) buf[1] & 0x08) >> 3;
        adtsHdrPtr->layer = ((unsigned int) buf[1] & 0x06) >> 1;
        adtsHdrPtr->protectionAbsent = (unsigned int) buf[1] & 0x01;
        adtsHdrPtr->profile = ((unsigned int) buf[2] & 0xc0) >> 6;
        adtsHdrPtr->samplingFreqIndex = ((unsigned int) buf[2] & 0x3c) >> 2;
        adtsHdrPtr->privateBit = ((unsigned int) buf[2] & 0x02) >> 1;
        adtsHdrPtr->channelCfg = ((((unsigned int) buf[2] & 0x01) << 2) | (((unsigned int) buf[3] & 0xc0) >> 6));
        adtsHdrPtr->originalCopy = ((unsigned int) buf[3] & 0x20) >> 5;
        adtsHdrPtr->home = ((unsigned int) buf[3] & 0x10) >> 4;
        adtsHdrPtr->copyrightIdentificationBit = ((unsigned int) buf[3] & 0x08) >> 3;
        adtsHdrPtr->copyrightIdentificationStart = (unsigned int) buf[3] & 0x04 >> 2;
        adtsHdrPtr->aacFrameLength = (((((unsigned int) buf[3]) & 0x03) << 11) |
                                (((unsigned int)buf[4] & 0xFF) << 3) |
                                    ((unsigned int)buf[5] & 0xE0) >> 5) ;
        adtsHdrPtr->adtsBufferFullness = (((unsigned int) buf[5] & 0x1f) << 6 |
                                        ((unsigned int) buf[6] & 0xfc) >> 2);
        adtsHdrPtr->numberOfRawDataBlockInFrame = ((unsigned int) buf[6] & 0x03);

        return true;
    }
    else{
        return false;
    }
}

bool AdtsHeader::parse(const uint8_t* _buf){
    return getHeaderFromBuf(_buf);
}

std::string AdtsHeader::dump(){
	char buf[512]={0};
	sprintf(buf, "syncword=0x%x, id=%d, layer=%d"
    ", protectionAbsent=%d, profile=%d, samplingFreqIndex=%d"
    ", privateBit=%d, channelCfg=%d, originalCopy=%d"
    ", home=%d, copyrightIdentificationBit=%d, copyrightIdentificationStart=%d"
    ", aacFrameLength=%d, adtsBufferFullness=%d, numberOfRawDataBlockInFrame=%d",\
		this->syncword,
        this->id,
        this->layer,
		this->protectionAbsent,
		this->profile,
		this->samplingFreqIndex,
		this->privateBit,
		this->channelCfg,
		this->originalCopy,
		this->home,
		this->copyrightIdentificationBit,
		this->copyrightIdentificationStart,
		this->aacFrameLength,
		this->adtsBufferFullness,
		this->numberOfRawDataBlockInFrame
	);

	std::string str = buf;
	return str;    
}

