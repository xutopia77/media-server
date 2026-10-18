
#ifndef _DVR_H
#define _DVR_H

#include <cstdio>
#include <fstream>
#include <string>
#include <cstdint>


#define _IN_MEDIA_APP_ 1

#if _IN_MEDIA_APP_
#include "MsTypedef.h"
#include "AppDvrFile.h"
#else 
struct BufTuple{
    uint8_t* ptr = nullptr;
    size_t len=0;
};
#endif

namespace nsMedia {
#define DVR_MAKE_FILE_NAME(_filename) (std::string("./data/out/") + (_filename))

class Dvr {
public:
    static bool enable_dbg_data_wr;
    // struct FileHeader {
    //     uint32_t version = 1;
    //     uint32_t type = 0;
    //     uint32_t len = 0;
    // };
    struct BlockHeader {
        uint32_t version = 2;
        uint32_t type = 0;
        uint32_t len = 0;
        uint32_t res1 = 0;
        int64_t timestamp=0;//ms
        uint8_t res[64]={0};
    };
    static std::string getFolderByFullFilename(const std::string &_fullFilename) {
        size_t lastSlashPos = _fullFilename.find_last_of("/\\");
        return _fullFilename.substr(0, lastSlashPos);
    }
    static void makeDirByFullfileName(const std::string &_fullFilename);
    // static std::string rdAll(const std::string filename);
    static bool wr(const std::string filename, const uint8_t *buf, uint32_t len);
    // static bool wrFileBlock(const std::string filename, const uint8_t *_buf, uint32_t _len);
    // ------
    // The historical "rm old file first, then append" dump behavior was
    // removed: these helpers now just append like wr(). Names are kept so
    // the many debug dump call sites stay unchanged.
    static bool wr_by_rm_first(const std::string filename, const uint8_t *_buf, uint32_t _len);
    static bool wr_by_rm_first(const std::string filename, const char *_buf, uint32_t _len){
        return wr_by_rm_first(filename, (const uint8_t*)_buf, _len);
    }
    static bool wr_by_rm_first(const std::string filename, const BufTuple& _buf_tup){
        return wr_by_rm_first(filename, (const uint8_t*)_buf_tup.ptr, _buf_tup.len);
    }

    // ------
    static bool wr_block_by_rm_first(const std::string filename, const uint8_t *_buf, uint32_t _len, bool _b_timestamp=false);
    static bool wr_block_by_rm_first(const std::string filename, const char *_buf, uint32_t _len, bool _b_timestamp=false){
        return wr_block_by_rm_first( filename, (const uint8_t*)_buf,  _len, _b_timestamp);
    }
    static bool wr_block_by_rm_first(const std::string filename, const BufTuple& _buf_tup, bool _b_timestamp=false){ 
        return wr_block_by_rm_first(filename, (const uint8_t*)_buf_tup.ptr, _buf_tup.len, _b_timestamp);
    }
    // ------
    static bool wr_hex_str_by_rm_first(const std::string& _filename, const uint8_t* _buf, int _len, std::string _desc);
    static bool wr_hex_str_by_rm_first(const std::string& _filename, const char* _buf, int _len, std::string _desc){
        return wr_hex_str_by_rm_first(_filename, (const uint8_t*)_buf, _len, _desc);
    }
    static bool wr_hex_str_by_rm_first(const std::string& _filename, const BufTuple& _buf_tup, std::string _desc){
        return wr_hex_str_by_rm_first(_filename, (const uint8_t*)_buf_tup.ptr, _buf_tup.len, _desc);
    }
    // ------

    // static bool wrFilePlayDemux(const std::string filename_, const uint8_t *buf_, uint32_t len_) {
    //     return wr(filename_, buf_, len_);
    // }
    static std::string process_file_name(std::string _filename);
};

class DvrReader {
private:
    std::ifstream m_ifile;
    const uint32_t m_max_buflen = 1024*1024*4;
    int64_t m_first_tms = -1;
    int64_t m_begin_tms = -1;
    int64_t m_end_tms = -1;
public:
    enum class Status {
        Ok,
        Err,
        Eof,
        OpenFileErr,
    };
    Dvr::BlockHeader m_cur_fhdr;
    Dvr::BlockHeader m_file_fhdr;
    uint32_t m_fblock_cnt = 0;
    char* m_cur_buf = nullptr ;
    std::string m_cur_status;
    DvrReader(){
        m_cur_buf = new char[m_max_buflen];
        m_file_fhdr.version = 0;
    }
    ~DvrReader() {
        if (m_ifile.is_open()) {
            m_ifile.close();
        }
        delete [] m_cur_buf;
        m_cur_buf = nullptr;
    }
    Status open_file(std::string _filename);
    Status get_file_block(int _pre_ms=-1);
    int64_t get_cost_ms(){ return m_end_tms - m_begin_tms; }
    static std::string rd_all(std::string filename);
};
}
#endif
