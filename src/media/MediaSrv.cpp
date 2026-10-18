#include "Dvr.h"
#include "EnvironmentBase.h"
#include "MsTypedef.h"
#if _X_SUP_GB_
#include "gb/GbCli.h"
#include "gb/GbSrv.h"
#include "sip/SipPub.h"
#endif
#include <functional>
#if _X_SUP_RTMP_
#include "RtmpSrv.hpp"
#endif
#include "sip/SipProxy.h"
#include "utils.h"
#include "HttpflvSrv.hpp"
#include "net/webrtc/RtcDtls.hpp"
#include "net/webrtc/SrtpSession.hpp"
#include "net/webrtc/rtmp2rtc.hpp"
#include "net/webrtc/file2rtc.h"
#include "net/hls/HlsWriter.hpp"
#include "net/http/HttpCommon.hpp"
#include "utils/ByteCrypto.hpp"
#include "utils/config.hpp"
#include "StreamMgr.hpp"
#include "logger.hpp"
#include "MediaSrv.hpp"
#include <memory>
#include <stdint.h>
#include <stddef.h>
#include <iostream>
#include <fstream>
#include <csignal>
#include "appKernel.h"

namespace nsMedia {

void MediaSrv::on_play_callback(const std::string &key) {
    // Guard: a "app/file.ext" style key is owned by the fileplay domain, and
    // a key already backed by a running fileplay must not trigger the relay
    // either (the publisher shows up on the next timer tick).
    std::string app;
    std::string streamname;
    if (StreamMgr::get_app_streamname(key, app, streamname)
        && FileplayMgr::is_media_stream_name(streamname)) {
        LOG_I_LINE("skip relay for file-like stream key:%s", key.c_str());
        return;
    }
    if (m_fileplay_mgr && m_fileplay_mgr->has(key)) {
        LOG_I_LINE("skip relay, key:%s is a running fileplay", key.c_str());
        return;
    }
    if (!g_cfg->rtmp.rtmp_enable) {
        return;
    }
    std::string host = g_cfg->rtmp.RtmpRelay.relay_host;
    if (host.empty()) {
        return;
    }
    if (m_rtmpRelayMgr == nullptr) {
        return;
    }
    LOG_I_LINE("request a new stream:%s, host:%s", key.c_str(), host.c_str());
    m_rtmpRelayMgr->add_new_relay(host, key);
}

void MediaSrv::create_webrtc() {
    if (!g_cfg->webrtc.webrtc_enable) {
        LOG_I_LINE("webrtc is disable...");
        return;
    }

    ByteCrypto::init();
    RtcDtls::dtls_init(g_cfg->webrtc.tls_key, g_cfg->webrtc.tls_cert);
    SrtpSession::init();

    // webrtc media udp port, default 7000
    m_rtcSrv = std::make_shared<RtcSrv>(m_env, g_cfg->webrtc.candidate_ip, g_cfg->webrtc.udp_port);

    m_roomSrv = std::make_shared<RoomSrv>(m_env);
    // Bind the rtc session send path to the shared webrtc media socket and
    // hand over the session manager, so RoomSrv never needs to know RtcSrv.
    auto udp_ptr = m_rtcSrv->m_udp;
    m_roomSrv->set_udp_sender([udp_ptr](uv::SocketAddr& to, const char* buf, unsigned size) {
        udp_ptr->send(to, buf, size);
    });
    m_roomSrv->set_session_mgr(&m_rtcSrv->sessions());
    StreamMgr::add_stream_callback(m_roomSrv.get());

    // 创建转发
    if (g_cfg->webrtc.rtmp2rtc_enable) {
        std::shared_ptr<Rtmp2RtcWriter> r2r_output = std::make_shared<Rtmp2RtcWriter>(m_roomSrv);
        StreamMgr::set_rtc_writer(r2r_output);
    }

    LOG_I_LINE("rtc is starting, rtmp2rtc:%s, rtc2rtmp:%s, ssl:%s", g_cfg->webrtc.rtmp2rtc_enable ? "true" : "false",
               g_cfg->webrtc.rtc2rtmp_enable ? "true" : "false", g_cfg->webrtc.ssl_enable ? "true" : "false");
    return;
}
#if _X_SUP_RTMP_
void MediaSrv::create_rtmp() {
    if (!g_cfg->rtmp.rtmp_enable) {
        LOG_I_LINE("rtmp is disable...");
        return;
    }
    m_rtmpSrv = std::make_shared<nsRtmp::RtmpSrv>(m_env, g_cfg->rtmp.listen_port);
    if (g_cfg->rtmp.RtmpRelay.enable && !g_cfg->rtmp.RtmpRelay.relay_host.empty()) {
        m_rtmpRelayMgr = new nsRtmp::RtmpRelayMgr(m_env);
        StreamMgr::set_play_callback(
            std::bind(&MediaSrv::on_play_callback, this, std::placeholders::_1));
    }
}
#endif
#if _X_SUP_GB_
void MediaSrv::create_gb() {
    if (g_cfg->gbsrv.enable) {
        auto &gbcfg = g_cfg->gbsrv;
        nsSip::SipProxyInfo sip_info;
        sip_info.m_name = "sip_srv";
        sip_info.type = nsSip::sip_get_type_from_str(g_cfg->gbsrv.type);
        sip_info.ua = "ms_proxy_s";
        sip_info.nonce = "1234567890123456";
        sip_info.ip = g_machine_addr->get_lan_ip();
        sip_info.port = g_cfg->gbsrv.listen_port;
        sip_info.sipId = g_cfg->gbsrv.sip_id;
        sip_info.sipRealm = "3402000000"; //[todo]
        sip_info.sipPass = g_cfg->gbsrv.sip_pwd;
        sip_info.sip_timeout = 1800;
        sip_info.sip_expiry = 3600;
        sip_info.m_env = m_env;
        nsSip::SipMediaSrvCfg sipmediacfg;
        sipmediacfg.transport_type = nsSip::sip_get_type_from_str(gbcfg.media_transport);
        sipmediacfg.tcp =
            gbcfg.tcp_module == "ACTIVE" ? nsSip::SipMediaSrvCfg::Tcp::Active : nsSip::SipMediaSrvCfg::Tcp::Passive;
        sipmediacfg.rtp_port = gbcfg.rtp_port;
        m_gb_srv = std::make_shared<GbSrv>(m_env, sip_info);
        m_gb_srv->set_media_cfg(sipmediacfg);
        m_gb_srv->start();
        LOG_I("gb srv start port:%d", sip_info.port);
    }
    else {
        LOG_I("gb srv is disable...");
    }

    if (g_cfg->gbcli.enable) {
#if 1
    // GbCliStartParam param;
    // param.cli_host = "3402000000";
    // param.cli_user = "34017101011320000003";
    // param.cli_port = 5061;
    // param.srv_host = "3402000000";
    // param.srv_user = "34020000002000000001";
    // param.srv_ip = "192.168.6.156";
    // param.srv_port = 5060;
    // param.srv_pwd = "abc12345";
    // param.sip_type = "TCP";
#else
        nsSip::SipProxyInfo sip_info;
        sip_info.m_name = "sip_cli";
        // [todo] tcp模式下崩溃，暂时用udp测试
        sip_info.type = nsSip::sip_get_type_from_str(g_cfg->gbcli.type);
        sip_info.ua = "ms_proxy_c";
        sip_info.nonce = "";
        sip_info.ip = g_machine_addr->get_lan_ip();
        sip_info.port = g_cfg->gbcli.listen_port;
        sip_info.sipId = g_cfg->gbcli.sip_id;
        sip_info.sipRealm = "3402000000";
        sip_info.sipPass = g_cfg->gbcli.sip_pwd;
        sip_info.sip_timeout = 0;
        sip_info.sip_expiry = 0;
        sip_info.m_env = m_env;
        nsSip::SipRegisterReq reg_req;
        reg_req.srv_ip = g_cfg->gbcli.srv_ip;
        reg_req.srv_port = g_cfg->gbcli.srv_port;
        reg_req.srv_sip_id = g_cfg->gbcli.srv_sip_id;
        reg_req.srv_host = g_cfg->gbcli.srv_sip_host;
        reg_req.srv_ip = g_cfg->gbcli.srv_ip;

        nsSip::GbDevice gbdev;
        {
            gbdev.device_id = "34017101011320000004";
            gbdev.name = "ipc1";
            gbdev.manufacturer = "hik";
            gbdev.model = "what?";
        }

        m_gb_cli = std::make_shared<GbCli>(m_env, sip_info);
        m_gb_cli->m_devices.push_back(gbdev);
        m_gb_cli->set_reg_req(reg_req);
        m_gb_cli->set_play_file(g_cfg->gbcli.src_file);
        LOG_I("gb cli start port:%d", sip_info.port);
#endif
    }
    else {
        LOG_I("gb cli is disable...");
    }
}
#endif

void MediaSrv::create_fileplay() {
    if (!g_cfg->fileplay.fileplay_enable) {
        LOG_I_LINE("fileplay is disable...");
        return;
    }
    // no auto play on startup: files are played on demand, either by a pull
    // of "app/<filename>" on httpflv or by the run_cmd file_play api
    m_fileplay_mgr = std::make_shared<FileplayMgr>(m_env);
    LOG_I_LINE("fileplay is starting (on-demand mode)");
}

// Start (on demand) the playback of ./data/in/<stream> published as
// "app/stream". Validates the request and returns false when the stream
// name is not a playable media file or the file does not exist.
bool MediaSrv::request_file_play(const std::string &app, const std::string &stream) {
    if (!g_cfg->fileplay.fileplay_enable) {
        LOG_W("fileplay disabled, reject file_play %s/%s", app.c_str(), stream.c_str());
        return false;
    }
    if (app.empty() || stream.empty()) {
        LOG_W("file_play: empty app or stream");
        return false;
    }
    if (app.find('/') != std::string::npos || stream.find('/') != std::string::npos) {
        LOG_W("file_play: '/' not allowed in app/stream: %s/%s", app.c_str(), stream.c_str());
        return false;
    }
    if (stream.find("..") != std::string::npos) {
        LOG_W("file_play: path traversal rejected: %s", stream.c_str());
        return false;
    }
    if (!FileplayMgr::is_media_stream_name(stream)) {
        LOG_W("file_play: stream is not a media file name: %s", stream.c_str());
        return false;
    }
    const std::string filename = std::string("./data/in/") + stream;
    std::ifstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        LOG_W("file_play: file not found: %s", filename.c_str());
        return false;
    }
    file.close();
    if (!m_fileplay_mgr) {
        return false;
    }
    return m_fileplay_mgr->start(app, stream, filename);
}

