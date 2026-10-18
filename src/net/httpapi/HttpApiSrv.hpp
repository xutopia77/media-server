
#ifndef HTTPAPI_H
#define HTTPAPI_H
#include "EnvironmentBase.h"
#include "HttpServer.hpp"
#include "Timer.hpp"
#include "net/webrtc/RoomEvent.hpp"
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include "json.hpp"

namespace nsMedia {

namespace _nsSSE {
struct SseClient {
    std::shared_ptr<uv::http::Response> resp;
    std::string id;
    bool is_active;
    std::shared_ptr<uv::Timer> init_timer;
    
    SseClient() : is_active(true) {}
};
}

class MediaSrv;

class HttpApiSrv : public IRoomEventListener {
private:
    struct RunCmdReq;
    using CmdProcessFuncType =
        std::function<void(RunCmdReq &run_req, uv::http::Request &req, std::shared_ptr<uv::http::Response> resp)>;
    struct RunCmdReq {
        nlohmann::json req_json;
        nlohmann::json resp_json;
        CmdProcessFuncType proc;
    };
    std::map<std::string, CmdProcessFuncType> m_cmd_proc_map;

public:
    bool stop();
    MediaSrv *m_media_srv = nullptr;
    HttpApiSrv(EnvironmentBase *_env, uint16_t http_port);
    HttpApiSrv(EnvironmentBase *_env, std::string _crt_file, std::string _key_file, uint16_t http_port,
               uint16_t https_port);
    
    void onRoomEvent(const RoomEvent& event) override;

private:
    void handleSysInfo(nlohmann::json &jdata, uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);

private:
#if _X_SUP_GB_
    void runCmdGbsrv(RunCmdReq& run_req, uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
#endif

private:
    EnvironmentBase *m_env = nullptr;
    std::unordered_map<std::string, std::shared_ptr<_nsSSE::SseClient>> m_sse_clients;
    std::shared_ptr<uv::Timer> m_sse_timer;
    void run();
    bool initCmdMap();
    std::shared_ptr<uv::http::HttpServer> m_http_srv = nullptr;
    void handleRunCmd(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void handleGetInfo(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void httpapiAdminV1Status(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void httpapiTest(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void httpapiWebrtcPublisherHandle(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void httpapiWebrtcSubscriberHandle(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void httpapiWebrtcRoomHandle(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void httpapiCapabilities(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void httpapiStreams(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void whipPublishHandle(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void whipUnpublishHandle(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void whepSubscribeHandle(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void whepUnsubscribeHandle(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void rtcMethodNotAllowedHandle(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void handleOptions(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void httpapiWebHtml(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
#if _X_SUP_GB_
    void httpapiGetGbStatus(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
#endif
    void handleSse(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void sseHeartbeatAndCleanup();
    void sendSseEvent(const std::string& eventName, const json& data);
};
} // namespace nsMedia
#endif
