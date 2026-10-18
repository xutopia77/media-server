#ifndef MEDIA_SERVER_H
#define MEDIA_SERVER_H
#include "EnvironmentBase.h"
#include "Timer.hpp"
#if _X_SUP_GB_
#include "gb/GbSrv.h"
#include "gb/GbCli.h"
#endif
#include "RtmpSrv.hpp"
#include "Fileplay.h"
#include "HttpflvSrv.hpp"
#include "net/webrtc/RtcDtls.hpp"
#include "net/webrtc/SrtpSession.hpp"
#include "net/webrtc/rtmp2rtc.hpp"
#include "net/hls/HlsWriter.hpp"
#include "net/httpapi/HttpApiSrv.hpp"
#include "net/rtmp/RtmpRelay.hpp"
#include "net/websocket/WsSrv.hpp"
#include "utils/ByteCrypto.hpp"
#include "utils/config.hpp"
#include "StreamMgr.hpp"
#include "logger.hpp"
#include <memory>
#include <stdint.h>
#include <stddef.h>
#include <iostream>

#include <RtcSrv.h>
#include <RoomSrv.h>
#include <thread>

namespace nsMedia {

class MediaSrv {
private:
    // 端口7000，webrtc的流服务
    std::shared_ptr<RtcSrv> m_rtcSrv;
#if _X_SUP_RTMP_
    // rtmp 端口 1935
    std::shared_ptr<nsRtmp::RtmpSrv> m_rtmpSrv;
    //[todo] 放到 rtmp srv
    nsRtmp::RtmpRelayMgr *m_rtmpRelayMgr;
#endif
    // http flv port 8080, http flv srv
    std::shared_ptr<HttpflvSrv> m_httpflv;
    // ws-flv port 12000, websocket flv srv
    std::shared_ptr<WsSrv> m_wsFlv;
    // port 8090, http api srv
    std::shared_ptr<HttpApiSrv> m_httpApiSrv;

    void create_fileplay();
    void create_webrtc();
    void create_rtmp();
#if _X_SUP_GB_
    void create_gb();
#endif
    void create_httpflv();
    void create_websocket_flv();
    void create_hls();
    void create_httpapi();
    void on_play_callback(const std::string &key);
    void init_env();
    void do_task();
    void release_all();

public:
    ~MediaSrv();
    // on-demand fileplay entry used by httpapi (run_cmd file_play) and the
    // httpflv pull path: validates and plays ./data/in/<stream> as "<app>/<stream>"
    bool request_file_play(const std::string &app, const std::string &stream);
    EnvironmentBase *m_env = nullptr;
    // on-demand file plays, keyed by "app/streamname"
    std::shared_ptr<FileplayMgr> m_fileplay_mgr;
    // port 8000, room service
    std::shared_ptr<RoomSrv> m_roomSrv;
#if _X_SUP_GB_
    // gb server
    std::shared_ptr<GbSrv> m_gb_srv = nullptr;
    std::shared_ptr<GbCli> m_gb_cli = nullptr;
#endif
    static void Run(const std::string &cfg_file);
};

} // namespace nsMedia

#endif
