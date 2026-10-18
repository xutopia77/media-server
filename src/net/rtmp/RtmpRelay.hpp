
#ifndef RTMP_RELAY_HPP
#define RTMP_RELAY_HPP
#include "RtmpClientSession.hpp"
#include "TimerInterf.hpp"
#include <string>
#include <stdint.h>
#include <stddef.h>
#include <map>
#include <memory>
namespace nsMedia {
namespace nsRtmp {
class RtmpRelay : public RtmpClientCallbackI
{
public:
    RtmpRelay(const std::string& host, const std::string& key, EnvironmentBase* _env);
    virtual ~RtmpRelay();

    void start();

    bool is_alive();

public:
    virtual void on_message(int ret_code, MediaPkt::Ptr pkt_ptr) override;
    virtual void on_close(int ret_code) override;

private:
    std::string host_;
    std::string key_;
    std::shared_ptr<RtmpClientSession> client_ptr_;
    int alive_cnt_ = 0;
};

// Owns the relay lifecycles: creates relays on demand and reaps the ones
// whose remote peer stopped feeding (is_alive() watchdog runs on a timer).
class RtmpRelayMgr : public TimerInterface
{
public:
    RtmpRelayMgr(EnvironmentBase* _env);
    virtual ~RtmpRelayMgr();

    int add_new_relay(const std::string& host, const std::string& key);

public:
    virtual void on_timer() override;

private:
    std::map<std::string, std::shared_ptr<RtmpRelay>> relay_map_;
    EnvironmentBase* m_env = nullptr;
};
}}
#endif
