#ifndef SIP_PROXY_H
#define SIP_PROXY_H

#include "SipPub.h"
#include <functional>
#include <string>

namespace nsSip {

// Native SIP message codec.
// SipReqProto parses one complete SIP request text and generates the wire
// format used by the GB28181 signaling flows. SipRespProto does the same for
// responses. Input must be a single complete message (see SipProxy.cpp
// sip_find_msg for stream framing).
class SipReqProto : public SipReq {
public:
    using Ptr = std::shared_ptr<SipReqProto>;
    struct GenParam {
        SipProxyInfo* m_info = nullptr;
    };
    SipReqProto() = default;
    bool parse(const char* _buf, size_t _len);
    std::string gen(GenParam& _param);
protected:
    void ___dynamic() override {}
};

class SipRespProto : public SipResp {
public:
    using Ptr = std::shared_ptr<SipRespProto>;
    struct GenParam {
        SipProxyInfo* m_info = nullptr;
    };
    SipRespProto() = default;
    bool parse(const char* _buf, size_t _len);
    std::string gen(GenParam& _param);
protected:
    void ___dynamic() override {}
};

class SipSrv {
protected:
public:
    std::function<void(SipResp::Ptr resp) > m_on_resp_cbk;
    std::function<void(SipReq::Ptr req) > m_on_req_cbk;

public:
    SipProxyInfo m_info;
    virtual bool send_req(SipReq::Ptr req) =0;
    virtual void resp_req(SipReq::Ptr req, int code=200, std::string status="OK", std::string msg="") = 0;
    // answer a request with a digest challenge (e.g. REGISTER -> 401 + WWW-Authenticate)
    virtual void resp_req_with_auth(SipReq::Ptr req, const std::string& _www_auth) {
        resp_req(req, 401, "Unauthorized");
    }
    virtual void ack(SipResp::Ptr resp) = 0;
public:
    using Ptr = std::shared_ptr<SipSrv>;
    virtual bool start() = 0;
    virtual bool stop() = 0;
    static SipSrv::Ptr New(SipProxyInfo info);
};

class SipCli {
public:
    std::function<void(SipResp::Ptr resp) > m_on_resp_cbk;
    std::function<void(SipReq::Ptr req) > m_on_req_cbk;
public:
    SipRegisterReq m_reg_req;
    SipProxyInfo m_info;
    virtual void resp_req(SipReq::Ptr req, int code=200, std::string status="OK", std::string msg="") = 0;
    virtual bool send_req(SipReq::Ptr req) =0;
public:
    using Ptr = std::shared_ptr<SipCli>;
    virtual bool start(std::function<void()> _cbk ) = 0;
    virtual bool stop(std::function<void()> _cbk ) = 0;
    virtual bool start_register(const SipRegisterReq reg_info) = 0;
    virtual bool unregister(const SipRegisterReq reg_info) = 0;
    static SipCli::Ptr New(SipProxyInfo info);
};
}

#endif
