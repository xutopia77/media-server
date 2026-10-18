#ifndef MEDIA_SERVER_CONFIG_H
#define MEDIA_SERVER_CONFIG_H

#include "json.hpp"
#include "logger.hpp"

#include <cstdint>
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <sstream>

using json = nlohmann::json;

#define WEBRTC_UDP_PORT 7000
#define RTMP_DEF_PORT 1935
#define HTTPFLV_DEF_PORT 8080
#define HTTPAPI_DEF_PORT 8090
#define WEBSOCKET_DEF_PORT 12000
#define HLS_MPEGTS_DEF_DURATION 5000 //ms
#define HLS_DEF_PATH "./hls"

#define CONFIG_DATA_BUFFER (30 * 1000)

class WebrtcConfig {
public:
    std::string dump() {
        std::stringstream ss;
        ss << "webrtc config:\r\n";
        ss << "  enable: " << webrtc_enable << "\r\n";
        ss << "  tls key: " << tls_key << "\r\n";
        ss << "  tls cert: " << tls_cert << "\r\n";
        ss << "  webrtc udp: " << udp_port << "\r\n";
        ss << "  candidate ip: " << candidate_ip << "\r\n";
        ss << "  rtmp2rtc: " << rtmp2rtc_enable << "\r\n";
        ss << "  rtc2rtmp: " << rtc2rtmp_enable << "\r\n";
        return ss.str();
    }

public:
    bool webrtc_enable = false;
    std::string tls_key;
    std::string tls_cert;
    bool ssl_enable = false;
    uint16_t udp_port = WEBRTC_UDP_PORT;
    std::string candidate_ip;
    bool rtmp2rtc_enable = false;
    bool rtc2rtmp_enable = false;
    bool file2rtc_enable = false;
};

class RtmpRelayConfig {
public:
    bool enable = false;
    std::string relay_host;
public:
    std::string dump() {
        std::stringstream ss;
        ss << "  rtmp relay:" << this->enable << "\r\n";
        ss << "  rtmp host:" << this->relay_host << "\r\n";
        return ss.str();
    }
};

class RtmpConfig {
public:
    bool rtmp_enable = false;
    uint16_t listen_port = RTMP_DEF_PORT;
    bool gop_cache = true;
    RtmpRelayConfig RtmpRelay;
public:
    std::string dump() {
        std::stringstream ss;
        ss << "rtmp config:\r\n";
        ss << "  enable: " << rtmp_enable << "\r\n";
        ss << "  port: " << listen_port << "\r\n";
        ss << "  gop cache: " << gop_cache << "\r\n";
        ss << RtmpRelay.dump();
        return ss.str();
    }
};

class HttpflvConfig {
public:
    std::string dump() {
        std::stringstream ss;
        ss << "httpflv config:\n";
        ss << "  enable: " << enable        << "\n";
        ss << "  ssl:" << ssl_enable        << "\n";
        ss << "  cert_file:" << cert_file   << "\n";
        ss << "  key_file:" << key_file     << "\n";
        ss << "  port: " << listen_port     << "\n";
        ss << "  file_path: " << file_path  << "\n";
        return ss.str();
    }

public:
    bool enable = false;
    bool ssl_enable = false;
    std::string cert_file;
    std::string key_file;
    uint16_t listen_port = HTTPFLV_DEF_PORT;
    std::string file_path = "./data/in";
};

class HlsConfig {
public:
    std::string dump() {
        std::stringstream ss;
        ss << "hls config:\r\n";
        ss << "  enable: " << hls_enable << "\r\n";
        ss << "  mpegts duration: " << ts_duration << "\r\n";
        ss << "  hls path: " << hls_path << "\r\n";
        return ss.str();
    }
public:
    bool hls_enable = false;
    int ts_duration = HLS_MPEGTS_DEF_DURATION;
    std::string hls_path = HLS_DEF_PATH;
};

class WsConfig {
public:
    std::string dump() {
        std::stringstream ss;
        ss << "websocket config:\r\n";
        ss << "  enable: " << enable << "\r\n";
        ss << "  port: " << listen_port << "\r\n";
        return ss.str();
    }
public:
    bool enable = false;
    uint16_t listen_port = WEBSOCKET_DEF_PORT;
};

class HttpApiConfig {
public:
    bool enable = false;
    bool ssl_enable = false;
    std::string cert_file;
    std::string key_file;
    uint16_t listen_port = HTTPAPI_DEF_PORT;
    uint16_t ssl_listen_port = HTTPAPI_DEF_PORT + 1;

public:
    std::string dump() {
        std::stringstream ss;
        ss << "http api config:\r\n";
        ss << "  enable: " << enable << "\r\n";
        ss << "  ssl:" << ssl_enable << "\r\n";
        ss << "  cert_file:" << cert_file << "\r\n";
        ss << "  key_file:" << key_file << "\r\n";
        ss << "  port: " << listen_port << "\r\n";
        return ss.str();
    }
};

