#include "SdpAnalyze.hpp"
#include "logger.hpp"
namespace nsMedia {

SdpAnalyze::SdpAnalyze() {

}

SdpAnalyze::~SdpAnalyze() {

}

json SdpAnalyze::parse(const std::string& sdp_str) {
    m_sdp_json = sdptransform::parse(sdp_str);
    return m_sdp_json;
}

std::string SdpAnalyze::encode(json& sdp_json) {
    std::string sdp_str = sdptransform::write(sdp_json);
    return sdp_str;
}
}