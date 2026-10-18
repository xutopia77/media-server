#ifdef __FOR_OVER_H_

#ifndef HTTP_SERVER_HPP
#define HTTP_SERVER_HPP
#include "net/tcp/TcpSrv.hpp"
#include "TcpSession.hpp"
#include "DataBuffer.hpp"
#include "HttpCommon.hpp"
#include "stringex.hpp"
#include "logger.hpp"
#include "TimerInterf.hpp"

#include <stdint.h>
#include <memory>
#include <unordered_map>
#include <vector>
#include <string>
#include <iostream>
#include <assert.h>

class HttpSession;
class HttpCallbackI
{
public:
    virtual void on_close(boost::asio::ip::tcp::endpoint endpoint) = 0;
    virtual HTTP_HANDLE_Ptr get_handle(HttpRequest* request) = 0;
};

class HttpSrv : public TcpSrvCallbackI, public HttpCallbackI, public TimerInterface
{
public:
    HttpSrv(boost::asio::io_context& io_context, uint16_t port);
    HttpSrv(boost::asio::io_context& io_context, uint16_t port,
            const std::string& cert_file, const std::string& key_file);
    virtual ~HttpSrv();

public:
    void add_get_handle(std::string uri, HTTP_HANDLE_Ptr handle_func);
    void add_post_handle(std::string uri, HTTP_HANDLE_Ptr handle_func);

public:
    virtual void on_timer() override;

protected://TcpSrvCallbackI
    virtual void on_accept(int ret_code, boost::asio::ip::tcp::socket socket) override;
    virtual void on_accept_ssl(int ret_code, boost::asio::ssl::stream<boost::asio::ip::tcp::socket> socket) override;

protected://HttpCallbackI
    virtual void on_close(boost::asio::ip::tcp::endpoint endpoint) override;
    virtual HTTP_HANDLE_Ptr get_handle(HttpRequest* request) override;

private:
    std::shared_ptr<TcpSrv> server_;
    std::unordered_map< std::string, std::shared_ptr<HttpSession> > session_ptr_map_;
    std::unordered_map< std::string, HTTP_HANDLE_Ptr > get_handle_map_;
    std::unordered_map< std::string, HTTP_HANDLE_Ptr > post_handle_map_;
};

#endif //HTTP_SERVER_HPP

#endif
