
// Live stream ssrc allocation.
//
// Owns the ssrc/msid assignment policy for live (rtmp/file -> rtc) users:
// the monotonic ssrc generators and the "assign once" guard used by the
// live subscribe answer assembly in whip_signal.cpp.

#include "RoomSrv.h"
#include "User.hpp"
#include "logger.hpp"
#include "json.hpp"
#include <stdint.h>
#include <stddef.h>
#include <string>

#include "utils/uuid.hpp"

namespace nsMedia {
using json = nlohmann::json;

uint32_t Room::makeLiveVideoSsrc() {
    static uint32_t s_live_video_ssrc = 10000;
    uint32_t ssrc = ++s_live_video_ssrc;
    if ((ssrc % 10000) == 0) {
        s_live_video_ssrc = 10000;
        return ++s_live_video_ssrc;
    }
    return ssrc;
}

uint32_t Room::makeLiveAudioSsrc() {
    static uint32_t s_live_audio_ssrc = 20000;
    uint32_t ssrc = ++s_live_audio_ssrc;
    if ((ssrc % 10000) == 0) {
        s_live_audio_ssrc = 20000;
        return ++s_live_audio_ssrc;
    }
    return ssrc;
}

// Assign rtc send ssrcs of a live user once (guarded on ssrc==0) so an
// early subscriber never double-assigns.
void Room::ensureLiveSsrcAssigned(std::shared_ptr<LiveUserInfo> user_ptr) {
    if (user_ptr->has_video() && user_ptr->video_ssrc() == 0) {
        std::string video_msid = make_uuid();
        user_ptr->set_video_ssrc(makeLiveVideoSsrc());
        user_ptr->set_video_rtx_ssrc(makeLiveVideoSsrc());
        user_ptr->set_video_msid(video_msid);
    }
    if (user_ptr->has_audio() && user_ptr->audio_ssrc() == 0) {
        std::string audio_msid = make_uuid();
        user_ptr->set_audio_ssrc(makeLiveAudioSsrc());
        user_ptr->set_audio_msid(audio_msid);
    }
}

} // namespace nsMedia
