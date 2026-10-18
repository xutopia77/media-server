
#include "HttpApiSrv.hpp"
#include "HttpServer.hpp"
#include "config.hpp"
#if _X_SUP_GB_
#include "gb/GbCli.h"
#include "gb/GbSrv.h"
#endif
#include "HttpCommon.hpp"
#include "MediaSrv.hpp"
#include "media/StreamMgr.hpp"
#include "json.hpp"
#include "logger.hpp"
#include "utils.h"
#include "utils/stringex.hpp"
#include "utils/uuid.hpp"
#include "Timer.hpp"
#include <pthread.h>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <sstream>
#include <fstream>
#include <string>
#include <thread>
#include <chrono>
namespace nsMedia {
using json = nlohmann::json;

namespace {
void httpapi_resp_append_hdr(std::shared_ptr<uv::http::Response> resp) {
    resp->appendHead("Vary", "Origin");
    resp->appendHead("Vary", "Access-Control-Request-Method");
    resp->appendHead("Vary", "Access-Control-Request-Headers");
    resp->appendHead("Access-Control-Allow-Origin", "*");
    resp->appendHead("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
    resp->appendHead("Access-Control-Allow-Headers", "*");
    resp->appendHead("Allow", "GET, HEAD, POST, PUT, DELETE, TRACE, OPTIONS, PATCH");
    resp->appendHead("Content-Type", "text/plain;charset=utf-8");
}
void httpapi_resp_append_hdr(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp) {
    return httpapi_resp_append_hdr(resp);
}

// CORS headers for WHIP/WHEP responses. Location must be exposed so that
// browser clients can read the session URL cross-origin.
void whip_resp_append_hdr(std::shared_ptr<uv::http::Response> resp) {
    httpapi_resp_append_hdr(resp);
    resp->appendHead("Access-Control-Expose-Headers", "Location");
}

// Set the response status with a short plain-text error body.
void whip_resp_error(uv::http::Response::Code code, const char *reason, const std::string &msg,
                     std::shared_ptr<uv::http::Response> resp) {
    resp->setStatus(code, reason);
    resp->swapContent(std::string(msg));
}

// Split a request path into non-empty '/'-separated segments.
bool split_path_segments(const std::string &path, std::vector<std::string> &out) {
    out.clear();
    std::string p = path;
    if (!p.empty() && p[0] == '/') {
        p.erase(0, 1);
    }
    if (p.empty()) {
        return false;
    }
    std::stringstream ss(p);
    std::string seg;
    while (std::getline(ss, seg, '/')) {
        if (seg.empty()) {
            return false;
        }
        out.push_back(seg);
    }
    return !out.empty();
}

// WHIP/WHEP clients should send "application/sdp". Be lenient when the
// header is absent, reject only a clearly wrong value.
bool content_type_is_sdp(uv::http::Request &req) {
    std::string ct = req.getHead("Content-Type");
    if (ct.empty()) {
        ct = req.getHead("content-type");
    }
    if (ct.empty()) {
        return true;
    }
    return ct.find("application/sdp") != std::string::npos;
}

// True when err_msg reports that the room does not exist (RoomSrv wording).
bool err_is_room_not_found(const std::string &err_msg) {
    return err_msg.find("get room error") != std::string::npos;
}

} // namespace

void httpapi_response(int code, const std::string& desc, const json& data, std::shared_ptr<uv::http::Response> resp) {
    auto resp_json = json::object();

    resp_json["code"] = code;
    resp_json["status"] = desc;
    resp_json["data"] = data;

    resp->appendHead("Access-Control-Allow-Origin", "*");
    resp->appendHead("Access-Control-Allow-Headers", "*");
    resp->appendHead("Content-Type", "application/json;charset=utf-8");
    resp->swapContent(resp_json.dump());
}

/*
url: /api/v1/rtc/publisher?roomId=xxxx&uid=xxxx
*/
void HttpApiSrv::httpapiWebrtcPublisherHandle(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    auto data_json = json::object();

    try {
        std::string roomId = req.getUrlParam("roomId");
        std::string uid    = req.getUrlParam("uid");
        LOG_I("publisher request uri:%s, roomId:%s, uid:%s",
                req.getPath().c_str(), roomId.c_str(), uid.c_str());
        m_media_srv->m_roomSrv->getPublisherStatics(roomId, uid, data_json);
    }
    catch(const std::exception& e) {
        std::stringstream ss;
        ss << "parameter error: " << e.what();
        httpapi_response(501, ss.str().c_str(), data_json, resp);
        return;
    }
    
    httpapi_response(0, "ok", data_json, resp);
    return;
}

/*
url: /api/v1/rtc/subscriber?roomId=xxxx&uid=xxxx
*/
void HttpApiSrv::httpapiWebrtcSubscriberHandle(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    auto data_json = json::object();

    try {
        std::string roomId = req.getUrlParam("roomId");
        std::string uid    = req.getUrlParam("uid");

        LOG_I("subscriber request uri:%s, roomId:%s, uid:%s",
                req.getPath().c_str(), roomId.c_str(), uid.c_str());
        m_media_srv->m_roomSrv->getSubscriberStatics(roomId, uid, data_json);
    }
    catch(const std::exception& e) {
        std::stringstream ss;
        ss << "parameter error: " << e.what();
        httpapi_response(501, ss.str().c_str(), data_json, resp);
        return;
    }
    
    httpapi_response(0, "ok", data_json, resp);
    return;
}

/*
url: /api/v1/rtc/room

response: 
{
    "code": 0,
    "data": {
        "users": [
            {
                "appId": "2001",
                "publishers": 1,
                "streamDir": "Publish",
                "streamId": "1774265805601",
                "subscribers": 0,
                "type": "rtc",
                "uid": "2001/1774265805601"
            },
            {
                "appId": "2001",
                "streamId": "168168",
                "type": "live",
                "uid": "2001/168168"
            }
        ]
    },
    "status": "ok"
}
*/
void HttpApiSrv::httpapiWebrtcRoomHandle(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    auto data_json = json::object();

    try {
        m_media_srv->m_roomSrv->getRoomStatics(data_json);
    }
    catch(const std::exception& e) {
        std::stringstream ss;
        ss << "parameter error: " << e.what();
        httpapi_response(501, ss.str().c_str(), data_json, resp);
        return;
    }
    
    httpapi_response(0, "ok", data_json, resp);
    return;
}

/*
url: /capabilities

Feature switches for the web UI, from the conf "capability" section.
GB switches require GB support compiled in (_X_SUP_GB_) to turn on.

response:
{
    "code": 0,
    "data": {"gb": true, "gb_device": true, "debug": true},
    "status": "ok"
}
*/
void HttpApiSrv::httpapiCapabilities(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    auto data_json = json::object();
#if _X_SUP_GB_
    data_json["gb"] = g_cfg->capability.gb;
    data_json["gb_device"] = g_cfg->capability.gb_device;
#else
    data_json["gb"] = false;
    data_json["gb_device"] = false;
#endif
    data_json["debug"] = g_cfg->capability.debug;
    httpapi_response(0, "ok", data_json, resp);
}

/*
url: /api/v1/streams

List of the streams registered in StreamMgr with their live status.

response:
{
    "code": 0,
    "data": {
        "streams": [
            {
                "roomId": "2001",
                "streamId": "168168",
                "publishing": true,
                "viewers": 1,
                "players": 2,
                "subscribeTotal": 3,
                "videoCodec": "h264",
                "audioCodec": "aac"
            }
        ],
        "count": 1
    },
    "status": "ok"
}
*/
void HttpApiSrv::httpapiStreams(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    auto data_json = json::object();
    auto jstreams = json::array();

    for (auto& stream_item : StreamMgr::m_streams) {
        auto& stream_ptr = stream_item.second;
        if (!stream_ptr) {
            continue;
        }
        std::string app;
        std::string streamname;
        StreamMgr::get_app_streamname(stream_item.first, app, streamname);

        json jstream = json::object();
        jstream["roomId"] = app;
        jstream["streamId"] = streamname;
        jstream["publishing"] = stream_ptr->m_publisher_exist;
        jstream["viewers"] = stream_ptr->m_viewers;
        jstream["players"] = (int)stream_ptr->m_writers.size();
        jstream["subscribeTotal"] = stream_ptr->m_subscribe_total;
        jstream["videoCodec"] = codectype_tostring(stream_ptr->m_cache.video_codec());
        jstream["audioCodec"] = codectype_tostring(stream_ptr->m_cache.audio_codec());
        jstreams.push_back(std::move(jstream));
    }

    data_json["streams"] = std::move(jstreams);
    data_json["count"] = data_json["streams"].size();
    httpapi_response(0, "ok", data_json, resp);
}

// POST /whip/{roomId}/{uid}
// WHIP publish (draft-ietf-wish-whip-20): returns 201 with the answer SDP
// (Content-Type: application/sdp) and Location: /whip/{roomId}/{uid}/{sessionId}.
void HttpApiSrv::whipPublishHandle(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    std::vector<std::string> path_vec;
    if (!split_path_segments(req.getPath(), path_vec) || path_vec.size() != 3 || path_vec[0] != "whip") {
        whip_resp_append_hdr(resp);
        whip_resp_error(uv::http::Response::Code::_400, "Bad Request", "wrong http path", resp);
        return;
    }
    if (!content_type_is_sdp(req)) {
        whip_resp_append_hdr(resp);
        whip_resp_error(uv::http::Response::Code::_400, "Bad Request",
                        "unsupported content type, expect application/sdp", resp);
        return;
    }
    const std::string& roomId = path_vec[1];
    const std::string& uid    = path_vec[2];
    std::string offer_sdp = req.getContent();
    if (offer_sdp.empty()) {
        whip_resp_append_hdr(resp);
        whip_resp_error(uv::http::Response::Code::_400, "Bad Request", "empty sdp body", resp);
        return;
    }

    std::string resp_sdp;
    std::string session_id;
    std::string err_msg;
    LOG_I("whip publish roomId:%s, uid:%s", roomId.c_str(), uid.c_str());
    int ret = m_media_srv->m_roomSrv->handlePublish(roomId, uid, offer_sdp, resp_sdp, session_id, err_msg);
    whip_resp_append_hdr(resp);
    if (ret != 0 || resp_sdp.empty() || session_id.empty()) {
        LOG_E("whip publish failed roomId:%s, uid:%s, err:%s", roomId.c_str(), uid.c_str(), err_msg.c_str());
        whip_resp_error(uv::http::Response::Code::_503, "Service Unavailable",
                        err_msg.empty() ? "publish resource error" : err_msg, resp);
        return;
    }
    std::string location = "/whip/" + roomId + "/" + uid + "/" + session_id;
    resp->setStatus(uv::http::Response::Code::_201, "Created");
    resp->appendHead("Content-Type", "application/sdp");
    resp->appendHead("Location", std::move(location));
    resp->swapContent(std::move(resp_sdp));
}

// DELETE /whip/{roomId}/{uid}/{sessionId}
// WHIP unpublish: returns 200 on success, 4xx on failure.
void HttpApiSrv::whipUnpublishHandle(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    std::vector<std::string> path_vec;
    if (!split_path_segments(req.getPath(), path_vec) || path_vec.size() != 4 || path_vec[0] != "whip") {
        whip_resp_append_hdr(resp);
        whip_resp_error(uv::http::Response::Code::_400, "Bad Request", "wrong http path", resp);
        return;
    }
    const std::string& roomId    = path_vec[1];
    const std::string& uid       = path_vec[2];
    const std::string& sessionId = path_vec[3];
    std::string err_msg;
    LOG_I("whip unpublish roomId:%s, uid:%s, sessionId:%s", roomId.c_str(), uid.c_str(), sessionId.c_str());
    int ret = m_media_srv->m_roomSrv->whipUnpublisher(roomId, uid, sessionId, err_msg);
    whip_resp_append_hdr(resp);
    if (ret != 0) {
        LOG_E("whip unpublish failed roomId:%s, uid:%s, sessionId:%s, err:%s",
              roomId.c_str(), uid.c_str(), sessionId.c_str(), err_msg.c_str());
        if (err_is_room_not_found(err_msg)) {
            whip_resp_error(uv::http::Response::Code::_404, "Not Found",
                            err_msg.empty() ? "room not found" : err_msg, resp);
        } else {
            whip_resp_error(uv::http::Response::Code::_400, "Bad Request",
                            err_msg.empty() ? "unpublish failed" : err_msg, resp);
        }
        return;
    }
    resp->setStatus(uv::http::Response::Code::_200, "OK");
    resp->swapContent(std::string());
}

// POST /whep/{roomId}/{streamId}
// WHEP subscribe (draft-ietf-wish-whip-20): returns 201 with the answer SDP
// (Content-Type: application/sdp) and Location: /whep/{roomId}/{streamId}/{sessionId}.
void HttpApiSrv::whepSubscribeHandle(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    std::vector<std::string> path_vec;
    if (!split_path_segments(req.getPath(), path_vec) || path_vec.size() != 3 || path_vec[0] != "whep") {
        whip_resp_append_hdr(resp);
        whip_resp_error(uv::http::Response::Code::_400, "Bad Request", "wrong http path", resp);
        return;
    }
    if (!content_type_is_sdp(req)) {
        whip_resp_append_hdr(resp);
        whip_resp_error(uv::http::Response::Code::_400, "Bad Request",
                        "unsupported content type, expect application/sdp", resp);
        return;
    }
    const std::string& roomId    = path_vec[1];
    const std::string& streamId  = path_vec[2];
    std::string offer_sdp = req.getContent();
    if (offer_sdp.empty()) {
        whip_resp_append_hdr(resp);
        whip_resp_error(uv::http::Response::Code::_400, "Bad Request", "empty sdp body", resp);
        return;
    }

    std::string resp_sdp;
    std::string session_id;
    std::string err_msg;
    LOG_I("whep subscribe roomId:%s, streamId:%s", roomId.c_str(), streamId.c_str());
    int ret = m_media_srv->m_roomSrv->whipSubscriber(roomId, streamId, offer_sdp, resp_sdp, session_id, err_msg);
    whip_resp_append_hdr(resp);
    if (ret != 0 || resp_sdp.empty() || session_id.empty()) {
        LOG_E("whep subscribe failed roomId:%s, streamId:%s, err:%s", roomId.c_str(), streamId.c_str(),
              err_msg.c_str());
        if (err_is_room_not_found(err_msg)) {
            whip_resp_error(uv::http::Response::Code::_404, "Not Found",
                            err_msg.empty() ? "room not found" : err_msg, resp);
        } else {
            whip_resp_error(uv::http::Response::Code::_503, "Service Unavailable",
                            err_msg.empty() ? "subscribe resource error" : err_msg, resp);
        }
        return;
    }
    std::string location = "/whep/" + roomId + "/" + streamId + "/" + session_id;
    resp->setStatus(uv::http::Response::Code::_201, "Created");
    resp->appendHead("Content-Type", "application/sdp");
    resp->appendHead("Location", std::move(location));
    resp->swapContent(std::move(resp_sdp));
}

// DELETE /whep/{roomId}/{streamId}/{sessionId}
// WHEP unsubscribe: returns 200 on success, 4xx on failure.
void HttpApiSrv::whepUnsubscribeHandle(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    std::vector<std::string> path_vec;
    if (!split_path_segments(req.getPath(), path_vec) || path_vec.size() != 4 || path_vec[0] != "whep") {
        whip_resp_append_hdr(resp);
        whip_resp_error(uv::http::Response::Code::_400, "Bad Request", "wrong http path", resp);
        return;
    }
    const std::string& roomId    = path_vec[1];
    const std::string& streamId  = path_vec[2];
    const std::string& sessionId = path_vec[3];
    std::string err_msg;
    LOG_I("whep unsubscribe roomId:%s, streamId:%s, sessionId:%s", roomId.c_str(), streamId.c_str(),
          sessionId.c_str());
    // Per design, the uid argument carries the session id.
    int ret = m_media_srv->m_roomSrv->whipUnsubscriber(roomId, sessionId, streamId, sessionId, err_msg);
    whip_resp_append_hdr(resp);
    if (ret != 0) {
        LOG_E("whep unsubscribe failed roomId:%s, streamId:%s, sessionId:%s, err:%s",
              roomId.c_str(), streamId.c_str(), sessionId.c_str(), err_msg.c_str());
        if (err_is_room_not_found(err_msg)) {
            whip_resp_error(uv::http::Response::Code::_404, "Not Found",
                            err_msg.empty() ? "room not found" : err_msg, resp);
        } else {
            whip_resp_error(uv::http::Response::Code::_400, "Bad Request",
                            err_msg.empty() ? "unsubscribe failed" : err_msg, resp);
        }
        return;
    }
    resp->setStatus(uv::http::Response::Code::_200, "OK");
    resp->swapContent(std::string());
}

// PATCH on WHIP/WHEP resources: trickle ICE is not supported.
void HttpApiSrv::rtcMethodNotAllowedHandle(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    whip_resp_append_hdr(resp);
    whip_resp_error(uv::http::Response::Code::_405, "Method Not Allowed", "trickle ice not supported", resp);
}

void HttpApiSrv::handleSysInfo(nlohmann::json& jdata, uv::http::Request &req, std::shared_ptr<uv::http::Response> resp){
    json jresp = json::object();
    jresp["code"] = 200;
    jresp["status"] = "success";
    auto& addrs = g_machine_addr->addrs;
    auto jarr = json::array();
    for (size_t i = 0; i < addrs.size(); i++) {
        auto& addr = addrs[i];
        auto jaddr = json::object();
        jaddr["ip"] = addr.ip;
        jaddr["netmask"] = addr.netmask;
        jarr.push_back(jaddr);
    }
    jresp["data"]["lan_ip"] = g_machine_addr->get_lan_ip();
    jresp["data"]["ips"] = jarr;
    
    json capabilities = json::object();
#if _X_SUP_GB_
    capabilities["gb"] = true;
#else
    capabilities["gb"] = false;
#endif
#ifdef APP_RELEASE
    capabilities["debug"] = false;
#else
    capabilities["debug"] = true;
#endif
    jresp["data"]["capabilities"] = capabilities;
    
    LOG_I("sys_info:%s", jresp.dump().c_str());
    resp->swapContent(jresp.dump());
}

void HttpApiSrv::handleGetInfo(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp){
    std::string session_id;
    std::string streamurl;
    std::string err_msg = "ok";
    std::string data = req.getContent();
    json resp_json = json::object();
    resp_json["code"] = 400;
    resp_json["status"] = "error";
    httpapi_resp_append_hdr(req, resp);
    if(data.empty()){
        std::string resp_data = resp_json.dump();
        resp->swapContent(resp_data);
        return;
    }
    try {
        json post_json = json::parse(data);
        std::string cmd_type = post_json["cmd"];
        LOG_I("recv cmd:%s", post_json.dump().c_str());
        if( cmd_type == "sys_info" ){
            return handleSysInfo(post_json, req, resp);
        }
        else if (cmd_type == "set_cfg_util" ) {
            g_cfg->util.local_ip = post_json["local_ip"];
            resp_json["code"] = 0;
            resp_json["status"] = "success";
            std::string resp_data = resp_json.dump();
            resp->swapContent(resp_data);
            return;
        }
        else {
            std::string resp_data = resp_json.dump();
            resp->swapContent(resp_data);
            return;
        }
    }
    catch(const std::exception& e) {
        json resp_json = json::object();
        resp_json["code"] = 400;
        resp_json["status"] = e.what();
        std::string resp_data = resp_json.dump();
        LOG_I("http parse [%s] exception:%s", data.c_str(), e.what());
        resp->swapContent(resp_data);
    }
}

#if _X_SUP_GB_
void HttpApiSrv::runCmdGbsrv(RunCmdReq& run_req, uv::http::Request& req, std::shared_ptr<uv::http::Response> resp){
    auto& req_json = run_req.req_json;
    std::string cmd_type = req_json["cmd"];
    if (cmd_type == "gb_get_catalog") {
        GbGetCatalogReq req;
        auto& jdata = req_json["data"];
        req.user_id = jdata["userId"];
        m_media_srv->m_gb_srv->get_catalog(req);
    }
    else if (cmd_type == "gb_get_record") {
        auto& jdata = req_json["data"];
        GbGetRecordReq req;
        req.device_id = jdata["devId"];
        req.user_id = jdata["user_id"];
        req.start_time = jdata["start_time"];
        req.end_time = jdata["end_time"];
        m_media_srv->m_gb_srv->get_record(req);
    }
    else if (cmd_type == "gb_play_back") {
        auto& jdata = req_json["data"];
        GbPlayBackReq req;
        req.device_id = jdata["devId"];
        req.user_id = jdata["user_id"];
        req.start_time = jdata["start_time"];
        req.end_time = jdata["end_time"];
        m_media_srv->m_gb_srv->play_back(req);
    }
    else if (cmd_type == "gb_play") {
        auto& jdata = req_json["data"];
        GbPlayReq req;
        req.device_id = jdata["devId"];
        m_media_srv->m_gb_srv->play(req);
    }
    else if (cmd_type == "gb_play_stop") {
        auto& jdata = req_json["data"];
        GbPlayReq req;
        req.device_id = jdata["devId"];
        m_media_srv->m_gb_srv->stop_play(req);
    }
    else if (cmd_type == "gb_dis_alive_user") {
        auto& jdata = req_json["data"];
        std::string device_id = jdata["devId"];
        m_media_srv->m_gb_srv->dis_alive_user(device_id);
    }
}
#endif

bool HttpApiSrv::initCmdMap(){
    CmdProcessFuncType run_cmd_util_func = [](RunCmdReq& run_req, uv::http::Request& req, std::shared_ptr<uv::http::Response> resp){
        std::string cmd_type = run_req.req_json["cmd"];
        auto& req_json = run_req.req_json;
        std::string run_cmd = "";

        if( cmd_type == "ffmpeg_publish" ){
            // run_cmd = "./run.sh " + cmd_type;
            run_cmd = "/mnt/sdb/work/tools/ffmpeg-6.1-amd64-static/ffmpeg -re -i ./data/in/h264.640x352_aac_31s.mp4 -c:v copy -c:a copy -f flv rtmp://127.0.0.1:1935/2001/168168";
        }else if (cmd_type == "rtmp_publish" ) {
            run_cmd = "./rtmp_publish ./data/in/h264.640x360_aac_31s.flv rtmp://127.0.0.1:1935/2001/168168";
        }
        else if (cmd_type == "rtmp_play" ) {
            std::string stream_id = req_json["data"];
            run_cmd = "./rtmp_play rtmp://127.0.0.1:1935/2001/"+stream_id;
        }
#if _X_SUP_GB_
        else if (cmd_type == "gb_srv_start_cli_test") {
            run_cmd = "./app_tools -r gb_cli";
        }
#endif
        if(!run_cmd.empty()){
            std::thread* cmd_thr = new std::thread([run_cmd](){
                pthread_setname_np(pthread_self(), "CmdExecutor");
                LOG_I("start run cmd:%s", run_cmd.c_str());
                system(run_cmd.c_str());
                LOG_I("run cmd:%s done", run_cmd.c_str());
            });
            cmd_thr->detach();
        }
    };

#if _X_SUP_GB_
    CmdProcessFuncType run_srv_gbcli = [&](RunCmdReq& run_req, uv::http::Request& req, std::shared_ptr<uv::http::Response> resp){
        GbCliStartParam param;
        // param.cli_host = "3402000000";
        // param.cli_user = "34017101011320000003";
        // param.cli_port = 5061;
        // param.srv_host = "3402000000";
        // param.srv_user = "34020000002000000001";
        // param.srv_ip = "192.168.6.156";
        // param.srv_port = 5060;
        // param.srv_pwd = "abc12345";

        auto& req_json = run_req.req_json;
        
        json req_jdata = req_json["data"];
        param.cli_host = req_jdata["cliHost"];
        param.cli_user = req_jdata["cliUser"];
        param.cli_port = req_jdata["cliPort"];
        param.srv_host = req_jdata["srvHost"];
        param.srv_user = req_jdata["srvUser"];
        param.srv_ip = req_jdata["srvIp"];
        param.srv_port = req_jdata["srvPort"];
        param.srv_pwd = req_jdata["srvPwd"];

        param.sip_type = "TCP";
        m_media_srv->m_gb_cli = std::make_shared<GbCli>(m_env);
        m_media_srv->m_gb_cli->start(param);
    };
    // 
    m_cmd_proc_map["ffmpeg_publish"] = run_cmd_util_func;
    m_cmd_proc_map["rtmp_publish"] = run_cmd_util_func;
    m_cmd_proc_map["rtmp_play"] = run_cmd_util_func;
    // 
    m_cmd_proc_map["gb_cli_start"] = run_srv_gbcli;

    auto gbsrv_func = std::bind(&HttpApiSrv::runCmdGbsrv, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3 );
    m_cmd_proc_map["gb_get_catalog"] = gbsrv_func;
    m_cmd_proc_map["gb_get_record"] = gbsrv_func;
    m_cmd_proc_map["gb_play_back"] = gbsrv_func;
    m_cmd_proc_map["gb_play"] = gbsrv_func;
    m_cmd_proc_map["gb_play_stop"] = gbsrv_func;
    m_cmd_proc_map["gb_dis_alive_user"] = gbsrv_func;
#endif

    return true;
}


/*
post data:
{
    cmd: string,  // command type
    data: string,  // command parameters
}

response data:
{
    code: int,  // command execution code
    status: string,  // command execution status
}
*/
void HttpApiSrv::handleRunCmd(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    std::string session_id;
    std::string streamurl;
    std::string err_msg = "ok";
    std::string data = req.getContent();
    httpapi_resp_append_hdr(req, resp);
    RunCmdReq cmdreq;
    try {
        cmdreq.req_json = json::parse(data);
        cmdreq.resp_json["code"] = 0;
        cmdreq.resp_json["status"] = "success";
        LOG_I("recv cmd:%s", cmdreq.req_json.dump().c_str());
        std::string cmd_type = cmdreq.req_json["cmd"];
        if (cmd_type == "file_play" ) {
            // on-demand fileplay: app/stream select the file
            // ./data/in/<stream> published as "<app>/<stream>"; missing
            // params are an error instead of falling back to the conf file
            std::string app = cmdreq.req_json.value("app", "");
            std::string stream = cmdreq.req_json.value("stream", "");
            if (app.empty() || stream.empty()) {
                cmdreq.resp_json["code"] = 400;
                cmdreq.resp_json["status"] = std::string("file_play needs app and stream params, e.g.")
                    + " {\"cmd\":\"file_play\",\"app\":\"2001\",\"stream\":\"test.mp4\"}";
                goto RE_RESP;
            }
            if (!m_media_srv->request_file_play(app, stream)) {
                cmdreq.resp_json["code"] = 404;
                cmdreq.resp_json["status"] = std::string("file_play fail, invalid or missing file: ")
                    + app + "/" + stream;
                goto RE_RESP;
            }
        }
        else {
            if(m_cmd_proc_map.find(cmd_type) == m_cmd_proc_map.end() ){
                cmdreq.resp_json["code"] = 404;
                cmdreq.resp_json["status"] = std::string("not find cmd ")+cmd_type;
                goto RE_RESP;
            }
            auto run_cmd = m_cmd_proc_map[cmd_type];
            run_cmd(cmdreq, req, resp);
            goto RE_RESP;
        }

        RE_RESP:
        resp->swapContent(cmdreq.resp_json.dump());
    }
    catch(const std::exception& e) {
        json resp_json = json::object();
        resp_json["code"] = 400;
        resp_json["status"] = e.what();
        std::string resp_data = resp_json.dump();
        LOG_I("http parse cmd exception:%s", e.what());
        resp->swapContent(resp_data);
    }
}

void HttpApiSrv::httpapiWebHtml(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    std::string uri = req.getPath();
    LOG_D("http_handle[%s][%s]", req.getMethodStr().c_str(), req.getPath().c_str() );

    std::string fileDir = "./data/www";
    std::string filename = "";
    if(uri == "/" ){
        filename = fileDir + "/index.html";
    }
    else{
        std::string path = uri;
        if(!path.empty() && path[0] == '/'){
            path = path.substr(1);
        }
        filename = fileDir + "/" + path;
    }

    auto httpcode = uv::http::Response::Code::_404;
    std::ifstream infile(filename);
    std::string content = "";
    if(!infile){
        LOG_D("can not open %s, fallback to index.html for SPA routing", filename.c_str());
        filename = fileDir + "/index.html";
        infile.open(filename);
    }
    if(!infile){
        LOG_E("can not open index.html");
        std::string content = "not find index.html";
        httpcode = uv::http::Response::Code::_404;
    }
    else{
        content = std::string((std::istreambuf_iterator<char>(infile)), std::istreambuf_iterator<char>());
        httpcode = uv::http::Response::Code::_200;
        infile.close();
    }

    std::size_t dotPos = filename.find_last_of(".");
    if (dotPos != std::string::npos) {
        std::string extension = filename.substr(dotPos + 1);
        if( extension =="js" )
            resp->appendHead("Content-Type", "application/javascript;charset=utf-8");
        else if( extension =="css" )
            resp->appendHead("Content-Type", "text/css;charset=utf-8");
        else if( extension =="html" )
            resp->appendHead("Content-Type", "text/html;charset=utf-8");
        else if( extension =="ico" )
            resp->appendHead("Content-Type", "image/x-icon");
    }
    auto tmp = std::to_string(content.size());
    LOG_I("file:%s, len=%s", filename.c_str(), tmp.c_str() );
    resp->appendHead("Content-Length", std::to_string(content.size()));
    resp->appendHead("Access-Control-Allow-Origin", "*");
    resp->appendHead("Access-Control-Allow-Headers", "*");
    // resp->appendHead("Content-Type", "application/json;charset=utf-8");
    resp->setStatus(httpcode, "");
    resp->swapContent(content);
    return;
}

#if _X_SUP_GB_
void HttpApiSrv::httpapiGetGbStatus(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    std::string uri = req.getPath();
    LOG_D("http_handle[%s][%s]", req.getMethodStr().c_str(), req.getPath().c_str() );
    auto data_json = json::object();
    auto bRe = m_media_srv->m_gb_srv->get_status(data_json);
    if(bRe){
        httpapi_response(0, "ok", data_json, resp);
    }
    else {
        httpapi_response(1, "error", data_json, resp);
    }
}
#endif

void HttpApiSrv::handleSse(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    httpapi_resp_append_hdr(resp);
    
    resp->setVersion(uv::http::HttpVersion::Http1_1);
    resp->setStatus(uv::http::Response::Code::_200, "OK");
    resp->appendHead("Content-Type", "text/event-stream");
    resp->appendHead("Cache-Control", "no-cache");
    resp->appendHead("Connection", "keep-alive");
    resp->appendHead("Access-Control-Allow-Origin", "*");
    
    std::string client_id = make_uuid();
    LOG_I("SSE client connected: %s", client_id.c_str());
    
    auto sse_client = std::make_shared<_nsSSE::SseClient>();
    sse_client->resp = resp;
    sse_client->id = client_id;
    sse_client->is_active = true;
    
    m_sse_clients[client_id] = sse_client;
    
    std::string welcome_msg = "event: connected\ndata: {\"client_id\":\"" + client_id + "\",\"message\":\"SSE connected\"}\n\n";
    resp->setStatus(uv::http::Response::Code::_200, "OK");
    resp->swapContent(welcome_msg, true);
    
    if (!m_media_srv || !m_media_srv->m_roomSrv) {
        LOG_W("media_srv or room_srv is null, skip sending initial users");
        return;
    }
    
    auto room_srv = m_media_srv->m_roomSrv;
    sse_client->init_timer = std::make_shared<uv::Timer>(m_env->getCtx(), 100, 0, [room_srv, resp](uv::Timer *timer) {
        try {
            json users_json;
            room_srv->getRoomStatics(users_json);
            auto users_it = users_json.find("users");
            if (users_it != users_json.end() && users_it->is_array() && !users_it->empty()) {
                json event_data;
                event_data["eventType"] = "InitialUsers";
                event_data["data"] = users_json;
                std::string users_msg = "event: room_event\ndata: " + event_data.dump() + "\n\n";
                resp->send(users_msg);
            }
        } catch (const std::exception& e) {
            LOG_E("Failed to send initial users: %s", e.what());
        }
        timer->close([](uv::Timer *t) {});
    });
    sse_client->init_timer->start();
}

void HttpApiSrv::sseHeartbeatAndCleanup() {
    auto it = m_sse_clients.begin();
    while (it != m_sse_clients.end()) {
        auto sse_client = it->second;
        
        if (!sse_client->is_active) {
            LOG_I("Cleaning up inactive SSE client: %s", it->first.c_str());
            m_sse_clients.erase(it++);
            continue;
        }
        
        std::string heartbeat_msg = "event: heartbeat\ndata: {\"timestamp\":" + 
                                    std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                                        std::chrono::system_clock::now().time_since_epoch()).count()) +
                                    ",\"client_id\":\"" + sse_client->id + "\"}\n\n";
        
