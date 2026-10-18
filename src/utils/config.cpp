#include "config.hpp"
#include "json.hpp"
#include "logger.hpp"
#include <cstdint>
#include <memory>
#include <stdio.h>
#include <iostream>

namespace nsCfg {

using json = nlohmann::json;

// Get a mandatory item from a json section object, fail the whole load if missing.
#define _CFG_GET_ITEM_BOOL_(_name, _value_item)                                                                     \
    do {                                                                                                             \
        auto item_iter = json_object.find(_name);                                                                    \
        if (item_iter == json_object.end()) {                                                                        \
            LOG_W("not find cfg %s", _name);                                                                         \
            return false;                                                                                            \
        }                                                                                                            \
        _value_item = item_iter->get<bool>();                                                                        \
    } while (0)
#define _CFG_GET_ITEM_STRING_(_name, _value_item)                                                                   \
    do {                                                                                                             \
        auto item_iter = json_object.find(_name);                                                                    \
        if (item_iter == json_object.end()) {                                                                        \
            LOG_W("not find cfg %s", _name);                                                                         \
            return false;                                                                                            \
        }                                                                                                            \
        _value_item = item_iter->get<std::string>();                                                                 \
    } while (0)
#define _CFG_GET_ITEM_INT_(_name, _value_item)                                                                      \
    do {                                                                                                             \
        auto item_iter = json_object.find(_name);                                                                    \
        if (item_iter == json_object.end()) {                                                                        \
            LOG_W("not find cfg %s", _name);                                                                         \
            return false;                                                                                            \
        }                                                                                                            \
        _value_item = item_iter->get<int>();                                                                         \
    } while (0)

class ConfigLoader {
public:
    explicit ConfigLoader(Config* _cfg) : m_cfg(_cfg) {}
    bool load(const std::string& conf_file);
    bool init(uint8_t* data, size_t len);

private:
    bool init_log(json& json_object);
    bool init_rtmp(json& json_object);
    bool init_hls(json& json_object);
    bool init_capability(json& json_object);

private:
    Config* m_cfg = nullptr;
};

bool ConfigLoader::load(const std::string& conf_file) {
    FILE* fh_p = fopen(conf_file.c_str(), "r");
    if (!fh_p) {
        std::cout << "open file:" << conf_file << " error\r\n";
        return false;
    }
    char* buf = new char[CONFIG_DATA_BUFFER]();
    size_t n = fread(buf, 1, CONFIG_DATA_BUFFER, fh_p);
    fclose(fh_p);
    if (n <= 0) {
        std::cout << "read file error:" << n << "\r\n";
        delete[] buf;
        return false;
    }
    bool bRe = init((uint8_t*)buf, n);
    delete[] buf;
    return bRe;
}

bool ConfigLoader::init(uint8_t* data, size_t len) {
    try {
        auto data_json = json::parse(data, data + len);

        {
            auto& utilcfg = m_cfg->util;
            auto json_iter = data_json.find("util");
            if (json_iter != data_json.end()) {
                auto& json_object = *json_iter;
                _CFG_GET_ITEM_BOOL_("enable_dbg_data_wr", utilcfg.enable_dbg_data_wr);
                _CFG_GET_ITEM_STRING_("local_ip", utilcfg.local_ip);
            }
        }

        {
            auto log_iter = data_json.find("log");
            if (log_iter != data_json.end() && !init_log(*log_iter)) {
                std::cout << "init log config error"
                          << "\r\n";
                return false;
            }
        }

        {
            auto rtmp_iter = data_json.find("rtmp");
            if (rtmp_iter != data_json.end() && !init_rtmp(*rtmp_iter)) {
                std::cout << "init rtmp config error"
                          << "\r\n";
                return false;
            }
        }

        {
            auto& fileplay = m_cfg->fileplay;
            auto json_iter = data_json.find("fileplay");
            if (json_iter != data_json.end()) {
                auto& json_object = *json_iter;
                _CFG_GET_ITEM_BOOL_("enable", fileplay.fileplay_enable);
                _CFG_GET_ITEM_STRING_("filename", fileplay.filename);
            }
        }

        {
            auto& httpflv = m_cfg->httpflv;
            auto json_iter = data_json.find("httpflv");
            if (json_iter != data_json.end()) {
                auto& json_object = *json_iter;
                _CFG_GET_ITEM_BOOL_("enable", httpflv.enable);
                _CFG_GET_ITEM_INT_("listen", httpflv.listen_port);
                _CFG_GET_ITEM_BOOL_("ssl_enable", httpflv.ssl_enable);
                _CFG_GET_ITEM_STRING_("key_file", httpflv.key_file);
                _CFG_GET_ITEM_STRING_("cert_file", httpflv.cert_file);
                _CFG_GET_ITEM_STRING_("file_path", httpflv.file_path);
            }
        }

        {
            auto& httpapi = m_cfg->httpapi;
            auto json_iter = data_json.find("httpapi");
            if (json_iter != data_json.end()) {
                auto& json_object = *json_iter;
                _CFG_GET_ITEM_BOOL_("enable", httpapi.enable);
                _CFG_GET_ITEM_INT_("listen", httpapi.listen_port);
                _CFG_GET_ITEM_INT_("listen_ssl", httpapi.ssl_listen_port);
                _CFG_GET_ITEM_BOOL_("ssl_enable", httpapi.ssl_enable);
                _CFG_GET_ITEM_STRING_("key_file", httpapi.key_file);
                _CFG_GET_ITEM_STRING_("cert_file", httpapi.cert_file);
            }
        }

        {
            auto& websocket = m_cfg->websocket;
            auto json_iter = data_json.find("websocket");
            if (json_iter != data_json.end()) {
                auto& json_object = *json_iter;
                _CFG_GET_ITEM_BOOL_("enable", websocket.enable);
                _CFG_GET_ITEM_INT_("listen", websocket.listen_port);
            }
        }

        {
            auto hls_iter = data_json.find("hls");
            if (hls_iter != data_json.end() && !init_hls(*hls_iter)) {
                std::cout << "init hls config error"
                          << "\r\n";
                return false;
            }
        }

        {
            // Capability switches are all optional: a missing section or a
            // missing key keeps the conservative default in CapabilityConfig.
            auto capability_iter = data_json.find("capability");
            if (capability_iter != data_json.end() && !init_capability(*capability_iter)) {
                std::cout << "init capability config error"
                          << "\r\n";
                return false;
            }
        }

        {
            auto& webrtc = m_cfg->webrtc;
            auto json_iter = data_json.find("webrtc");
            if (json_iter != data_json.end()) {
                auto& json_object = *json_iter;
                _CFG_GET_ITEM_BOOL_("enable", webrtc.webrtc_enable);
                _CFG_GET_ITEM_INT_("udp_port", webrtc.udp_port);
                _CFG_GET_ITEM_BOOL_("ssl_enable", webrtc.ssl_enable);
                _CFG_GET_ITEM_STRING_("key_file", webrtc.tls_key);
                _CFG_GET_ITEM_STRING_("cert_file", webrtc.tls_cert);
                _CFG_GET_ITEM_STRING_("candidate_ip", webrtc.candidate_ip);
                _CFG_GET_ITEM_BOOL_("rtmp2rtc", webrtc.rtmp2rtc_enable);
                _CFG_GET_ITEM_BOOL_("rtc2rtmp", webrtc.rtc2rtmp_enable);
                _CFG_GET_ITEM_BOOL_("file2rtc", webrtc.file2rtc_enable);
            }
        }

#if _X_SUP_GB_
        {
            auto& gbcli = m_cfg->gbcli;
            auto json_iter = data_json.find("gbclient");
            if (json_iter != data_json.end()) {
                auto& json_object = *json_iter;
                _CFG_GET_ITEM_BOOL_("enable", gbcli.enable);
                _CFG_GET_ITEM_INT_("listen_port", gbcli.listen_port);
                _CFG_GET_ITEM_STRING_("type", gbcli.type);
                _CFG_GET_ITEM_STRING_("sip_id", gbcli.sip_id);
                _CFG_GET_ITEM_STRING_("sip_pwd", gbcli.sip_pwd);
                _CFG_GET_ITEM_STRING_("srv_ip", gbcli.srv_ip);
                _CFG_GET_ITEM_INT_("srv_port", gbcli.srv_port);
                _CFG_GET_ITEM_STRING_("srv_sip_id", gbcli.srv_sip_id);
                _CFG_GET_ITEM_STRING_("srv_sip_host", gbcli.srv_sip_host);
                _CFG_GET_ITEM_STRING_("src_file", gbcli.src_file);
            }
        }

        {
            auto& gbsrv = m_cfg->gbsrv;
            auto json_iter = data_json.find("gbserver");
            if (json_iter != data_json.end()) {
                auto& json_object = *json_iter;
                _CFG_GET_ITEM_BOOL_("enable", gbsrv.enable);
                _CFG_GET_ITEM_INT_("listen_port", gbsrv.listen_port);
                _CFG_GET_ITEM_STRING_("type", gbsrv.type);
                _CFG_GET_ITEM_STRING_("sip_id", gbsrv.sip_id);
                _CFG_GET_ITEM_STRING_("sip_pwd", gbsrv.sip_pwd);
                _CFG_GET_ITEM_STRING_("media_transport", gbsrv.media_transport);
                _CFG_GET_ITEM_STRING_("tcp_module", gbsrv.tcp_module);
                _CFG_GET_ITEM_INT_("rtp_port", gbsrv.rtp_port);
            }
        }
#endif

    } catch (const std::exception& e) {
        std::cerr << "parse config error: " << e.what() << '\n';
        return false;
    }
    return true;
}

bool ConfigLoader::init_log(json& json_object) {
    auto& log = m_cfg->log;
    _CFG_GET_ITEM_BOOL_("console", log.console_enable);
    _CFG_GET_ITEM_STRING_("log_level", log.level_str);
    _CFG_GET_ITEM_STRING_("log_dir", log.file);

    if (log.level_str == "debug") {
        log.level = LOGGER_DEBUG_LEVEL;
    } else if (log.level_str == "info") {
        log.level = LOGGER_INFO_LEVEL;
    } else if (log.level_str == "warn") {
        log.level = LOGGER_WARN_LEVEL;
    } else if (log.level_str == "error") {
        log.level = LOGGER_ERROR_LEVEL;
    } else {
        log.level = LOGGER_INFO_LEVEL;
    }
    return true;
}

bool ConfigLoader::init_rtmp(json& json_object) {
    auto& rtmp = m_cfg->rtmp;
    _CFG_GET_ITEM_BOOL_("enable", rtmp.rtmp_enable);
    _CFG_GET_ITEM_INT_("listen", rtmp.listen_port);
    _CFG_GET_ITEM_BOOL_("gop_cache", rtmp.gop_cache);
    auto rtmp_relay_iter = json_object.find("rtmp_relay");
    if (rtmp_relay_iter != json_object.end()) {
        rtmp.RtmpRelay.enable = rtmp_relay_iter->value("enable", false);
        rtmp.RtmpRelay.relay_host = rtmp_relay_iter->value("host", "");
    }
    return true;
}

bool ConfigLoader::init_capability(json& json_object) {
    auto& capability = m_cfg->capability;
    auto gb_iter = json_object.find("gb");
    if (gb_iter != json_object.end()) {
        capability.gb = gb_iter->get<bool>();
    }
    auto gb_device_iter = json_object.find("gb_device");
    if (gb_device_iter != json_object.end()) {
        capability.gb_device = gb_device_iter->get<bool>();
    }
    auto debug_iter = json_object.find("debug");
    if (debug_iter != json_object.end()) {
        capability.debug = debug_iter->get<bool>();
    }
    return true;
}

bool ConfigLoader::init_hls(json& json_object) {
    auto& hls = m_cfg->hls;
    auto enable_iter = json_object.find("enable");
    if (enable_iter == json_object.end()) {
        hls.hls_enable = false;
        return true;
    }
    hls.hls_enable = enable_iter->get<bool>();

    auto ts_duration_iter = json_object.find("ts_duration");
    if (ts_duration_iter != json_object.end()) {
        hls.ts_duration = ts_duration_iter->get<int>();
    }

    auto hls_path_iter = json_object.find("hls_path");
    if (hls_path_iter != json_object.end()) {
        hls.hls_path = hls_path_iter->get<std::string>();
    }

    return true;
}

} // namespace nsCfg

bool Config::load(const std::string& conf_file) {
    nsCfg::ConfigLoader cfg_do(this);
    return cfg_do.load(conf_file);
}

bool Config::websocket_is_enable() {
    return g_cfg->websocket.enable;
}

uint16_t Config::websocket_port() {
    return g_cfg->websocket.listen_port;
}

std::shared_ptr<Config> g_cfg = std::make_shared<Config>();
