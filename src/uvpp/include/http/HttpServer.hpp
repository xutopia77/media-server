#ifndef UV_HTTP_SERVER_HPP
#define UV_HTTP_SERVER_HPP

#include "../TcpSrv.hpp"
#include "EventLoop.hpp"
#include "RadixTree.hpp"
#include "Request.hpp"
#include "Response.hpp"
#include "SocketAddr.hpp"
#include <functional>
#include <memory>
#include <string>

namespace uv { namespace http {

class HttpServer {
private:
    std::shared_ptr<TcpSrv> m_tcp_srv = nullptr;
    std::shared_ptr<TcpSrv> m_ssl_tcp_srv = nullptr;
    std::string m_crt_file = "";
    std::string m_key_file = "";
    bool m_b_ssl= false;
    SocketAddr m_https_addr;
    SocketAddr m_http_addr;
    void close_session(const std::string& _con_name );
public:
    using OnHttpReqCallback = std::function<void(Request &, std::shared_ptr<Response>)>;
protected:
    
    EventLoop *m_env = nullptr;
    RadixTree<OnHttpReqCallback> route_[Method::Invalid];
    virtual void onMesage(TcpConnectionPtr conn, const char *data, ssize_t size);

public:
    void close(std::function<void()> _cbk);
    virtual bool listen();
public:
    HttpServer(EventLoop *_loop, SocketAddr _http_addr);
    HttpServer(std::string _crt_file, std::string _key_file, EventLoop *_loop, SocketAddr _https_addr);
    HttpServer(std::string _crt_file, std::string _key_file, EventLoop *_loop, SocketAddr _http_addr, SocketAddr _https_addr);
    virtual void Get(std::string path, OnHttpReqCallback callback);
    virtual void Post(std::string path, OnHttpReqCallback callback);
    virtual void Head(std::string path, OnHttpReqCallback callback);
    virtual void Put(std::string path, OnHttpReqCallback callback);
    virtual void Delete(std::string path, OnHttpReqCallback callback);
    virtual void Connect(std::string path, OnHttpReqCallback callback);
    virtual void Options(std::string path, OnHttpReqCallback callback);
    virtual void Trace(std::string path, OnHttpReqCallback callback);
    virtual void Patch(std::string path, OnHttpReqCallback callback);

};

}} // namespace uv::http
#endif