        bool send_result = sse_client->resp->send(heartbeat_msg);
        if (!send_result) {
            LOG_W("SSE client %s disconnected, marking for cleanup", sse_client->id.c_str());
            sse_client->is_active = false;
        } else {
            LOG_D("SSE heartbeat sent to client: %s", sse_client->id.c_str());
        }
        
        ++it;
    }
}

void HttpApiSrv::sendSseEvent(const std::string& eventName, const json& data) {
    std::string sseMsg = "event: " + eventName + "\ndata: " + data.dump() + "\n\n";
    
    for (auto it = m_sse_clients.begin(); it != m_sse_clients.end(); ++it) {
        auto& sse_client = it->second;
        if (sse_client->is_active && sse_client->resp) {
            bool send_result = sse_client->resp->send(sseMsg);
            if (!send_result) {
                LOG_W("Failed to send SSE event to client %s, marking for cleanup", sse_client->id.c_str());
                sse_client->is_active = false;
            }
        }
    }
}

void HttpApiSrv::onRoomEvent(const RoomEvent& event) {
    json eventData;
    eventData["roomId"] = event.roomId;
    eventData["uid"] = event.uid;
    
    std::string eventTypeStr;
    switch (event.type) {
        case RoomEventType::UserJoin:
            eventTypeStr = "UserJoin";
            break;
        case RoomEventType::UserLeave:
            eventTypeStr = "UserLeave";
            break;
        case RoomEventType::PublishStart:
            eventTypeStr = "PublishStart";
            break;
        case RoomEventType::PublishStop:
            eventTypeStr = "PublishStop";
            break;
        case RoomEventType::SubscribeStart:
            eventTypeStr = "SubscribeStart";
            break;
        case RoomEventType::SubscribeStop:
            eventTypeStr = "SubscribeStop";
            break;
        default:
            eventTypeStr = "Unknown";
            break;
    }
    eventData["eventType"] = eventTypeStr;
    eventData["data"] = event.data;
    
    LOG_D("Room event: %s, roomId: %s, uid: %s", eventTypeStr.c_str(), event.roomId.c_str(), event.uid.c_str());
    sendSseEvent("room_event", eventData);
}

