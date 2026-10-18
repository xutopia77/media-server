#ifndef STREAM_STATICS_HPP
#define STREAM_STATICS_HPP
#include <stdint.h>
#include <stddef.h>

#define STREAM_STATICS_INTERVAL_MAX (10*1000)

#define STREAM_STATICS_INTErVAL_DEFAULT (2*1000)

class StreamStatics
{
public:
    StreamStatics() {

    }
    ~StreamStatics() {

    }

    void update(size_t bytes, int64_t now_ms) {
        m_bytes += bytes;
        m_count ++;
        if ((m_timestamp == 0) || ((now_ms - m_timestamp) > STREAM_STATICS_INTERVAL_MAX)) {
            m_timestamp  = now_ms;
            m_last_bytes = m_bytes;
            m_last_count = m_count;
        }
    }

    size_t get_count() {return m_count;}
    size_t get_bytes() {return m_bytes;}

    size_t bytes_per_second(int64_t now_ms, size_t& count_per_second) {
        if ((m_timestamp == 0) || ((now_ms - m_timestamp) > STREAM_STATICS_INTERVAL_MAX)) {
            m_timestamp  = now_ms;
            m_last_bytes = m_bytes;
            m_last_count = m_count;
            return 0;
        }
        
        if (now_ms <= m_timestamp) {
            m_last_bytes = m_bytes;
            m_last_count = m_count;
            m_timestamp  = now_ms;
            return 0;
        }

        size_t speed = (m_bytes - m_last_bytes) * 1000 / (now_ms - m_timestamp);
        count_per_second = (m_count - m_last_count) * 1000 / (now_ms - m_timestamp);

        m_last_bytes = m_bytes;
        m_last_count = m_count;
        m_timestamp  = now_ms;

        return speed;
    }

    void reset() {
        m_count      = 0;
        m_bytes      = 0;
        m_last_bytes = 0;
        m_last_count = 0;
        m_timestamp  = 0;
    }

private:
    size_t m_count      = 0;
    size_t m_last_count = 0;
    size_t m_bytes      = 0;
    size_t m_last_bytes = 0;
    int64_t m_timestamp = 0;
};

#endif