void MediaSrv::create_httpflv() {
    if (!g_cfg->httpflv.enable) {
        LOG_I("httpflv is disable...");
        return;
    }
    m_httpflv = std::make_shared<HttpflvSrv>(m_env, g_cfg->httpflv.listen_port);
    m_httpflv->m_file_path = g_cfg->httpflv.file_path;
    // inject the on-demand fileplay entry point: httpflv calls it for
    // "app/<media-file>" pulls that have no local publisher yet
    m_httpflv->set_fileplay_req_cb(
        std::bind(&MediaSrv::request_file_play, this, std::placeholders::_1, std::placeholders::_2));
    // LOG_I_LINE("httpflv server is starting, listen port:%d", g_cfg->httpflv.listen_port);
}

void MediaSrv::create_httpapi() {
    if (!g_cfg->httpapi.enable) {
        LOG_I_LINE("httpapi is disable...");
        return;
    }
    if (g_cfg->httpapi.ssl_enable) {
        m_httpApiSrv = std::make_shared<HttpApiSrv>(m_env, g_cfg->httpapi.cert_file, g_cfg->httpapi.key_file,
                                                   g_cfg->httpapi.listen_port, g_cfg->httpapi.ssl_listen_port);
        LOG_I_LINE("httpapi server is starting, listen port:%d, ssl listen port:%d", g_cfg->httpapi.listen_port,
                   g_cfg->httpapi.ssl_listen_port);
    }
    else {
        m_httpApiSrv = std::make_shared<HttpApiSrv>(m_env, g_cfg->httpapi.listen_port);
        LOG_I_LINE("httpapi server is starting, listen port:%d", g_cfg->httpapi.listen_port);
    }
    m_httpApiSrv->m_media_srv = this;
    
    if (m_roomSrv) {
        m_roomSrv->addEventListener(m_httpApiSrv.get());
    }
}

