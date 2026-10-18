#include "NackGenerator.hpp"
#include "net/rtprtcp/RtprtcpPub.hpp"
#include "logger.hpp"
#include "timeex.hpp"
#include <algorithm>
#include <sstream>
namespace nsMedia {

NackGenerator::NackGenerator(NackGeneratorCallbackInterface* cb, EnvironmentBase* _env):TimerInterface(_env, NACK_DEFAULT_TIMEOUT)
    , m_cb(cb)
{
    start_timer();
}

NackGenerator::~NackGenerator()
{
    stop_timer();
}

void NackGenerator::update_rtt(int64_t rtt) {
    m_rtt = rtt;
}

void NackGenerator::update_nacklist(RtpPkt* pkt) {
    uint16_t seq = pkt->get_seq();

    if (!m_initFlag) {
        m_initFlag = true;
        m_last_seq  = seq;
        return;
    }

    //receive repeated sequence
    if (seq == m_last_seq) {
        return;
    }

    if (seq_lower_than(seq, m_last_seq)) {
        auto iter = m_nack_map.find(seq);

        //the seq has been in the nack list, remove it.
        if (iter != m_nack_map.end()) {
            m_nack_map.erase(iter);
            LOG_D("remove from nack map, ssrc:%u, seq:%d, last seq:%d, payloadtype:%d",
                pkt->get_ssrc(), seq, m_last_seq, pkt->get_payload_type());
            return;
        }
        std::stringstream ss;

        ss << "[";
        for (auto item : m_nack_map) {
            ss << " " << item.first;
        }
        ss << " ]";
        LOG_D("receive the old packet which is not in nack list, ssrc:%u, seq:%d, last seq:%d, payloadtype:%d, nack list:%s",
            pkt->get_ssrc(), seq, m_last_seq, pkt->get_payload_type(), ss.str().c_str());
        return;
    }

    if ((m_last_seq + 1) == seq) {
        m_last_seq = seq;
        return;
    }

    uint16_t seq_start = m_last_seq;
    uint16_t seq_end   = seq;
    
    m_last_seq = seq;

    //add seqs in nack list
    for (uint16_t key_seq = seq_start + 1; key_seq < seq_end; key_seq++) {
        auto iter = m_nack_map.find(key_seq);
        if (iter == m_nack_map.end()) {
            m_nack_map.insert(std::make_pair(key_seq, NackInfo(key_seq, 0, 0)));
        }
    }
}

void NackGenerator::on_timer() {
    if (m_nack_map.empty()) {
        return;
    }

    int64_t now_ms = now_millisec();
    std::vector<uint16_t> lost_seq_list;
    auto iter = m_nack_map.begin();

    while(iter != m_nack_map.end()) {
        if (iter->second.retry > NACK_RETRY_MAX) {
            iter = m_nack_map.erase(iter);
            continue;
        }
        if (now_ms - iter->second.sent_ms < m_rtt) {
            iter++;
            continue;
        }
        iter->second.sent_ms = now_ms;
        iter->second.retry++;

        lost_seq_list.push_back(iter->first);

        iter++;
    }

    if (!lost_seq_list.empty()) {
        std::sort(lost_seq_list.begin(), lost_seq_list.end());
        m_cb->generate_nacklist(lost_seq_list);
    }

    if (m_nack_map.size() > NACK_LIST_MAX) {
        LOG_W("the nack list is overflow(%lu) and the list threshold is %d",
            m_nack_map.size(), NACK_LIST_MAX);
    }

    while (m_nack_map.size() > NACK_LIST_MAX) {
        m_nack_map.erase(m_nack_map.begin());
    }
}
}