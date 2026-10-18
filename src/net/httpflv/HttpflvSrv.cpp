#include "HttpflvSrv.hpp"
#include "Dvr.h"
#include "Response.hpp"
#include "Timer.hpp"
#include "HttpflvWriter.hpp"
#include "av.hpp"
#include "ByteStream.hpp"
#include "flv_mux.hpp"
#include "H264Header.hpp"
#include "MediaPkt.hpp"
#include "StreamMgr.hpp"
#include "logger.hpp"
#include "stringex.hpp"
#include "uuid.hpp"
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace nsMedia {

namespace {

void http_flv_make_resp_hdr(std::shared_ptr<uv::http::Response> &resp) {
    resp->setVersion(uv::http::HttpVersion::Http1_1);
    resp->appendHead("Vary", "Origin");
    resp->appendHead("Vary", "Access-Control-Request-Method");
    resp->appendHead("Vary", "Access-Control-Request-Headers");
    resp->appendHead("Access-Control-Allow-Origin", "*");
    resp->appendHead("Access-Control-Allow-Methods", "GET, HEAD, POST, OPTIONS");
    resp->appendHead("Access-Control-Allow-Headers", "*");
    resp->appendHead("Access-Control-Expose-Headers", "Content-Range, Accept-Ranges, Content-Length");
}

/**
 * @brief make http flv response header with range
 * @param resp resp
 */
void http_flv_make_resp_hdr_with_range(std::shared_ptr<uv::http::Response> &resp) {
    http_flv_make_resp_hdr(resp);
    resp->appendHead("Accept-Ranges", "bytes");
}
} // namespace

namespace _nsHttpFlv {

void FlvDecPlay::handle_media_pkt(MediaPkt::Ptr _pkt) {
    StreamMgr::writer_media_packet(_pkt);
}

bool FlvDecPlay::start(std::shared_ptr<uv::http::Response> resp, std::string &filename) {
    m_resp = resp;
    std::string key = m_app_id + "/" + m_stream_id;
    std::string uuid = make_uuid();

    m_file_src = std::make_shared<FileSource>(m_env, this);
    m_file_src->m_filename = filename;
    m_file_src->m_app = m_app_id;
    m_file_src->m_streamname = m_stream_id;
    bool bRe = m_file_src->start();
    return bRe;
}

bool FlvDecPlay::close() {
    return m_file_src->close();
}

FlvFileSession::FlvFileSession(const std::string& sessionId, const std::string& filePath)
    : m_sessionId(sessionId), m_filePath(filePath) {
}

FlvFileSession::~FlvFileSession() {
    close();
}

bool FlvFileSession::open() {
    m_file.open(m_filePath, std::ios::binary | std::ios::ate);
    if (!m_file.is_open()) {
        return false;
    }
    m_fileSize = static_cast<size_t>(m_file.tellg());
    m_file.seekg(0, std::ios::beg);
    return true;
}

void FlvFileSession::close() {
    if (m_file.is_open()) {
        m_file.close();
    }
    if (m_closeCallback) {
        m_closeCallback(m_sessionId);
    }
}

void FlvFileSession::sendFullFile(std::shared_ptr<uv::http::Response> resp) {
    LOG_I("sendFullFile called, fileSize=%zu", m_fileSize);
    sendFileRange(resp, 0, m_fileSize - 1);
}

void FlvFileSession::sendRange(std::shared_ptr<uv::http::Response> resp, size_t start, size_t end) {
    if (start >= m_fileSize) {
        resp->setStatus(uv::http::Response::Code::_416, "Requested Range Not Satisfiable");
        resp->appendHead(std::string("Content-Range"), std::string("bytes */" + std::to_string(m_fileSize)));
        resp->swapContent("");
        return;
    }
    
    if (end >= m_fileSize) {
        end = m_fileSize - 1;
    }
    
    sendFileRange(resp, start, end);
}

bool FlvFileSession::sendFileRange(std::shared_ptr<uv::http::Response> resp, size_t start, size_t end) {
    size_t contentLength = end - start + 1;
    
    resp->setStatus(uv::http::Response::Code::_206, "Partial Content");
    
    resp->appendHead(std::string("Content-Range"), 
                     std::string("bytes " + std::to_string(start) + "-" + 
                                std::to_string(end) + "/" + std::to_string(m_fileSize)));
    resp->appendHead(std::string("Content-Length"), std::to_string(contentLength));
    resp->appendHead(std::string("Accept-Ranges"), std::string("bytes"));
    resp->m_bContinue = true;
    
    std::string header;
    resp->pack(header);
    if (!resp->send(header)) {
        LOG_E("Failed to send header");
        return false;
    }
    resp->m_headerSent = true;
    
    m_resp = resp;
    m_sendStart = start;
    m_sendEnd = end;
    m_sendRemaining = contentLength;
    m_sendTotal = 0;
    m_sendBuffer.resize(64 * 1024);
    
    m_file.seekg(static_cast<std::streampos>(start), std::ios::beg);
    
    sendNextChunk();
    return true;
}

void FlvFileSession::sendNextChunk() {

    if (m_sendRemaining == 0 || !m_file.is_open() || !m_resp) {
        return;
    }
    
    const size_t bufferSize = 64 * 1024;
    size_t toRead = std::min(m_sendRemaining, bufferSize);
    m_file.read(m_sendBuffer.data(), toRead);
    size_t bytesRead = static_cast<size_t>(m_file.gcount());
    
    if (bytesRead == 0) {
        LOG_E("File read returned 0 bytes, remaining=%zu", m_sendRemaining);
        return;
    }
    
    auto self = shared_from_this();
    bool result = m_resp->sendAsync(m_sendBuffer.data(), bytesRead, [self, bytesRead](int status) {
        LOG_I("Async write callback, status=%d, bytesRead=%zu", status, bytesRead);
        self->onWriteComplete(status);
    });

    if (!result) {
        LOG_E("Failed to queue async write, sent=%zu, remaining=%zu", 
               m_sendTotal, m_sendRemaining);
        return;
    }
    
    m_sendRemaining -= bytesRead;
    m_sendTotal += bytesRead;
}

void FlvFileSession::onWriteComplete(int status) {
    if (status != 0) {
        LOG_E("Write failed with status=%d, sent=%zu, remaining=%zu", 
               status, m_sendTotal, m_sendRemaining);
        return;
    }
    
    sendNextChunk();
}

} // namespace _nsHttpFlv

void HttpflvSrv::on_wr_close(std::string _id) {
    LOG_I("flv wr close id=%s", _id.c_str());
    m_wr_map.erase(_id);
    StreamMgr::remove_player(_id);
    if (m_file_dec_pay) {
        m_file_dec_pay->close();
    }
}

void HttpflvSrv::on_file_session_close(const std::string& sessionId) {
    LOG_I("flv file session close id=%s", sessionId.c_str());
    m_file_sessions.erase(sessionId);
}

bool HttpflvSrv::create_wr(std::string key, std::shared_ptr<uv::http::Response> &resp) {
    auto writer_p = std::make_shared<HttpflvWriter>(key, resp);
    writer_p->m_on_close_cbk = std::bind(&HttpflvSrv::on_wr_close, this, std::placeholders::_1);
    // keyed by unique writer id: stream key may collide on concurrent pulls
    m_wr_map.insert(std::make_pair(writer_p->get_writerid(), writer_p));
    StreamMgr::add_player(writer_p);
    return true;
}

void HttpflvSrv::handle_flv_real(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp) {
    http_flv_make_resp_hdr(resp);
    auto playreq = parse_req_url(req, resp);
    if (!playreq.b_re) {
        return;
    }
    std::string key = playreq.app_id + "/" + playreq.stream_id;
    LOG_I("http flv request key:%s", key.c_str());

    // On-demand fileplay: a "app/<media-file>" key with no local publisher is
    // backed by ./data/in/<stream>. Start (or reuse) the play; answer 404
    // when the file is missing. Anything else keeps the plain live behavior
    // (wait for a publisher / rtmp relay).
    if (!StreamMgr::has_publisher(key)
        && FileplayMgr::is_media_stream_name(playreq.stream_id)) {
        bool started = m_fileplay_req_cb && m_fileplay_req_cb(playreq.app_id, playreq.stream_id);
        if (!started) {
            LOG_W("http flv fileplay request fail, 404, key:%s", key.c_str());
            resp->setStatus(uv::http::Response::Code::_404, "Not Found");
            resp->swapContent("");
            return;
        }
    }

    resp->setStatus(uv::http::Response::Code::_200, "OK");
    resp->swapContent("", true);
    create_wr(key, resp);
}

std::string HttpflvSrv::generateSessionId() {
    return make_uuid();
}

_nsHttpFlv::RangeInfo HttpflvSrv::parseRangeHeader(const std::string& rangeHeader, size_t fileSize) {
    _nsHttpFlv::RangeInfo info;
    info.valid = false;
    
    if (rangeHeader.empty() || rangeHeader.substr(0, 6) != "bytes=") {
        return info;
    }
    
    std::string rangeSpec = rangeHeader.substr(6);
    
    size_t dashPos = rangeSpec.find('-');
    if (dashPos == std::string::npos) {
        return info;
    }
    
    std::string startStr = rangeSpec.substr(0, dashPos);
    std::string endStr = rangeSpec.substr(dashPos + 1);
    
    try {
        if (startStr.empty()) {
            size_t suffixLength = std::stoull(endStr);
            if (suffixLength > fileSize) {
                suffixLength = fileSize;
            }
            info.start = fileSize - suffixLength;
            info.end = fileSize - 1;
        } else {
            info.start = std::stoull(startStr);
            if (endStr.empty()) {
                info.end = fileSize - 1;
            } else {
                info.end = std::stoull(endStr);
            }
        }
        
        if (info.start <= info.end && info.start < fileSize) {
            info.valid = true;
        }
    } catch (...) {
        return info;
    }
    
    return info;
}

/**
 * @brief process flv file request
 *  response with flv file content
 * @param req req
 * @param resp resp
 */
void HttpflvSrv::handle_flv(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp) {
    http_flv_make_resp_hdr_with_range(resp);

    auto playreq = parse_req_url(req, resp);
    if (!playreq.b_re) {
        return;
    }
    
    LOG_I("flv file = %s", playreq.file.c_str());
    
    std::string sessionId = generateSessionId();
    auto session = std::make_shared<_nsHttpFlv::FlvFileSession>(sessionId, playreq.file);
    
    if (!session->open()) {
        LOG_W("open file err %s", playreq.file.c_str());
        resp->setStatus(uv::http::Response::Code::_404, "Not Found");
        resp->swapContent("");
        return;
    }
    
    session->setCloseCallback(std::bind(&HttpflvSrv::on_file_session_close, this, std::placeholders::_1));
    m_file_sessions[sessionId] = session;
    
    size_t fileSize = session->getFileSize();
    std::string rangeHeader = req.getHead("Range");
    
    if (rangeHeader.empty()) {
        LOG_I("No Range header, sending full file. Size: %zu", fileSize);
        session->sendFullFile(resp);
    } else {
        LOG_I("Range header: %s", rangeHeader.c_str());
        auto rangeInfo = parseRangeHeader(rangeHeader, fileSize);
        
        if (!rangeInfo.valid) {
            resp->setStatus(uv::http::Response::Code::_416, "Requested Range Not Satisfiable");
            resp->appendHead(std::string("Content-Range"), std::string("bytes */" + std::to_string(fileSize)));
            resp->swapContent("");
            session->close();
            return;
        }
        
        LOG_I("Sending range: %zu-%zu / %zu", rangeInfo.start, rangeInfo.end, fileSize);
        session->sendRange(resp, rangeInfo.start, rangeInfo.end);
    }
}

/**
 * @brief process flv file head request
 *  response with file size and content type
 * @param req req
 * @param resp resp
 */
void HttpflvSrv::handle_head_flv(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp) {
    http_flv_make_resp_hdr_with_range(resp);

    auto playreq = parse_req_url(req, resp);
    if (!playreq.b_re) {
        return;
    }
    
    std::ifstream file(playreq.file, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        LOG_W("open file err %s", playreq.file.c_str());
        resp->setStatus(uv::http::Response::Code::_404, "Not Found");
        resp->swapContent("");
        return;
    }
    
    size_t fileSize = static_cast<size_t>(file.tellg());
    file.close();
    
    resp->setStatus(uv::http::Response::Code::_200, "OK");
    resp->appendHead("Content-Length", std::to_string(fileSize));
    resp->appendHead("Content-Type", "video/x-flv");
    resp->swapContent("");
    
    LOG_I("HEAD request for %s, size: %zu", playreq.file.c_str(), fileSize);
}

/*
http://localhost:8090/flv/out.flv
http://localhost:8090/flv_dec/out.flv
http://localhost:8090/flv_real/out.flv
*/ 
HttpflvSrv::PlayReq HttpflvSrv::parse_req_url(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp) {
    PlayReq platreq;
    platreq.b_re = false;
    auto url_str = req.getPath();
    std::vector<std::string> url_field;

    auto func_url_parse_err = [&]() {
        std::stringstream ss;
        for (auto &x : url_field) {
            ss << "{" << x << "},";
        }
        LOG_W("unknown url %s", ss.str().c_str());
        resp->setStatus(uv::http::Response::Code::_400, "url parse err " + url_str);
    };
    LOG_I("flv play url:%s", url_str.c_str());
    string_split(url_str, "/", url_field);
    if( url_field.size() < 3 ){
        func_url_parse_err();
        return platreq;
    }
    if( url_field[1] == "flv" || url_field[1] == "flv_dec" )
    {
        platreq.file = m_file_path + "/" + url_field[2];
        platreq.b_re = true;
        return platreq;
    }

    if (url_field.size() < 4) {
        func_url_parse_err();
        return platreq;
    }

    platreq.type = url_field[1];
    if (platreq.type == "flv" || platreq.type == "flv_dec") {
        if (url_field.size() != 5) {
            func_url_parse_err();
            return platreq;
        }
        platreq.app_id = url_field[2];
        platreq.stream_id = url_field[3];
        platreq.file = m_file_path + "/" + url_field[4];

        auto pos = platreq.file.find(".flv");
        if (pos == std::string::npos) {
            LOG_E("http flv request uri error:%s", url_str.c_str());
            resp->setStatus(uv::http::Response::Code::_404, "url err");
            return platreq;
        }

        std::ifstream tmp_f;
        tmp_f.open(platreq.file, std::ios::binary);
        if (!tmp_f.is_open()) {
            LOG_W("open file err %s", platreq.file.c_str());
            resp->setStatus(uv::http::Response::Code::_404, "not find file");
            return platreq;
        }
        tmp_f.close();
    }
    else if (platreq.type == "flv_real") {
        if (url_field.size() != 4) {
            func_url_parse_err();
            return platreq;
        }
        platreq.app_id = url_field[2];
        platreq.stream_id = url_field[3];
    }
    platreq.b_re = true;
    return platreq;
}

void HttpflvSrv::handle_flv_test(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp) {
    LOG_I("handle flv srv test");
    std::string content = "{\"code\":200}";
    resp->swapContent(content);
}

void HttpflvSrv::handle_flv_dec(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp) {
    http_flv_make_resp_hdr(resp);
    auto playreq = parse_req_url(req, resp);
    if (!playreq.b_re) {
        return;
    }

    resp->setStatus(uv::http::Response::Code::_200, "OK");
    resp->swapContent("", true);
    m_file_dec_pay = std::make_shared<_nsHttpFlv::FlvDecPlay>(m_env);
    bool bRe = m_file_dec_pay->start(resp, playreq.file);
    LOG_I("file source start %d", bRe);
    std::string play_key = m_file_dec_pay->m_app_id + "/" + m_file_dec_pay->m_stream_id;
    create_wr(play_key, resp);
}

void HttpflvSrv::handle_options(uv::http::Request& req, std::shared_ptr<uv::http::Response> resp) {
    http_flv_make_resp_hdr(resp);
    resp->setStatus(uv::http::Response::Code::_200, "OK");
    resp->appendHead("Access-Control-Max-Age", "86400");
    resp->swapContent("");
}

void HttpflvSrv::on_timer() {
    on_check_alive();
}

void HttpflvSrv::on_check_alive() {
    auto iter = m_wr_map.begin();
    while (iter != m_wr_map.end()) {
        auto writer_p = iter->second;
        bool is_alive = writer_p->is_alive() && writer_p->is_conn_alive();
        if (!is_alive) {
            LOG_I("remove flv writer %p id:%s", writer_p.get(), writer_p->get_writerid().c_str());
            m_wr_map.erase(iter++);
            StreamMgr::remove_player(writer_p->get_writerid());
            writer_p = nullptr;
            continue;
        }
        iter++;
    }
    return;
}

bool HttpflvSrv::stop() {
    stop_timer();
    m_http_srv->close([]() {
        LOG_I("http flv srv on close");
    });
    return true;
}

HttpflvSrv::HttpflvSrv(EnvironmentBase *_env, uint16_t port) : TimerInterface(_env, 5000), m_env(_env) {
    run(port);
    start_timer();
}

HttpflvSrv::~HttpflvSrv() {
    m_file_sessions.clear();
}

void HttpflvSrv::run(uint16_t _port) {
    m_http_srv = std::make_shared<uv::http::HttpServer>(m_env->getCtx(), uv::SocketAddr("0.0.0.0", _port));
    m_http_srv->Options("/*", std::bind(&HttpflvSrv::handle_options, this, std::placeholders::_1, std::placeholders::_2));
    
    m_http_srv->Get("/flv_real/*",
                    std::bind(&HttpflvSrv::handle_flv_real, this, std::placeholders::_1, std::placeholders::_2));
    
    m_http_srv->Get("/flv/*", std::bind(&HttpflvSrv::handle_flv, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Head("/flv/*", std::bind(&HttpflvSrv::handle_head_flv, this, std::placeholders::_1, std::placeholders::_2));
    
    m_http_srv->Get("/flv_dec/*",
                    std::bind(&HttpflvSrv::handle_flv_dec, this, std::placeholders::_1, std::placeholders::_2));
    m_http_srv->Get("/flv_test",
                    std::bind(&HttpflvSrv::handle_flv_test, this, std::placeholders::_1, std::placeholders::_2));
    bool bRe = m_http_srv->listen();
    LOG_I("http flv server is listen:%d %s", _port, bRe ? "success" : "failed");
}


} // namespace nsMedia
