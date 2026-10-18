#ifndef HTTP_FLV_SRV_HPP
#define HTTP_FLV_SRV_HPP
#include "EnvironmentBase.h"
#include "Fileplay.h"
#include "HttpflvWriter.hpp"
#include "Response.hpp"
#include "flv_mux.hpp"
#include "HttpSrv.hpp"
#include "MediaPkt.hpp"
#include "TimerInterf.hpp"
#include <cstdint>
#include <fstream>
#include <memory>
#include <string>
#include <unordered_map>
namespace nsMedia {
namespace _nsHttpFlv {
class FlvDecPlay : public FileSourceCbkI {
    private: 
        EnvironmentBase* m_env = nullptr;
        FileSource::Ptr m_file_src;
        std::shared_ptr<uv::http::Response> m_resp;
        
    public:
        std::string m_app_id = "2001";
        std::string m_stream_id = "16840";
    public:
        using Ptr = std::shared_ptr<FlvDecPlay>;
        FlvDecPlay(EnvironmentBase*  _env){
            m_env = _env;
        }
        virtual void handle_media_pkt(MediaPkt::Ptr _pkt) override;
        bool start(std::shared_ptr<uv::http::Response> resp, std::string& filename);
        bool close();
    };

struct RangeInfo {
    size_t start = 0;
    size_t end = 0;
    bool valid = false;
};

class FlvFileSession : public std::enable_shared_from_this<FlvFileSession> {
public:
    using Ptr = std::shared_ptr<FlvFileSession>;
    using CloseCallback = std::function<void(const std::string&)>;

    FlvFileSession(const std::string& sessionId, const std::string& filePath);
    ~FlvFileSession();

    bool open();
    void close();
    
    size_t getFileSize() const { return m_fileSize; }
    const std::string& getSessionId() const { return m_sessionId; }
    bool isOpen() const { return m_file.is_open(); }

    void sendRange(std::shared_ptr<uv::http::Response> resp, size_t start, size_t end);
    void sendFullFile(std::shared_ptr<uv::http::Response> resp);
    
    void setCloseCallback(CloseCallback cb) { m_closeCallback = cb; }

private:
    std::string m_sessionId;
    std::string m_filePath;
    std::ifstream m_file;
    size_t m_fileSize = 0;
    CloseCallback m_closeCallback = nullptr;
    
    std::shared_ptr<uv::http::Response> m_resp;
    size_t m_sendStart = 0;
    size_t m_sendEnd = 0;
    size_t m_sendRemaining = 0;
    size_t m_sendTotal = 0;
    std::vector<char> m_sendBuffer;
    
    bool sendFileRange(std::shared_ptr<uv::http::Response> resp, size_t start, size_t end);
    void sendNextChunk();
    void onWriteComplete(int status);
};
}

class HttpflvSrv : public TimerInterface {
public:
    using Ptr = std::shared_ptr<HttpflvSrv>;
    std::string m_file_path;
    // injected by MediaSrv: try to start the on-demand playback of
    // ./data/in/<stream> published as "<app>/<stream>" (media file names
    // only). Returns false when the file is missing or the request is invalid.
    using FileplayReqCb = std::function<bool(const std::string &app, const std::string &stream)>;
    void set_fileplay_req_cb(FileplayReqCb cb) { m_fileplay_req_cb = cb; }

    HttpflvSrv(EnvironmentBase *_env, uint16_t port);
    virtual ~HttpflvSrv();
    bool stop();

private:
    EnvironmentBase *m_env = nullptr;
    std::unordered_map<std::string, HttpflvWriter::Ptr> m_wr_map;
    std::unordered_map<std::string, _nsHttpFlv::FlvFileSession::Ptr> m_file_sessions;
    
    struct PlayReq{
        std::string type;
        std::string app_id;
        std::string stream_id;
        std::string file;
        bool b_re=false;
    };

public:
    virtual void on_timer() override;

private:
    PlayReq parse_req_url(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void run(uint16_t _port);
    void on_check_alive();
    void on_wr_close(std::string _id);
    void on_file_session_close(const std::string& sessionId);
    bool create_wr(std::string key, std::shared_ptr<uv::http::Response>& resp);
    
    std::shared_ptr<uv::http::HttpServer> m_http_srv = nullptr;
    
    void handle_options(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void handle_flv(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void handle_flv_real(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void handle_flv_dec(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void handle_flv_test(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    void handle_head_flv(uv::http::Request &req, std::shared_ptr<uv::http::Response> resp);
    
    _nsHttpFlv::RangeInfo parseRangeHeader(const std::string& rangeHeader, size_t fileSize);
    std::string generateSessionId();
    FileplayReqCb m_fileplay_req_cb;

    _nsHttpFlv::FlvDecPlay::Ptr m_file_dec_pay;
};
}
#endif