// HLS is disabled for now. The mux pipeline (net/hls + format/mpegts) stays
// compilable; re-enabling later only needs create_hls() to build an
// HlsWriter and attach it via StreamMgr::set_hls_writer().
void MediaSrv::create_hls() {
    // if (!Config::hls_is_enable()) {
    //     LOG_I_LINE("hls is disable...");
    //     return;
    // }
    // auto hls_output = std::make_shared<HlsWriter>(MediaSrv::hls_io_context, Config::hls_path(), true);//enable hls
    // StreamMgr::set_hls_writer(hls_output);
    // hls_output->run();

    // LOG_I_LINE("hls server is starting, hls path:%s", Config::hls_path().c_str());
}

void MediaSrv::create_websocket_flv() {
    if (!Config::websocket_is_enable()) {
        LOG_I_LINE("websocket flv is disable...");
        return;
    }
    m_wsFlv = std::make_shared<WsSrv>(m_env, Config::websocket_port());
    LOG_I_LINE("websocket flv is starting, listen port:%d", Config::websocket_port());
}

void MediaSrv::init_env() {

#if defined(__SANITIZE_ADDRESS__)
    LOG_I("AddressSanitizer is enabled.");
#endif

#if defined(__SANITIZE_LEAK__)
    LOG_I("LeakSanitizer is enabled.");
#endif

    auto log = uv::LogWriter::Instance();
    log->setLevel(uv::LogWriter::Level::Info);
    m_env = EnvironmentBase::New();
    g_machine_addr = std::make_shared<MachineAddr>();
    g_machine_addr->init_addr();
    LOG_I("machine lan ip:%s", g_machine_addr->get_lan_ip().c_str());

    if (g_cfg->webrtc.candidate_ip.empty()) {
        g_cfg->webrtc.candidate_ip = g_machine_addr->get_lan_ip();
        LOG_D("set rtc candidate ip : %s", g_cfg->webrtc.candidate_ip.c_str() );
    }
    
}

