#ifndef WEBRTC_SESSION_MANAGER_HPP
#define WEBRTC_SESSION_MANAGER_HPP

#include <unordered_map>
#include <string>
#include <memory>
#include <mutex>

namespace nsMedia {

class RtcSession;

// Routing index of live rtc sessions, owned by RtcSrv. It keeps TWO tables,
// one entry per session each, for the two routing dimensions:
//   - m_ufrag_sessions: ICE username fragment -> session, registered once by
//     RtcSession::register_self(); lets RtcSrv route the very first STUN
//     binding request, whose USERNAME attribute carries
//     "server_ufrag:client_ufrag".
//   - m_peer_sessions: remote address "ip:port" -> session, bound by
//     RtcSession::bind_peer_address() when the first packet arrives; lets
//     RtcSrv route later RTP/RTCP/DTLS/consent packets, which carry no
//     ufrag at all. Re-binds on address drift erase the stale entry first.
// Values are weak_ptr: User owns the sessions, these tables never keep one
// alive. Sessions drop their own entries on teardown (close_session / dtor).
class RtcSessionMgr {
public:
    RtcSessionMgr() = default;
    ~RtcSessionMgr() = default;
    RtcSessionMgr(const RtcSessionMgr&) = delete;
    RtcSessionMgr& operator=(const RtcSessionMgr&) = delete;

    void insert_by_ufrag(const std::string& ufrag, std::shared_ptr<RtcSession> session) {
        if (ufrag.empty() || !session) {
            return;
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        m_ufrag_sessions[ufrag] = session;
    }

    std::shared_ptr<RtcSession> get_by_ufrag(const std::string& ufrag) {
        std::lock_guard<std::mutex> lock(m_mutex);
        return get_locked(m_ufrag_sessions, ufrag);
    }

    void remove_by_ufrag(const std::string& ufrag) {
        if (ufrag.empty()) {
            return;
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        m_ufrag_sessions.erase(ufrag);
    }

    void insert_by_peer(const std::string& peer_id, std::shared_ptr<RtcSession> session) {
        if (peer_id.empty() || !session) {
            return;
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        m_peer_sessions[peer_id] = session;
    }

    std::shared_ptr<RtcSession> get_by_peer(const std::string& peer_id) {
        std::lock_guard<std::mutex> lock(m_mutex);
        return get_locked(m_peer_sessions, peer_id);
    }

    void remove_by_peer(const std::string& peer_id) {
        if (peer_id.empty()) {
            return;
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        m_peer_sessions.erase(peer_id);
    }

    void set_candidate(const std::string& ip, uint16_t port) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_candidate_ip = ip;
        m_candidate_port = port;
    }

    std::string get_candidate_ip() const {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_candidate_ip;
    }

    uint16_t get_candidate_port() const {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_candidate_port;
    }

private:
    // Shared weak lookup with lazy purge: an expired entry is dropped the
    // moment it is observed dead, so stale rows never linger longer than
    // one lookup miss on their key.
    template <typename MapT>
    std::shared_ptr<RtcSession> get_locked(MapT& map, const std::string& key) {
        auto iter = map.find(key);
        if (iter == map.end()) {
            return nullptr;
        }
        auto session = iter->second.lock();
        if (!session) {
            map.erase(iter);
        }
        return session;
    }

    mutable std::mutex m_mutex;
    std::unordered_map<std::string, std::weak_ptr<RtcSession>> m_ufrag_sessions;
    std::unordered_map<std::string, std::weak_ptr<RtcSession>> m_peer_sessions;
    std::string m_candidate_ip;
    uint16_t m_candidate_port = 0;
};

}

#endif
