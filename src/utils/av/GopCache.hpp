#ifndef GOP_CACHE_HPP
#define GOP_CACHE_HPP
#include "MediaPkt.hpp"
#include <list>
namespace nsMedia {
class GopCache
{
public:
    GopCache(uint32_t min_gop = 1);
    ~GopCache();

    int insert_packet( const MediaPkt::Ptr pkt_ptr);
    int writer_gop(AvWriterBase* writer_p);

    // Codec of the cached sequence headers, unknown when no header arrived.
    MEDIA_CODEC_TYPE video_codec() const {
        return m_video_hdr ? m_video_hdr->codec_type_ : MEDIA_CODEC_UNKOWN;
    }
    MEDIA_CODEC_TYPE audio_codec() const {
        return m_audio_hdr ? m_audio_hdr->codec_type_ : MEDIA_CODEC_UNKOWN;
    }

private:
    std::list<MediaPkt::Ptr> packet_list;
    MediaPkt::Ptr m_video_hdr;
    MediaPkt::Ptr m_audio_hdr;
    MediaPkt::Ptr m_metadata_hdr;
    uint32_t m_min_gop = 1;
    uint32_t m_gop_count = 0;
};
}
#endif