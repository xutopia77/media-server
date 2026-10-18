#include "GbCli.h"
#include "Timer.hpp"
#include "gb/GbMedia.h"
#include "logger.hpp"
#include "sip/SipProxy.h"
#include "sip/SipPub.h"
#include "timeex.hpp"
#include <cstdio>
#include <functional>
#include <memory>
#include <sstream>
#include <string>

#ifndef WIN32
#include <unistd.h>
#endif

namespace nsMedia {
namespace {
static bool parse_xml(const char *data, const char *s_mark, bool with_s_make, const char *e_mark, bool with_e_make,
                      char *dest) {
    const char *satrt = strstr(data, s_mark);
    if (satrt != NULL) {
        const char *end = strstr(satrt, e_mark);

        if (end != NULL) {
            int s_pos = with_s_make ? 0 : strlen(s_mark);
            int e_pos = with_e_make ? strlen(e_mark) : 0;

            strncpy(dest, satrt + s_pos, (end + e_pos) - (satrt + s_pos));
        }
        return true;
    }
    return false;
}
} // namespace

bool GbMediaSource::stop(){
    m_file_src->close();
    m_file_src = nullptr;
    return true;
}

void GbMediaSource::start(std::string filename){
    m_file_src = std::make_shared<FileSource>(m_env, this);
    if(m_file_src->m_b_runing){
        LOG_W("source runing");
        return;
    }
    m_file_src->m_filename = filename;
    // [todo] 需要设置文件播放的回调
    // m_file_src->m_pkt_out_cbk = m_pkt_out_cbk;
    LOG_I("gb cli start file %s", m_file_src->m_filename.c_str() );
    m_file_src->start();
}

GbMediaSource::GbMediaSource(EnvironmentBase *_env) {
    m_env = _env;
}

void GbCli::heart_beat_task(){
    auto curt = now_millisec();
    if(curt - m_recv_srv_timems > 10*1000){
        LOG_I("gb cli srv not alive exit");
        this->stop();
        return;
    }
    {
        std::stringstream ss;
        {
            char tmp_buf[256]={0};
            ss << "<?xml version=\"1.0\" encoding=\"GB2312\"?>\n"; 
            ss << "<Notify>\n"; 
            ss << "<CmdType>Keepalive</CmdType>\n"; 
            ss << "<SN>1</SN>\n"; 
            snprintf(tmp_buf, sizeof(tmp_buf), "<DeviceID>%s</DeviceID>", m_sip_info.sipId.c_str() );
            ss << tmp_buf << "\n"; 
            ss << "<Status>OK</Status>\n"; 
            ss << "</Notify>\n"; 
        }

        auto req = nsSip::SipReq::New();
        req->m_method = nsSip::SipMethod::Message;
        req->type = nsSip::SipReq::Type::Keepalive;
        req->m_from.host = m_sip_info.sipRealm;
        req->m_from.user = m_sip_info.sipId;

        req->m_to.user =  m_sipproxy->m_reg_req.srv_sip_id;
        req->m_to.host =  m_sipproxy->m_reg_req.srv_host;
        req->m_sip_id = req->m_to.user;
        req->m_sip_realm = req->m_to.host;
        req->m_content_type = "Application/MANSCDP+xml";
        req->m_peer_ip = m_sipproxy->m_reg_req.srv_ip;
        req->m_peer_port = m_sipproxy->m_reg_req.srv_port;
        req->m_body = ss.str();
        m_sipproxy->send_req(req);
    }
}

void GbCli::handle_resp(nsSip::SipResp::Ptr resp) {
    if(resp->m_code == 200 ){
        m_recv_srv_timems = now_millisec();
    }
    if (resp->m_method == nsSip::SipMethod::Register) {
        if (resp->m_code == 200) {
            LOG_I("%s gb cli on register success", m_sip_info.m_name.c_str() );
            m_heart_timer = new uv::Timer(m_env->getCtx(), 1000, 2000, [&](uv::Timer* _t){
                heart_beat_task();
            });
            m_heart_timer->start();
        }
        else {
            LOG_I("gb cli on register error");
        }
        return;
    }
    if(resp->m_method == nsSip::SipMethod::Message ){
        return;
    }
    std::stringstream ss;
    ss << "gb cli handle unknown resp method=" << sip_method_get_str(resp->m_method);
    LOG_I("%s", ss.str().c_str());
}

void GbCli::handle_req(nsSip::SipReq::Ptr req) {
    if (req->m_method == nsSip::SipMethod::Invite) {
        nsSip::SipInviteReq invite_req;
        nsSip::SipInviteResp invite_resp;
        invite_req.sdp = req->m_body;
        invite_req.m_sip_id = req->m_to.host;
        m_media_sender->handle_invite(invite_req, invite_resp);
        if (invite_resp.status != nsSip::SipStatus::Ok) {
            m_sipproxy->resp_req(req, 500, "err");
        }
        else {
            m_sipproxy->resp_req(req, 200, "OK", invite_resp.sdp);
        }
        return;
    }
    if( req->m_method == nsSip::SipMethod::Ack ){
        std::stringstream ss;
        ss << "gb cli handle req method=" << sip_method_get_str(req->m_method);
        LOG_I("%s", ss.str().c_str());
        return;
    }
    if( req->m_method == nsSip::SipMethod::Bye ){
        std::stringstream ss;
        ss << "gb cli handle req method=" << sip_method_get_str(req->m_method);
        LOG_I("%s", ss.str().c_str());
        return;
    }

    if (req->m_method == nsSip::SipMethod::Message) {
        return handle_messgae(req);
    }
    std::stringstream ss;
    ss << "gb cli handle unknown req method=" << sip_method_get_str(req->m_method);
    LOG_I("%s", ss.str().c_str());
}

void GbCli::handle_messgae(nsSip::SipReq::Ptr req) {
    auto &req_body = req->m_body;
    std::string cmd_type;
    {
        char CmdType[64] = {0};
        parse_xml(req_body.c_str(), "<CmdType>", false, "</CmdType>", false, CmdType);
        // sip_parse_xml(req_body.c_str(), "<DeviceID>", false, "</DeviceID>", false, DeviceID);
        cmd_type = CmdType;
    }
    if (cmd_type == "Catalog") {
        std::stringstream ss;
        {
            char tmp_buf[512]={0};
            auto dev_num = m_devices.size();
            std::string str_line_sig = "\n";
            ss << "<?xml version=\"1.0\" encoding=\"GB2312\"?>" << str_line_sig;
            ss << "<Response>" << str_line_sig;
            ss << "<CmdType>Catalog</CmdType>" << str_line_sig;
            ss << "<SN>2</SN>" << str_line_sig;
            snprintf(tmp_buf, sizeof(tmp_buf), "<DeviceID>%s</DeviceID>", m_sip_info.sipId.c_str() );
            ss << tmp_buf << str_line_sig;

            snprintf(tmp_buf, sizeof(tmp_buf), "<SumNum>%ld</SumNum>", dev_num );
            ss << tmp_buf << str_line_sig;
            ss << "<DeviceList Num=\"1\">" << str_line_sig;
            ss << "<Item>" << str_line_sig;
                for(auto& dev : m_devices){
                    snprintf(tmp_buf, sizeof(tmp_buf), "<DeviceID>%s</DeviceID>", dev.device_id.c_str() );
                    ss << tmp_buf << str_line_sig;
                    snprintf(tmp_buf, sizeof(tmp_buf), "<Name>%s</Name>", dev.name.c_str() );
                    ss << tmp_buf << str_line_sig;
                    snprintf(tmp_buf, sizeof(tmp_buf), "<Manufacturer>%s</Manufacturer>", dev.manufacturer.c_str() );
                    ss << tmp_buf << str_line_sig;
                    ss << "<Model>IPC</Model>" << str_line_sig;
                    snprintf(tmp_buf, sizeof(tmp_buf), "<Model>%s</Model>", dev.model.c_str() );
                    ss << tmp_buf << str_line_sig;
                    ss << "<Owner>Owner</Owner>" << str_line_sig;
                    ss << "<CivilCode>3402000000</CivilCode>" << str_line_sig;
                    ss << "<Address>Address</Address>" << str_line_sig;
                    ss << "<Parental>0</Parental>" << str_line_sig;
                    ss << "<ParentID>34020000001110000001</ParentID>" << str_line_sig;
                    ss << "<RegisterWay>1</RegisterWay>" << str_line_sig;
                    ss << "<Secrecy>0</Secrecy>" << str_line_sig;
                    ss << "<Status>ON</Status>" << str_line_sig;
                }
            ss << "</Item>" << str_line_sig;
            ss << "</DeviceList>" << str_line_sig;
            ss << "</Response>" << str_line_sig;
        }

        m_sipproxy->resp_req(req, 200, "OK", ss.str());
    }
}

GbCli::GbCli(EnvironmentBase *_env) {
    m_env = _env;
    m_media_sender = std::make_shared<GbMediaSender>(_env);
    m_media_sender->m_gb_cli = this;
    m_media_source = std::make_shared<GbMediaSource>(_env);
    m_media_source->m_pkt_out_cbk = std::bind(&GbMediaSender::handle_media_pkt, m_media_sender, std::placeholders::_1);
}

bool GbCli::stop(){
    m_media_source->stop();
    m_heart_timer->close([](uv::Timer* timer){
        delete timer;
    });
    m_sipproxy->stop(nullptr);
    return true;
}

bool GbCli::start(const GbCliStartParam& param ) {
    nsSip::SipRegisterReq reg_req;
    {
        auto& sip_info = m_sip_info;
        sip_info.m_name = "sip_cli";
        // [todo] tcp模式下崩溃，暂时用udp测试
        sip_info.type = nsSip::sip_get_type_from_str(param.sip_type);
        sip_info.ua = "ms_proxy_c";
        sip_info.nonce = "";
        sip_info.ip = g_machine_addr->get_lan_ip();
        sip_info.port = param.cli_port;
        sip_info.sipId = param.cli_user;
        sip_info.sipRealm = param.cli_host;
        sip_info.sipPass = param.srv_pwd;
        sip_info.sip_timeout = 0;
        sip_info.sip_expiry = 0;
        sip_info.m_env = m_env;
        reg_req.srv_ip = param.srv_ip;
        reg_req.srv_port = param.srv_port;
        reg_req.srv_sip_id = param.srv_user;
        reg_req.srv_host = param.srv_host;
        reg_req.srv_ip = param.srv_ip;

        nsSip::GbDevice gbdev;
        {
            gbdev.device_id = "34017101011320000004";
            gbdev.name = "ipc1";
            gbdev.manufacturer = "hik";
            gbdev.model = "what?";
        }
        m_devices.push_back(gbdev);
    }
    {
        m_sipproxy = nsSip::SipCli::New(m_sip_info);
        m_sipproxy->m_on_resp_cbk = std::bind(&GbCli::handle_resp, this, std::placeholders::_1);
        m_sipproxy->m_on_req_cbk = std::bind(&GbCli::handle_req, this, std::placeholders::_1);
    }
    set_reg_req(reg_req);
    set_play_file("./data/in/test.mp4");
    // // m_media_source->start();
    m_sipproxy->m_info.m_gateway = (g_machine_addr->get_lan_gateway());
    std::function<void()> sip_ready_cbk = [&](){
        m_sipproxy->start_register(m_sipproxy->m_reg_req);
    };
    m_sipproxy->start(sip_ready_cbk);
    return true;
}
}


/*

MESSAGE sip:34020000002000000001@3402000000 SIP/2.0
Via: SIP/2.0/TCP 10.11.99.162:36635;rport;branch=z9hG4bK1824655986
From: <sip:34020000001110000001@3402000000>;tag=109503364
To: <sip:34020000002000000001@3402000000>
Call-ID: 1212600891
CSeq: 20 MESSAGE
Content-Type: Application/MANSCDP+xml
Max-Forwards: 70
User-Agent: Embedded Net DVR/NVR/DVS
Content-Length:   169

<?xml version="1.0" encoding="GB2312"?>
<Notify>
<CmdType>Keepalive</CmdType>
<SN>19</SN>
<DeviceID>34020000001110000001</DeviceID>
<Status>OK</Status>
</Notify>
SIP/2.0 200 OK
Via: SIP/2.0/TCP 10.11.99.162:36635;rport=36635;branch=z9hG4bK1824655986
From: <sip:34020000001110000001@3402000000>;tag=109503364
To: <sip:34020000002000000001@3402000000>;tag=3015596348
Call-ID: 1212600891
CSeq: 20 MESSAGE
User-Agent: TestTool
Content-Length: 0

*/
