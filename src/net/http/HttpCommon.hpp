#ifdef __FOR_OVER_H_

#ifndef HTTP_COMMOM_HPP
#define HTTP_COMMOM_HPP
#include "TcpSession.hpp"
#include "DataBuffer.hpp"
#include "HttpSession.hpp"
#include "logger.hpp"
#include <string>
#include <unordered_map>
#include <stdint.h>
#include <sstream>
#include <map>

class HttpRequest
{
friend class HttpSession;
public:
    HttpRequest(HttpSession* session) {
        session_ = session;
    }
    ~HttpRequest() {
    }

public:
    void try_read(tcp_session_callbackI* callback) {
        callback_ = callback;
        session_->try_read();
        return;
    }

    std::string remote_address() const {
        auto remote_ep = session_->remote_endpoint();
        std::string remote_address;
        
        make_endpoint_string(remote_ep, remote_address);
        return remote_address;
    }

public:
    std::string method_;
    std::string uri_;
    std::map<std::string, std::string> params;
    std::string version_;
    char* content_body_ = nullptr;
    int content_length_ = 0;
    std::unordered_map<std::string, std::string> headers_;

private:
    HttpSession* session_;
    tcp_session_callbackI* callback_;
};

class HttpResponse
{
public:
    HttpResponse(HttpSession* session) {
        session_ = session;
    }
    ~HttpResponse() {
    }

public:
    void set_status_code(int status_code) { status_code_ = status_code; }
    void set_status(const std::string& status) { status_ = status; }
    void add_header(const std::string& key, const std::string& value) { headers_[key] = value; }
    std::unordered_map<std::string, std::string> headers() { return headers_; }

    int write(const char* data, size_t len, bool continue_flag = false) {
        std::stringstream ss;

        continue_flag_ = continue_flag;
        if (is_close_ || session_ == nullptr) {
            return -1;
        }

        if (!written_header_) {
            ss << proto_ << "/" << version_ << " " << status_code_ << " " << status_ << "\r\n";
            if (!continue_flag) {
                ss << "Content-Length:" << len  << "\r\n";
            }
            
            for (const auto& header : headers_) {
                ss << header.first << ": " << header.second << "\r\n";
            }
            ss << "\r\n";
            size_t len = ss.str().length();
            remain_bytes_ += len;
            session_->write(ss.str().c_str(), len);
            written_header_ = true;
        }

        if (data && len > 0) {
            remain_bytes_ += len;
            session_->write(data, len);
        }
        
        return 0;
    }

    void close() {
        if (is_close_) {
            return;
        }
        is_close_ = true;
        session_->close();
        session_ = nullptr;
    }

    void set_close(bool flag) {
        is_close_ = flag;
        session_ = nullptr;
    }
    void send(int code_, std::string& cont_){
        set_status_code(code_);
        write( cont_.c_str(), cont_.length());
    }
private:
    bool is_close_ = false;
    bool written_header_ = false;
    std::string status_  = "OK";  // e.g. "OK"
    int status_code_     = 200;     // e.g. 200
    std::string proto_   = "HTTP";   // e.g. "HTTP"
    std::string version_ = "1.1"; // e.g. "1.1"
    std::unordered_map<std::string, std::string> headers_; //headers

public:
    HttpSession* session_;
    bool continue_flag_ = false;
    int64_t remain_bytes_ = 0;
};

using HTTP_HANDLE_Ptr = void (*)(const HttpRequest* request, std::shared_ptr<HttpResponse> response_ptr);

inline std::string get_uri(std::string& uri) {
    if (uri == "/") {
        return uri;
    }
    size_t pos = uri.find("/");
    if (pos == 0) {
        uri = uri.substr(1);
    }
    pos = uri.rfind("/");
    if (pos == (uri.length() - 1)) {
        uri = uri.substr(0, pos);
    }

    return uri;
}

#endif
#endif