class FilePlayConfig {
public:
    std::string dump() {
        std::stringstream ss;
        ss << "flie play config:\r\n";
        ss << "  enable: " << fileplay_enable << "\r\n";
        ss << "  filename:" << filename << "\r\n";
        return ss.str();
    }
public:
    bool fileplay_enable = false;
    std::string filename;
};

#if _X_SUP_GB_
struct GbCliCfg{
    bool enable=false;
    uint16_t listen_port=5061;
    std::string type="TCP";//UDP  TCP  TLS  DTLS
    std::string sip_id = "34020000002000000002";
    std::string sip_pwd = "123456789";
    std::string srv_ip="0.0.0.0";
    uint16_t srv_port = 5060;
    std::string srv_sip_id = "34020000002000000001";
    std::string srv_sip_host = "3402000000";
    std::string src_file = "";
    std::string dump() {
        std::stringstream ss;
        ss << "gb cli config:\r\n";
        ss << "  enable: " << enable << "\r\n";
        ss << "  type:" << type << "\r\n";
        ss << "  listen_port:" << listen_port << "\r\n";
        ss << "  sip_id:" << sip_id << "\r\n";
        ss << "  sip_pwd:" << sip_pwd << "\r\n";
        ss << "  srv_ip: " << srv_ip << "\r\n";
        ss << "  srv_port: " << srv_port << "\r\n";
        ss << "  srv_sip_id: " << srv_sip_id << "\r\n";
        ss << "  srv_sip_host: " << srv_sip_host << "\r\n";
        ss << "  src_file: " << src_file << "\r\n";
        return ss.str();
    }
};

struct GbSrvCfg{
    bool enable=false;
    uint16_t listen_port=5060;
    std::string type="TCP";//UDP  TCP  TLS  DTLS
    std::string sip_id = "34020000002000000001";
    std::string sip_pwd = "123456789";
    std::string srv_ip="0.0.0.0";
    std::string media_transport="";//UDP TCP
    std::string tcp_module="";//ACTIVE PASSIVE
    uint16_t rtp_port=0;
    std::string dump() {
        std::stringstream ss;
        ss << "gb srv config:\r\n";
        ss << "  enable: " << enable << "\r\n";
        ss << "  type:" << type << "\r\n";
        ss << "  listen_port:" << listen_port << "\r\n";
        ss << "  sip_id:" << sip_id << "\r\n";
        ss << "  sip_pwd:" << sip_pwd << "\r\n";
        ss << "  srv_ip: " << srv_ip << "\r\n";
        return ss.str();
    }
};
#endif

struct LogCfg{
    std::string level_str; //"error","info", "warning"
    std::string file;
    enum LOGGER_LEVEL level = LOGGER_INFO_LEVEL;
    bool console_enable=false;
    std::string dummp(){
        std::stringstream ss;
        ss << "log cfg:\n";
        ss << "  level:" << level_str<<"\n";
        ss << "  log file:" << file<<"\n";
        ss << "  b console:" << console_enable<<"\n";
        return ss.str();
    }
};

struct UtilCfg{
    bool enable_dbg_data_wr = false;
    std::string local_ip;
};

// Feature switches for the web UI (exposed via GET /capabilities).
// Defaults are conservative: GB features off, debug UI on.
class CapabilityConfig {
public:
    std::string dump() {
        std::stringstream ss;
        ss << "capability config:\r\n";
        ss << "  gb: " << gb << "\r\n";
        ss << "  gb_device: " << gb_device << "\r\n";
        ss << "  debug: " << debug << "\r\n";
        return ss.str();
    }
public:
    bool gb = false;
    bool gb_device = false;
    bool debug = true;
};

class Config {
public:
    LogCfg log;
    HttpApiConfig httpapi;
    FilePlayConfig fileplay;
    RtmpConfig rtmp;
    HttpflvConfig httpflv;
    HlsConfig hls;
    WebrtcConfig webrtc;
    WsConfig websocket;
    CapabilityConfig capability;
#if _X_SUP_GB_
    GbCliCfg gbcli;
    GbSrvCfg gbsrv;
#endif
    UtilCfg util;
public:
    bool load(const std::string &conf_file);
    std::string dump() {
        std::stringstream ss;
        ss << log.dummp();
        ss << rtmp.dump();
        ss << httpflv.dump();
        ss << hls.dump();
        ss << httpapi.dump();
        ss << webrtc.dump();
        ss << websocket.dump();
        ss << capability.dump();
#if _X_SUP_GB_
        ss << gbcli.dump();
        ss << gbsrv.dump();
#endif
        return ss.str();
    }

public:
    static int mpegts_duration();
    static bool websocket_is_enable();
    static uint16_t websocket_port();

private:

};

extern std::shared_ptr<Config> g_cfg;

#endif