void MediaSrv::do_task() {
    init_env();

    try {
        create_webrtc();
        create_rtmp();
        create_httpflv();
        create_hls();
        create_httpapi();
        create_websocket_flv();
#if _X_SUP_GB_
        create_gb();
#endif
        create_fileplay();
        m_env->run();
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
    }
    SAFE_DELETE(m_env);
}

void MediaSrv::Run(const std::string &cfg_file) {
    MediaSrv *__srv;
    if (cfg_file.empty()) {
        std::cerr << "configure file is needed.\r\n";
        return;
    }

    // libuv stream writes (writev) carry no MSG_NOSIGNAL, so writing to a
    // socket whose peer is already gone raises SIGPIPE and kills the whole
    // process. Ignore it: uv_write then fails with EPIPE and the normal
    // write-error cleanup paths take over.
    ::signal(SIGPIPE, SIG_IGN);

    bool bRe = g_cfg->load(cfg_file.c_str());
    if (!bRe) {
        std::cout << "load config file: " << cfg_file << ", error:" << bRe << "\r\n";
        return;
    }

    #ifdef APP_RELEASE
    Dvr::enable_dbg_data_wr = false;
    #else
    Dvr::enable_dbg_data_wr = g_cfg->util.enable_dbg_data_wr;
    LOG_I("dvr wr dbg data %s", Dvr::enable_dbg_data_wr ? "enable" : "disable");
    #endif

    LOG_SET_FILE(g_cfg->log.file);
    LOG_SET_LEVEL(g_cfg->log.level);
    // file log must honour the configured level too, otherwise it stays DEBUG
    LOG_SET_FILE_LEVEL(g_cfg->log.level);

    LOG_I_LINE("media srv start---------------------------------------------------");
    LOG_D("configuration file :%s", g_cfg->dump().c_str());

    __srv = new MediaSrv();
    __srv->do_task();
    LOG_I("media srv end---------------------------------------------------");
    // __srv->release_all();
    usleep(500*1000);
    delete __srv;
    usleep(500*1000);
    LOG_I("app exit---------------------------------------------------");
}

void MediaSrv::release_all() {
    if (m_roomSrv && m_httpApiSrv) {
        m_roomSrv->removeEventListener(m_httpApiSrv.get());
    }
    if(m_rtcSrv){
        m_rtcSrv->stop();
    }
    RtcDtls::release_dtls();
    ByteCrypto::deinit();
    SrtpSession::deinit();
    m_httpApiSrv->stop();
    if (m_fileplay_mgr) {
        m_fileplay_mgr->stop_all();
    }
#if _X_SUP_GB_
    if(m_gb_srv){
        m_gb_srv->stop();
    }
    if(m_gb_cli){
        m_gb_cli->stop();
    }
#endif
    if(m_httpflv){
        m_httpflv->stop();
    }
    if(m_rtmpSrv){
        m_rtmpSrv->stop();
    }
}

MediaSrv::~MediaSrv(){
    LOG_I("release media server");
}


} // namespace nsMedia