// only test now
void HttpApiSrv::httpapiAdminV1Status(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    std::string uri = req.getPath();
    LOG_D("http_handle[%s][%s]", req.getMethodStr().c_str(), req.getPath().c_str() );
    std::string content = "{\"code\":200}";
    resp->swapContent(content);
}

void HttpApiSrv::httpapiTest(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    std::string uri = req.getPath();
    LOG_I("http_handle[%s][%s]", req.getMethodStr().c_str(), req.getPath().c_str() );
    std::string content = "{\"code\":200}";
    resp->swapContent(content);
}

void HttpApiSrv::handleOptions(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    httpapi_resp_append_hdr(resp);
    resp->swapContent("");
}

bool HttpApiSrv::stop(){
    m_sse_timer->close([](uv::Timer *t) {});
    m_sse_clients.clear();
    
    m_http_srv->close([](){
        LOG_I("http api srv on stoped");
    });
    return true;
}

HttpApiSrv::HttpApiSrv(EnvironmentBase* _env, uint16_t http_port): HttpApiSrv(_env, "","",http_port, 0){
}

HttpApiSrv::HttpApiSrv(EnvironmentBase *_env, std::string _crt_file, std::string _key_file, uint16_t http_port, uint16_t https_port){
    m_env = _env;
    m_http_srv = std::make_shared<uv::http::HttpServer>(_crt_file, _key_file,  m_env->getCtx()
        , uv::SocketAddr("0.0.0.0", http_port)
        , uv::SocketAddr("0.0.0.0", https_port));
    run();
    m_http_srv->listen();
    LOG_I("http server is listen: http://localhost:%d, https://localhost:%d", http_port, https_port);
}

