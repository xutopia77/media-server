
#ifndef SipPub_H
#define SipPub_H

#include "timeex.hpp"
#include <cstdint>

#include "EnvironmentBase.h"
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>


namespace nsSip {



enum class SipTransportType {
    Unknown,
    Udp,
    Tcp,
    Tls,  // only sip
    Dtls, // only sip
};

enum class SipMethod{
    Unknown,
    Message,
    Invite,
    Register,
    Bye,
    Ack
};

static inline std::string sip_method_get_str(SipMethod method){
    static std::map<SipMethod, std::string> method_map = {
        {SipMethod::Unknown, "UNKNOWN"},
        {SipMethod::Message, "MESSAGE"},
        {SipMethod::Invite, "INVITE"},
        {SipMethod::Register, "REGISTER"},
        {SipMethod::Bye, "BYE"},
        {SipMethod::Ack, "ACK"},
    };
    if(method_map.find(method)!=method_map.end()){
        return method_map[method];
    }
    return "";
}

static inline SipMethod sip_method_get_by_str(const std::string& method){
    static std::map<std::string, SipMethod> method_map = {
        {"UNKNOWN" , SipMethod::Unknown },
        {"MESSAGE" , SipMethod::Message },
        {"INVITE"  , SipMethod::Invite  },
        {"REGISTER", SipMethod::Register},
        {"BYE"     , SipMethod::Bye     },
        {"ACK"     , SipMethod::Ack     },
    };
    if(method_map.find(method)!=method_map.end()){
        return method_map[method];
    }
    return SipMethod::Unknown;
}

struct SipFrom{
    std::string user;
    std::string host;
    std::string tag;
};

struct SipVia{
    std::string branch;
    std::string transport;//TCP
    std::string host;
    uint16_t port = 0;
};
struct SipAck{
    std::string user;
    std::string host;
};

struct SipTo{
    std::string user;
    std::string host;
    std::string tag;
};

struct SipCseq{
    int seq=0;
    SipMethod method;
};

static inline SipTransportType sip_get_type_from_str(std::string _str) {
    static std::unordered_map<std::string, SipTransportType> type_map = {
        {"tcp", SipTransportType::Tcp},   {"udp", SipTransportType::Udp},   {"tls", SipTransportType::Tls},
        {"dtls", SipTransportType::Dtls}, {"TCP", SipTransportType::Tcp},   {"UDP", SipTransportType::Udp},
        {"TLS", SipTransportType::Tls},   {"DTLS", SipTransportType::Dtls},
    };
    if (type_map.find(_str) == type_map.end()) {
        return SipTransportType::Unknown;
    }
    return type_map[_str];
}

// Parse digest auth header params from a WWW-Authenticate / Authorization
// header value ("Digest realm=\"x\", nonce=\"y\", ..."). Keys are lowercased;
// values may be quoted or bare.
void sip_parse_auth_params(const std::string& _in, std::map<std::string, std::string>& _out);
// Build a raw Authorization header value (MD5 digest, no qop), matching
// common GB28181 device behavior.
std::string sip_make_digest_auth(const std::string& _method, const std::string& _username,
                                 const std::string& _realm, const std::string& _password,
                                 const std::string& _nonce, const std::string& _uri);



// sip代理配置
struct SipProxyInfo {
    // SipProxyInfo(const char *_ua, const char *_nonce, const char *_ip, int _port, const char *_sipId,
    //              const char *_sipRealm, const char *_sipPass, int sipTimeout, int sipExpiry, SipTransportType _t) :
    //     nonce(_nonce),
    //     ip(_ip),
    //     port(_port),
    //     sipId(_sipId),
    //     sipRealm(_sipRealm),
    //     sipPass(_sipPass),
    //     sip_timeout(sipTimeout),
    //     sip_expiry(sipExpiry) {
    //     ua = _ua;
    //     type = _t;
    // }
    SipProxyInfo() = default;
    SipTransportType type;
    //user agent
    std::string ua;
    /*
    srv: SIP服务随机数值
    cli: NULL
    */
    std::string nonce;
    // 本机ip
    std::string ip; //不要设置为0.0.0.0
    // 监听端口
    int port;
    /* 
    srv: SIP服务器ID 
    cli: "sip:3402000000@127.0.0.1:15060"
    */
    std::string sipId;
    /* 
    srv: SIP服务器域
    cli:  NULL
    */
    std::string sipRealm;
    /* 
    srv:  服务器的密码，客户度需要与此一致
    cli:  服务端密码
    */
    std::string sipPass;
    /* 
    srv: 
    cli:  NULL
    */
    int sip_timeout; //SIP timeout
    /* 
    srv: SIP到期
    cli:  NULL
    */
    int sip_expiry;
    // sip name
    std::string m_name = "sipproxy";
    // outbound gateway (reserved)
    std::string m_gateway="";
    // event loop environment, must be set before starting the proxy
    EnvironmentBase* m_env=nullptr;
};

enum class SipStatus {
    Ok,
    Error,
    NotUser,
};

class SipReq{
protected:
    SipReq(){};
    virtual void ___dynamic() = 0;
    public:
    SipFrom m_from;
    SipTo m_to;
    SipVia m_via;
    uint32_t m_expires=0;
    int m_seq=1;
public:
    enum class Type{
        Normal,
        Keepalive
    }type = SipReq::Type::Normal;
    SipMethod m_method;
    std::string m_sip_id;
    std::string m_sip_realm;
    std::string m_content_type = "";
    std::string m_body = "";
    // send, recv set
    std::string m_peer_ip;
    uint16_t m_peer_port=0;
    //for bye
    std::string m_call_id;
    // for register
    bool m_is_unregister=false;
    // raw Authorization header value (digest auth), empty when absent
    std::string m_auth="";
    public:
    using Ptr = std::shared_ptr<SipReq>;
    static SipReq::Ptr New();
};

class SipResp {
protected:
    SipResp(){};
    virtual void ___dynamic() = 0;
private:
public:
    SipFrom m_from;
    SipTo m_to;
    SipVia m_via;
    SipAck m_ack;

public:
    int m_code = 200;
    std::string m_status = "OK";
    SipMethod m_method;
    int m_tid = 0;
    std::string m_content_type = "";
    std::string m_body = "";
    std::string m_peer_ip;
    uint16_t m_peer_port=0;
    std::string m_sip_id;
    std::string m_sip_realm;
    std::string m_call_id;
    // cseq echoed from the request this response belongs to
    int m_seq = 0;
    // raw WWW-Authenticate header value (digest challenge), empty when absent
    std::string m_www_auth="";
public:
    using Ptr = std::shared_ptr<SipResp>;
    static SipResp::Ptr New();
};

struct SipInviteReq {
    std::string sdp;
    std::string m_sip_id;
};
struct SipInviteResp {
    SipStatus status;
    std::string sdp;
};

struct SipRegisterReq {
    // 34020000002000000001
    std::string srv_sip_id;
    std::string srv_host;
    std::string srv_ip = ""; //不要设置为0.0.0.0
    uint16_t srv_port = 0;
};

struct SipMediaSrvCfg {
    uint16_t rtp_port = 0;
    SipTransportType transport_type = SipTransportType::Unknown;
    enum class Tcp{ Passive, Active } tcp;//only tcp module
};

class SipSdp {
private:
public:
    using Ptr = std::shared_ptr<SipSdp>;
    struct Rtp {
        std::string codec; //PS
        int payload;
        int rate;
    };
    struct Media {
        uint16_t peer_port;
        std::vector<Rtp> rtp;
        std::string type = "";  //video audio
        std::string setup = ""; // passive
        SipTransportType protocol = SipTransportType::Unknown;
    };
    std::vector<std::shared_ptr<Media>> m_media;
    std::string m_peer_ip;
    std::string m_invite_type = "";
    std::string dump_sdp_req();
    void parse(const std::string _sdp);
    SipTransportType get_proto() {
        if (m_media.size() > 0) {
            return m_media[0]->protocol;
        }
        return SipTransportType::Unknown;
    }
};

struct SipMsg{
    std::string cmd;
    std::string body;
};

struct GbDevice{
    std::string device_id;
    std::string name;
    std::string manufacturer;
    std::string model;
};

struct GbCatalog {
    std::string device_id;
    uint32_t sum_num=0;
    std::vector<GbDevice> devices;
    std::string dump() {
        std::stringstream ss;
        ss << "device id=" << device_id << ",";
        for (auto &dev : devices) {
            ss << "{";
            ss << "dev id=" << dev.device_id << ",";
            ss << "name=" << dev.name << ",";
            ss << "model=" << dev.model << ",";
            ss << "},";
        }
        return ss.str();
    }
};

struct GbRecordItem{
    std::string name;
    std::string filepath;
    std::string start_time;
    std::string end_time;
    std::string type;
};


struct GbRecordInfo{
    std::string device_id;
    uint32_t sum_num=0;
    std::vector<GbRecordItem> item;
    std::string dump(){
        std::stringstream ss;
        ss << "device_id:" << device_id << ",";
        ss << "sum_num:" << sum_num << ",";
        for(auto& i : item ){
            ss << "{";
            ss << "name:" << i.name << ",";
            ss << "filepath:" << i.filepath << ",";
            ss << "start_time:" << i.start_time << ",";
            ss << "end_time:" << i.end_time << ",";
            ss << "type:" << i.type << ",";
            ss << "},";        
        }
        return ss.str();
    }
};


class SipUser {
private:
    int64_t m_alive_time = 0;
    // grace window before the heartbeat considers the device offline;
    // follows the REGISTER Expires header (60s when absent)
    int64_t m_alive_window_ms = 60 * 1000;
public:
    using Ptr = std::shared_ptr<SipUser>;
    SipUser(const char *ip, int port, const char *device) : m_ip(ip), m_port(port), m_id(device) {}
    SipUser() = default;
    void alive(){
        m_alive_time = now_millisec();
    }
    void set_alive_window_ms(int64_t _ms) { m_alive_window_ms = _ms; }
    bool is_alive(const int64_t& t){
        return (t-m_alive_time)<m_alive_window_ms;
    }
    bool m_b_dis_alive = false;
    // step1
    std::string m_ip;
    int m_port = 0;   // client port
    std::string m_id; // 340200000013200000024
    // step2
    bool mm_b_reg = false;
    // step3
    int m_rtp_port = 0;
    std::string dump();
    GbCatalog catalog;
    GbRecordInfo record;
    // for invite bye
    std::string m_call_id;
    std::string m_call_from_tag;
};

}

#endif
