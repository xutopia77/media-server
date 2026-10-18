
#include "../include/http/HttpClient.hpp"
#include <memory>

namespace uv{
namespace http{


HttpRequest::HttpRequest(EventLoop* loop)
    :client_(new TcpCli(loop)),
    callback_(nullptr),
    isConnected(false)
{
    buffer_.resize(20480);
}

HttpRequest::~HttpRequest()
{
    if (isConnected)
    {
        client_->close([](TcpCli* client)
        {
            delete client;
        });
    }
    else
    {
        delete client_;
    }
}

bool HttpRequest::parseUrl(const std::string& url, std::string& ip, int& port, std::string& path)
{
    // URL format: "http://ip:port/path"
    const std::string prefix = "http://";
    if (url.compare(0, prefix.size(), prefix) != 0) {
        return false;
    }
    
    std::string afterPrefix = url.substr(prefix.size());
    
    // Find path separator
    size_t slashPos = afterPrefix.find('/');
    std::string hostPort;
    if (slashPos != std::string::npos) {
        hostPort = afterPrefix.substr(0, slashPos);
        path = afterPrefix.substr(slashPos);
    } else {
        hostPort = afterPrefix;
        path = "/";
    }
    
    // Parse ip:port
    size_t colonPos = hostPort.find(':');
    if (colonPos != std::string::npos) {
        ip = hostPort.substr(0, colonPos);
        try {
            port = std::stoi(hostPort.substr(colonPos + 1));
        } catch (...) {
            return false;
        }
    } else {
        // Default port 80
        ip = hostPort;
        port = 80;
    }
    
    return !ip.empty();
}

void HttpRequest::Req(std::shared_ptr<Request> req)
{
    req_ = req;
    buffer_.clear();
    
    // Parse URL from request
    std::string ip;
    int port;
    std::string path;
    
    if (!parseUrl(req->getUrl(), ip, port, path)) {
        onResp(ConnectFail, nullptr);
        return;
    }
    
    // Update request path
    req->setPath(path);
    
    client_->set_status_cbk(std::bind(&HttpRequest::onConnectStatus,this,std::placeholders::_1));
    client_->set_msg_cbk(std::bind(&HttpRequest::onMessage, this, std::placeholders::_1, std::placeholders::_2));
    
    SocketAddr addr(ip, port);
    client_->connect(addr);
}

void HttpRequest::setOnResp(OnRespCallback callback)
{
    callback_ = callback;
}

void HttpRequest::onResp(ReqResult rst, Response* resp)
{
    if (nullptr != callback_)
    {
        callback_(rst, resp);
    }
}

void HttpRequest::onConnectStatus(TcpConStatus status)
{
    if (status == TcpConStatus::Success)
    {
        isConnected = true;
        std::string str;
        req_->pack(str);
        client_->write(str.c_str(), (unsigned int)str.size(),[this](WriteInfo& info)
        {
            if (0 != info.status)
            {
                onResp(WriteFail, nullptr);
                NET_LOG_E("Http Write error :%s", std::string(EventLoop::GetErrorMessage(info.status)).c_str());
            }
        });
    }
    else if (status == TcpConStatus::Error)
    {
        isConnected = false;
        onResp(ConnectFail, nullptr);
    }
    else
    {
        isConnected = false;
        Response resp;
        if (0 == resp.unpack(buffer_))
        {
            onResp(Success, &resp);
        }
        else
        {
            onResp(ParseFail, nullptr);
        }
    }
}

void HttpRequest::onMessage(const char* data, ssize_t size)
{
    buffer_.append(data, size);

    Response resp;
    auto rst = resp.unpackAndCompleted(buffer_);
    if (rst == ParseResult::Success)
    {
        onResp(Success, &resp);
    }
    else if (rst == ParseResult::Error)
    {
        NET_LOG_E("parse http's response error.");
        buffer_.clear();
    }
}
}
}
