#ifndef SDP_ANALYZE_HPP
#define SDP_ANALYZE_HPP
#include "sdptransform.hpp"
#include <string>
#include <sstream>
namespace nsMedia {

class SdpAnalyze
{
public:
    SdpAnalyze();
    ~SdpAnalyze();

public:
    json parse(const std::string& sdp_str);
    std::string encode(json& sdp_json);

    json get_sdpjson() {return m_sdp_json;}
    std::string get_sdp_string() {return m_sdp;}

private:
    json m_sdp_json;
    std::string m_sdp;
};
}
#endif //SDP_ANALYZE_HPP