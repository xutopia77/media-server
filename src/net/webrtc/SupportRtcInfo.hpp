#ifndef SUPPORT_RTC_INFO_HPP
#define SUPPORT_RTC_INFO_HPP

#include "RtcMediaInfo.hpp"
#include "sdptransform.hpp"
namespace nsMedia {

void get_support_rtc_media(const RtcMediaInfo& input, RtcMediaInfo& support_rtc_media);
void rtc_media_info_to_json(const RtcMediaInfo& input, json& sdp_json);
// Encode a negotiated media info back into an SDP answer string:
// rtc_media_info_to_json + SdpAnalyze::encode.
std::string rtc_media_info_2_sdp(const RtcMediaInfo& input);
}
#endif