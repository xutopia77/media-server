#include "GopCache.hpp"
#include "logger.hpp"
#include "MediaPkt.hpp"
namespace nsMedia {
GopCache::GopCache(uint32_t min_gop):m_min_gop(min_gop) {
    
}

GopCache::~GopCache() {

}

int GopCache::insert_packet(const MediaPkt::Ptr pkt_ptr) {
    if (pkt_ptr->av_type_ == MEDIA_VIDEO_TYPE) {
        if (pkt_ptr->is_seq_hdr_) {
            m_video_hdr = pkt_ptr;
            return packet_list.size();
        }
        if (pkt_ptr->is_key_frame_) {
            m_gop_count++;
            if ((m_gop_count%m_min_gop) == 0) {
                packet_list.clear();
            }
        }
    } else if (pkt_ptr->av_type_ == MEDIA_AUDIO_TYPE) {
        if (pkt_ptr->is_seq_hdr_) {
            m_audio_hdr = pkt_ptr;
            return packet_list.size();
        }
    } else if (pkt_ptr->av_type_ == MEDIA_METADATA_TYPE) {
        m_metadata_hdr = pkt_ptr;
        LOG_I("update rtmp metadata len:%lu", m_metadata_hdr->buffer_ptr_->data_len());
        return packet_list.size();
    } else {
        LOG_W("unkown av type:%d", pkt_ptr->av_type_);
        return -1;
    }

    packet_list.push_back(pkt_ptr);
    return packet_list.size();
}

int GopCache::writer_gop(AvWriterBase* writer_p) {
    int ret = 0;

    if (m_metadata_hdr.get() && m_metadata_hdr->buffer_ptr_->data_len() > 0) {
        //log_info_data((uint8_t*)m_metadata_hdr->buffer_ptr_->data(),
        //        m_metadata_hdr->buffer_ptr_->data_len(), "metadata hdr");
        ret = writer_p->write_packet(m_metadata_hdr);
        if (ret < 0) {
            return ret;
        }
    }

    if (m_video_hdr.get() && m_video_hdr->buffer_ptr_->data_len() > 0) {
        //log_info_data((uint8_t*)m_video_hdr->buffer_ptr_->data(),
        //        m_video_hdr->buffer_ptr_->data_len(), "video hdr data");
        ret = writer_p->write_packet(m_video_hdr);
        if (ret < 0) {
            return ret;
        }
    }
    
    if (m_audio_hdr.get() && m_audio_hdr->buffer_ptr_->data_len() > 0) {
        //log_info_data((uint8_t*)m_audio_hdr->buffer_ptr_->data(),
        //        m_audio_hdr->buffer_ptr_->data_len(), "audio hdr data");
        ret = writer_p->write_packet(m_audio_hdr);
        if (ret < 0) {
            return ret;
        }
    }

    for (auto iter : packet_list) {
        auto pkt_ptr = iter;
        ret = writer_p->write_packet(pkt_ptr);
        if (ret < 0) {
            return ret;
        }
    }

    return ret;
}
}