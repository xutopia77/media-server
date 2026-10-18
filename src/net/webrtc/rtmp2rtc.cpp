#include "rtmp2rtc.hpp"
#include "MediaPkt.hpp"
#include "utils/config.hpp"
#include "utils/logger.hpp"

#include "RoomSrv.h"
namespace nsMedia {
Rtmp2RtcWriter::Rtmp2RtcWriter(std::shared_ptr<RoomSrv> roomSrv) : m_roomSrv(roomSrv) {

}

Rtmp2RtcWriter::~Rtmp2RtcWriter() {

}

int Rtmp2RtcWriter::write_packet(MediaPkt::Ptr pkt_ptr) {
    if (!g_cfg->webrtc.webrtc_enable) {
        return 0;
    }
    if (pkt_ptr->app_.empty() || pkt_ptr->streamname_.empty()) {
        return 0;
    }
    if (m_roomSrv->roomHasRtcUid(pkt_ptr->app_, pkt_ptr->streamname_)) {
        return 0;
    }
    std::shared_ptr<Room> room_service_ptr = m_roomSrv->getOrCreateRoomService(pkt_ptr->app_);
    if (!room_service_ptr) {
        return 0;
    }

    room_service_ptr->rtmpStreamIngest(pkt_ptr);
    return 0;
}

std::string Rtmp2RtcWriter::get_key() {
    //ignore
    return "";
}

std::string Rtmp2RtcWriter::get_writerid() {
    //ignore
    return "";
}
void Rtmp2RtcWriter::close_writer() {
    //ignore
    return;
}

bool Rtmp2RtcWriter::is_inited() {
    //ignore
    return true;
}

void Rtmp2RtcWriter::set_init_flag(bool flag) {
    //ignore
    return;
}
}