
#ifndef _GB_CLI_H
#define _GB_CLI_H
#include "EnvironmentBase.h"
#include "Fileplay.h"
#include "Timer.hpp"
#include "gb/GbMedia.h"
#include "MediaPkt.hpp"
#include "sip/SipProxy.h"
#include "sip/SipPub.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nsMedia {
class GbMediaSource : public FileSourceCbkI {
private:
    EnvironmentBase *m_env;
    std::shared_ptr<FileSource> m_file_src;
    // std::shared_ptr<std::thread> m_file_thr;
    virtual void handle_media_pkt(MediaPkt::Ptr _pkt) override {
        if (m_pkt_out_cbk) {
            m_pkt_out_cbk(_pkt);
        }
    }

public:
    std::function<void(MediaPkt::Ptr _pkt)> m_pkt_out_cbk;
    GbMediaSource(EnvironmentBase *_env);
    void start(std::string filename);
    bool stop();
};

struct GbCliStartParam{
    std::string cli_host = "";
    uint16_t cli_port = 5061;
    std::string cli_user = "";
    std::string srv_host = "";
    std::string srv_ip = "";
    uint16_t srv_port = 5060;
    std::string srv_pwd = "";
    std::string srv_user = "";
    std::string sip_type = "TCP";
};


class GbCli {
private:
    int64_t m_recv_srv_timems = 0;
    EnvironmentBase *m_env = nullptr;
    nsSip::SipProxyInfo m_sip_info;
    uv::Timer* m_heart_timer=  nullptr;
    std::shared_ptr<nsSip::SipCli> m_sipproxy = nullptr;
    std::shared_ptr<GbMediaSender> m_media_sender;
    void handle_resp(nsSip::SipResp::Ptr resp);
    void handle_req(nsSip::SipReq::Ptr resp);
    void handle_messgae(nsSip::SipReq::Ptr resp);
    void heart_beat_task();
public:
    std::shared_ptr<GbMediaSource> m_media_source;
    std::vector<nsSip::GbDevice> m_devices;
    void set_reg_req(const nsSip::SipRegisterReq &_req) { m_sipproxy->m_reg_req = _req; }
    void set_play_file(std::string filename) { m_media_sender->m_filename = filename; }
    GbCli(EnvironmentBase *_env);
    ~GbCli() {
        if (m_sipproxy) {
            m_sipproxy = nullptr;
        }
    }
    bool start(const GbCliStartParam&);
    bool stop();
};
} // namespace nsMedia
#endif // _GB_CLI_H_
