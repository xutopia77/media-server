#ifndef MPEGTS_DEMUX_H
#define MPEGTS_DEMUX_H
#include "MpegtsPub.hpp"
#include "DataBuffer.hpp"
#include <string>
#include <memory>
#include <vector>
#include <unordered_map>
namespace nsMedia {
class MpegtsDemux {
public:
    MpegtsDemux();
    ~MpegtsDemux();

    int decode(DATA_BUFFER_PTR data_ptr, AvFormatCallback* callback);

private:
    int decode_unit(unsigned char* data_p, AvFormatCallback* callback);
    bool is_pmt(unsigned short pmt_id);
    int pes_parse(unsigned char* p, size_t npos, unsigned char** ret_pp, size_t& ret_size,
            uint64_t& dts, uint64_t& pts);
    void insert_into_databuf(unsigned char* data_p, size_t data_size, unsigned short pid);
    void on_callback(AvFormatCallback* callback, unsigned short pid, uint64_t dts, uint64_t pts);

private:
    PatInfo _pat;
    PmtInfo _pmt;
    std::vector<DATA_BUFFER_PTR> _data_buffer_vec;
    size_t _data_total;
    unsigned short _last_pid;
    uint64_t _last_dts;
    uint64_t _last_pts;
};

typedef std::shared_ptr<MpegtsDemux> TS_DEMUX_PTR;
}
#endif