void HttpApiSrv::run() {
    initCmdMap();

    m_http_srv->Get("/", std::bind(&HttpApiSrv::httpapiWebHtml, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Get("/static/*", std::bind(&HttpApiSrv::httpapiWebHtml, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Get("/assets/*", std::bind(&HttpApiSrv::httpapiWebHtml, this, std::placeholders::_1, std::placeholders::_2));

    m_http_srv->Options("/*", std::bind(&HttpApiSrv::handleOptions, this, std::placeholders::_1, std::placeholders::_2));
    // WHIP/WHEP endpoints (draft-ietf-wish-whip-20).
    m_http_srv->Post("/whip/*", std::bind(&HttpApiSrv::whipPublishHandle, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Delete("/whip/*", std::bind(&HttpApiSrv::whipUnpublishHandle, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Post("/whep/*", std::bind(&HttpApiSrv::whepSubscribeHandle, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Delete("/whep/*", std::bind(&HttpApiSrv::whepUnsubscribeHandle, this, std::placeholders::_1, std::placeholders::_2));
    // PATCH (trickle ICE) is not supported and rejected with 405.
    m_http_srv->Patch("/whip/*", std::bind(&HttpApiSrv::rtcMethodNotAllowedHandle, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Patch("/whep/*", std::bind(&HttpApiSrv::rtcMethodNotAllowedHandle, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Post("/api/v1/run_cmd", std::bind(&HttpApiSrv::handleRunCmd, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Post("/api/v1/sys_info", std::bind(&HttpApiSrv::handleGetInfo, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Get("/api/v1/rtc/publisher", std::bind(&HttpApiSrv::httpapiWebrtcPublisherHandle, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Get("/api/v1/rtc/subscriber", std::bind(&HttpApiSrv::httpapiWebrtcSubscriberHandle, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Get("/api/v1/rtc/room", std::bind(&HttpApiSrv::httpapiWebrtcRoomHandle, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Get("/capabilities", std::bind(&HttpApiSrv::httpapiCapabilities, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Get("/api/v1/streams", std::bind(&HttpApiSrv::httpapiStreams, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Get("/admin/v1/status", std::bind(&HttpApiSrv::httpapiAdminV1Status, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Get("/api/v1/test", std::bind(&HttpApiSrv::httpapiTest, this, std::placeholders::_1, std::placeholders::_2));
#if _X_SUP_GB_
    m_http_srv->Get("/api/v1/gb/status", std::bind(&HttpApiSrv::httpapiGetGbStatus, this, std::placeholders::_1, std::placeholders::_2));
#endif
    // SSE endpoint; "/api/v1/sse/events" is the canonical path used by the
    // web UI (must be registered before the "/*" static-file fallback).
    m_http_srv->Get("/api/v1/sse", std::bind(&HttpApiSrv::handleSse, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Get("/api/v1/sse/events", std::bind(&HttpApiSrv::handleSse, this, std::placeholders::_1, std::placeholders::_2));
    
    m_http_srv->Get("/*", std::bind(&HttpApiSrv::httpapiWebHtml, this, std::placeholders::_1, std::placeholders::_2));
    
    m_sse_timer = std::make_shared<uv::Timer>(m_env->getCtx(), 2000, 2000, [this](uv::Timer *timer) {
        this->sseHeartbeatAndCleanup();
    });
    m_sse_timer->start();
}

}
