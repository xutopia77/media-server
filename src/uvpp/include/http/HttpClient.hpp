#ifndef UV_HTTP_CLIENT_HPP
#define UV_HTTP_CLIENT_HPP

#include "../TcpCli.hpp"
#include "Request.hpp"
#include "Response.hpp"

namespace uv
{
namespace http
{

class HttpRequest
{
public:
    enum ReqResult
    {
        Success = 0,
        ConnectFail = 1,
        ParseFail = 2,
        Unknow = 3,
        WriteFail=4,
    };
    using OnRespCallback = std::function<void(ReqResult, Response*)>;
public:
    HttpRequest(EventLoop* loop);
    virtual ~HttpRequest();

    void Req(std::shared_ptr<Request> req);

    void setOnResp(OnRespCallback callback);

private:
    TcpCli* client_;
    OnRespCallback callback_;
    std::shared_ptr<Request> req_;
    std::string buffer_;

private:
    void onResp(ReqResult rst, Response* resp);
    void onConnectStatus(TcpConStatus status);
    void onMessage(const char* data, ssize_t size);
    bool parseUrl(const std::string& url, std::string& ip, int& port, std::string& path);
    bool isConnected;
};

}
}
#endif
