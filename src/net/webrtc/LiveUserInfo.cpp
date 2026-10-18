
// LiveUserInfo: the media endpoint of a live (rtmp/file -> rtc) user.
//
// P2-B2: slimmed down to the SDP answer state (ssrc/rtx/msid/cname and the
// has_video/has_audio flags) plus the keepalive stamp. Frames no longer
// leave through this endpoint: they flow into the MediaStream under the
// "roomId/uid" key and every WHEP subscriber packs them via its own
// RtcSinkWriter. Room membership state lives in room_state.cpp, ingest
// fan-in in live_bridge.cpp.

#include "User.hpp"
#include "utils/timeex.hpp"
#include <memory>
#include <stdlib.h>

namespace nsMedia {

static int64_t s_last_ts = 0;

// Generate a 32-char random cname, re-seeded at most once per millisecond.
std::string make_cname() {
    int64_t now_ms = now_millisec();
    std::string cname;

    if (s_last_ts == 0) {
        s_last_ts = now_ms;
        srand((unsigned int)now_ms);
    } else {
        if (s_last_ts != now_ms) {
            s_last_ts = now_ms;
            srand((unsigned int)now_ms);
        }
    }
    char base = 'a';

    for (int i = 0; i < 32; i++) {
        int index = rand()%26;
        char value = base + index;
        cname.push_back(value);
    }
    return cname;
}

LiveUserInfo::LiveUserInfo(const std::string& uid)
    : m_uid(uid) {
    m_active_last_ms = now_millisec();
}

LiveUserInfo::~LiveUserInfo() {
}

} // namespace nsMedia
