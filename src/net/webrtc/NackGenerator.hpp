#ifndef NACK_GENERATOR_HPP
#define NACK_GENERATOR_HPP
#include "net/rtprtcp/RtprtcpPub.hpp"
#include "net/rtprtcp/RtpPacket.hpp"
#include "TimerInterf.hpp"
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>
#include <map>
namespace nsMedia {
#define NACK_LIST_MAX        5000
#define NACK_DEFAULT_TIMEOUT 30//ms
#define NACK_RETRY_MAX       20
#define NACK_DEFAULT_RTT     20//ms

class NackInfo
{
public:
    NackInfo(uint16_t seq, int64_t sent_ms, int retry)
    {
        this->seq     = seq;
        this->sent_ms = sent_ms;
        this->retry   = retry;
    }
    ~NackInfo()
    {
    }

public:
    uint16_t seq;
    int64_t sent_ms;
    int retry = 0;
};

class NackGeneratorCallbackInterface
{
public:
    virtual void generate_nacklist(const std::vector<uint16_t>& seq_vec) = 0;
};

class NackGenerator : public TimerInterface
{
public:
    NackGenerator(NackGeneratorCallbackInterface* cb, EnvironmentBase* _env);
    virtual ~NackGenerator();

    void update_nacklist(RtpPkt* pkt);
    void update_rtt(int64_t rtt);

protected:
    virtual void on_timer() override;

private:
    NackGeneratorCallbackInterface* m_cb = nullptr;
    bool m_initFlag = false;
    uint16_t m_last_seq = 0;
    std::map<uint16_t, NackInfo> m_nack_map;
    int64_t m_rtt = NACK_DEFAULT_RTT;
};
}
#endif
