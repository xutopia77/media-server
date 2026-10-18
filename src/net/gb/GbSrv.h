
#ifndef _GB_SRV_H
#define _GB_SRV_H

#include "EnvironmentBase.h"
#include "Timer.hpp"
#include "gb/GbMedia.h"
#include "MediaPkt.hpp"
#include "sdptransform.hpp"
#include "sip/SipProxy.h"
#include "sip/SipPub.h"
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
namespace nsMedia {
struct GbGetCatalogReq{
    std::string user_id;
};
struct GbPlayReq{
    std::string device_id;
};
struct GbGetRecordReq{
    std::string start_time;
    std::string end_time;
    std::string user_id;
    std::string device_id;
};

struct GbPlayBackReq{
    std::string start_time;
    std::string end_time;
    std::string user_id;
    std::string device_id;
};

class GbSrv {
private:
    struct SipMsgResp{
        nsSip::SipStatus code;
        std::string status;
        std::string resp_body;
        bool b_resp=true;
    };
    struct SdpGenReq{
        enum class Type{ Play, Playback } type;
        std::string m_id;
        // ------ play pack
        uint32_t start_timestamp=0;
        uint32_t end_timestamp=0;
        // ------ play
    };
private:
    EnvironmentBase* m_env = nullptr;
    uv::Timer* m_hb_timer = nullptr;
    std::map<std::string, std::shared_ptr<nsSip::SipUser>> m_cli_map;
    // issued REGISTER digest challenges, keyed by device id
    struct SipNonce {
        std::string nonce;
        int64_t gen_ms = 0;
    };
    std::unordered_map<std::string, SipNonce> m_nonce_map;
    // validate the digest Authorization carried by a REGISTER request
    bool verify_register_auth(nsSip::SipReq::Ptr req);
    void clearClientMap();
    std::shared_ptr<nsSip::SipUser> getClientByDevice(const char *device);
    nsSip::SipUser::Ptr get_user_by_dev_id(std::string _dev_id);
    std::string dump_clis();
    void heart_beat();
private:
    nsSip::SipProxyInfo m_sip_info;
    nsSip::SipSrv::Ptr m_sipproxy = nullptr;
    std::shared_ptr<GbMediaReceiver> m_media_receiver;
    void handle_req(nsSip::SipReq::Ptr req);
    void handle_resp_invite(nsSip::SipResp::Ptr resp);
    void handle_resp(nsSip::SipResp::Ptr resp);
    void handle_media_pkt(MediaPkt::Ptr _pkt);
    void do_invite1_tmp(std::shared_ptr<nsSip::SipUser> _user);
    void do_get_catalog(std::shared_ptr<nsSip::SipUser> _user);
    void do_get_record_info(std::shared_ptr<nsSip::SipUser> _user, const GbGetRecordReq& _req);
    void handle_msg(const nsSip::SipMsg &_req, SipMsgResp &_resp);
    void handle_msg_catalog(const nsSip::SipMsg &_req, SipMsgResp &_resp);
    void handle_msg_record(const nsSip::SipMsg &_req, SipMsgResp &_resp);
    nsSip::SipUser::Ptr get_user(const std::string& user_id);
    std::string make_sdp(const SdpGenReq& _req);
public:
    GbSrv(EnvironmentBase *_env, nsSip::SipProxyInfo _info);
    ~GbSrv(){
        this->clearClientMap();
    }
    bool dis_alive_user(std::string user_id);
    void set_media_cfg(const nsSip::SipMediaSrvCfg _cfg) { m_media_receiver->m_media_cfg = _cfg; }
    bool get_status(json& jdata);
    bool get_record(const GbGetRecordReq& _req);
    bool get_catalog(const GbGetCatalogReq& _req);
    bool play_back(const GbPlayBackReq& _req);
    bool play(const GbPlayReq& _req);
    bool stop_play(const GbPlayReq& _req);
    bool start();
    bool stop();
};
}
#endif // _GB_SRV_H_

