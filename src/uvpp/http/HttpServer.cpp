#include "../include/http/HttpServer.hpp"
#include "EventLoop.hpp"
#include "Response.hpp"
#include "SocketAddr.hpp"
#include "TcpSrv.hpp"
#include "logger.hpp"
#include <functional>
#include <memory>
#include <sstream>

namespace uv{
namespace http{

void HttpServer::Get(std::string path, OnHttpReqCallback callback) {
    route_[Method::Get].set(path, callback);
}

void HttpServer::Post(std::string path, OnHttpReqCallback callback) {
    route_[Method::Post].set(path, callback);
}

void HttpServer::Head(std::string path, OnHttpReqCallback callback) {
    route_[Method::Head].set(path, callback);
}

void HttpServer::Put(std::string path, OnHttpReqCallback callback) {
    route_[Method::Put].set(path, callback);
}

void HttpServer::Delete(std::string path, OnHttpReqCallback callback) {
    route_[Method::Delete].set(path, callback);
}

void HttpServer::Connect(std::string path, OnHttpReqCallback callback) {
    route_[Method::Connect].set(path, callback);
}

void HttpServer::Options(std::string path, OnHttpReqCallback callback) {
    route_[Method::Options].set(path, callback);
}

void HttpServer::Trace(std::string path, OnHttpReqCallback callback) {
    route_[Method::Trace].set(path, callback);
}

void HttpServer::Patch(std::string path, OnHttpReqCallback callback) {
    route_[Method::Patch].set(path, callback);
}

void HttpServer::close_session(const std::string& _con_name ){
    m_tcp_srv->close_con(_con_name);
}

void HttpServer::onMesage(TcpConnectionPtr conn, const char *data, ssize_t size) {
    auto packetbuf = conn->getPacketBuffer();
    if (nullptr == packetbuf) {
        NET_LOG_E("http server need use data buffer.");
        return;
    }
    packetbuf->append(data, size);
    std::string out;
    packetbuf->readBufferN(out, packetbuf->readSize());
    Request req;
    auto rst = req.unpackAndCompleted(out);
    if (ParseResult::Error == rst) {
        //parse error,clear buffer.
        packetbuf->clear();
    }
    else if (ParseResult::Success == rst) {
        packetbuf->clear();
        //搜寻回调函数
        OnHttpReqCallback callback(nullptr);
        if (route_[req.getMethod()].get(req.getPath(), callback)) {
            if (nullptr != callback) {
                // Response resp;
                std::shared_ptr<Response> resp = std::make_shared<Response>();
                resp->setConn(conn, std::bind(&TcpSrv::close_con, m_tcp_srv, std::placeholders::_1));
                callback(req, resp);
                std::string respData;
                resp->pack(respData);
                std::string connName = conn->Name();
                if (resp->m_headerSent) {
                }
                else if (resp->m_bContinue) {
                    conn->write(respData.c_str(), respData.size(), nullptr);
                }
                else {
                    conn->write(respData.c_str(), respData.size(), [this, connName](WriteInfo &) {
                        close_session(connName);
                    });
                }
            }
        }
        else {
            LOG_W("not find %d, %s", req.getMethod(),  req.getPath().c_str());
        }
    }
    else
        ; //parse fail.
}

void HttpServer::close(std::function<void()> _cbk) { 
    if(m_tcp_srv){
        m_tcp_srv->close(_cbk); 
    }
    if(m_ssl_tcp_srv){
        m_ssl_tcp_srv->close(_cbk); 
    }
}

HttpServer::HttpServer(EventLoop *loop, SocketAddr _http_addr) : HttpServer("", "", loop, _http_addr, SocketAddr()) {}

HttpServer::HttpServer(std::string _crt_file, std::string _key_file, EventLoop *_loop, SocketAddr _https_addr) :
    HttpServer(_crt_file, _key_file, _loop, SocketAddr(), _https_addr) {}
HttpServer::HttpServer(std::string _crt_file, std::string _key_file, EventLoop *_loop, SocketAddr _http_addr,
                       SocketAddr _https_addr) {
    m_env = _loop;
    if (_crt_file.empty() || _key_file.empty()) {
        m_b_ssl = false;
    }
    else {
        m_b_ssl = true;
    }
    m_crt_file = _crt_file;
    m_key_file = _key_file;
    m_https_addr = _https_addr;
    m_http_addr = _http_addr;
}

bool HttpServer::listen() {
    bool bReHttps = false;
    if (m_b_ssl) {
        m_ssl_tcp_srv = TcpSrv::New(m_crt_file, m_key_file, m_env);
        m_ssl_tcp_srv->SetBufferMode(GlobalConfig::BufferMode::CycleBuffer);
        m_ssl_tcp_srv->set_msg_cbk(std::bind(&HttpServer::onMesage, this, std::placeholders::_1, std::placeholders::_2,
                                         std::placeholders::_3));
        bReHttps = m_ssl_tcp_srv->bindAndListen(m_https_addr);
        if (!bReHttps) {
            NET_LOG_E("https srv listen %s err", m_https_addr.to_string().c_str() );
            return bReHttps;
        }
    }
    else {
        if (m_http_addr.getPort() == 0) {
            NET_LOG_D("err, no srv listen");
            return false;
        }
    }
    if (m_http_addr.getPort() == 0) {
        return true;
    }

    m_tcp_srv = TcpSrv::New(m_env);
    m_tcp_srv->SetBufferMode(GlobalConfig::BufferMode::CycleBuffer);
    m_tcp_srv->set_msg_cbk(
        std::bind(&HttpServer::onMesage, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3));
    bool bReHttp = m_tcp_srv->bindAndListen(m_http_addr);

    std::stringstream ss;
    if (m_b_ssl) {
        ss << "https srv listen " << m_https_addr.to_string()<< " " << (bReHttps ? "success" : "failed") << ",";
    }
    else {
        bReHttps = true;
    }
    ss << "http srv listen " << m_http_addr.to_string()<< " " << (bReHttp ? "success" : "failed") << "";
    NET_LOG_D("%s", ss.str().c_str());
    return bReHttp && bReHttps;

}
}}