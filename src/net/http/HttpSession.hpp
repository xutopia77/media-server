#ifdef __FOR_OVER_H_

#ifndef HTTP_SESSION_HPP
#define HTTP_SESSION_HPP
#include "net/tcp/TcpSrv.hpp"
#include "TcpSession.hpp"
#include "DataBuffer.hpp"
#include "stringex.hpp"
#include "logger.hpp"
#include "SessionAliver.hpp"

#include <stdint.h>
#include <memory>
#include <unordered_map>
#include <vector>
#include <string>
#include <iostream>
#include <assert.h>


class HttpCallbackI;
class HttpRequest;
class HttpResponse;

class HttpSession : public tcp_session_callbackI, public SessionAliver
{
friend class HttpResponse;

public:
    HttpSession(boost::asio::ip::tcp::socket socket, HttpCallbackI* callback);
    HttpSession(boost::asio::ssl::stream<boost::asio::ip::tcp::socket> socket, HttpCallbackI* callback);
    virtual ~HttpSession();

public:
    void try_read();
    void write(const char* data, size_t len);
    void close();
    bool is_continue() { return continue_flag_; }
    boost::asio::ip::tcp::endpoint remote_endpoint() { return remote_endpoint_; }

protected://tcp_session_callbackI
    virtual void on_write(int ret_code, size_t sent_size) override;
    virtual void on_read(int ret_code, const char* data, size_t data_size) override;

private:
    int handle_request(const char* data, size_t data_size, bool& continue_flag);
    int analyze_header();

private:
    HttpCallbackI* callback_;
    std::shared_ptr<TcpBaseSession> session_ptr_;
    std::shared_ptr<HttpResponse> response_ptr_;
    DataBuffer header_data_;
    DataBuffer content_data_;
    HttpRequest* request_;
    int content_start_ = -1;

private:
    bool header_is_ready_ = false;
    bool is_closed_ = false;
    bool continue_flag_ = false;
    boost::asio::ip::tcp::endpoint remote_endpoint_;
};

#endif
#endif