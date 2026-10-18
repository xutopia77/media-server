#include "WsFlvWriter.hpp"
#include "logger.hpp"
#include "uuid.hpp"

#include <cstdint>

namespace nsMedia {

WsFlvWriter::WsFlvWriter(const std::string& key, std::shared_ptr<WsSession> session_ptr)
    : m_session_ptr(session_ptr), m_key(key) {
    m_writer_id = make_uuid();
    m_session_key = session_ptr->get_session_key();
    m_flv_pkt_demuxer = std::make_shared<FlvPktDemuxer>();
    m_flv_muxer = std::make_shared<FlvMuxer>(true, true);
    m_flv_muxer->m_media_cbk = std::bind(&WsFlvWriter::out_pkt, this, std::placeholders::_1);
}

WsFlvWriter::~WsFlvWriter() {
    close_writer();
}

void WsFlvWriter::out_pkt(MediaPkt::Ptr pkt_ptr) {
    if (m_closed_flag) {
        return;
    }
    keep_alive();
    auto session_ptr = m_session_ptr.lock();
    if (!session_ptr || !session_ptr->is_connected()) {
        m_closed_flag = true;
        LOG_I("ws flv writer send fail, close, key:%s, id:%s", m_key.c_str(), m_writer_id.c_str());
        if (m_on_close_cbk) {
            m_on_close_cbk(m_writer_id);
        }
        return;
    }
    session_ptr->async_write_data((const uint8_t*)pkt_ptr->data(), pkt_ptr->data_len());
}

int WsFlvWriter::write_packet(MediaPkt::Ptr pkt_ptr) {
    if (pkt_ptr->fmt_type_ == MEDIA_FORMAT_FLV) {
        bool bRe = m_flv_pkt_demuxer->handle_flv_pkt(pkt_ptr);
        if (!bRe) {
            LOG_E("ws flv writer parse flv pkt err, key:%s", m_key.c_str());
            return -1;
        }
        auto& pkt_lst = m_flv_pkt_demuxer->m_pkt_lst;
        for (auto& pkt : pkt_lst) {
            m_flv_muxer->input_packet(pkt);
        }
        return 0;
    }

    m_flv_muxer->input_packet(pkt_ptr);
    return 0;
}

void WsFlvWriter::close_writer() {
    if (m_closed_flag) {
        return;
    }
    m_closed_flag = true;
    auto session_ptr = m_session_ptr.lock();
    if (session_ptr) {
        session_ptr->close();
    }
}

bool WsFlvWriter::is_conn_alive() {
    auto session_ptr = m_session_ptr.lock();
    return session_ptr && session_ptr->is_connected();
}
}
