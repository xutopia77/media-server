
#include <Dvr.h>
#include <cstdint>
#include <fstream>
#include <string>
#include "appKernel.h"
#include "config.hpp"
#include "logger.hpp"
#include "timeex.hpp"
#include <chrono>

#ifndef WIN32
#include <unistd.h>
#endif

namespace nsMedia {

using namespace std;

bool Dvr::enable_dbg_data_wr = false;

void Dvr::makeDirByFullfileName(const std::string& _fullFilename ){
    std::string cmd = "mkdir -p " + getFolderByFullFilename(_fullFilename);
    system(cmd.c_str());
}

/**
 * @brief 流式文件
 * 
 * @param[in] _filename  文件名称，不包含文件夹
 * @param[in] buf  
 * @param[in] len  
 * 
 * @return 
 */
bool Dvr::wr(const std::string _filename, const uint8_t *buf, uint32_t len) {
    if( !enable_dbg_data_wr ){
        return true;
    }
    ofstream ofile;
    auto &filename = _filename;

    auto ios_mod = std::ios_base::app | std::ios::binary;

    ofile.open(filename, ios_mod);
    if (!ofile.is_open()) {
        makeDirByFullfileName(filename);
        ofile.open(filename, ios_mod);
        if (!ofile.is_open()) {
            LOG_W("open file err %s", filename.c_str());
            return false;
        }
    }
    ofile.write((const char *)buf, len);
    ofile.close();
    return true;
}

/**
 * @brief 块式文件
 *
 * @param[in] _filename  文件名称，不包含文件夹
 * @param[in] buf
 * @param[in] len
 *
 * @return
 */
bool Dvr::wr_block_by_rm_first(const std::string filename, const uint8_t *buf, uint32_t len, bool _b_timestamp){
    if( !enable_dbg_data_wr ){
        return true;
    }
    auto ios_mod = std::ios_base::app | std::ios::binary;
    ofstream ofile;
    ofile.open(filename, ios_mod);
    if (!ofile.is_open()) {
        makeDirByFullfileName(filename);
        ofile.open(filename, ios_mod);
        if (!ofile.is_open()) {
            LOG_W("open file err %s", filename.c_str());
            return false;
        }
    }

    BlockHeader fhdr;
    fhdr.len=len;
    fhdr.version = 2;
    
    if( _b_timestamp ){
        std::chrono::system_clock::duration d = std::chrono::system_clock::now().time_since_epoch();
        std::chrono::milliseconds mil = std::chrono::duration_cast<std::chrono::milliseconds>(d);
        fhdr.timestamp = (uint64_t)mil.count();
    }
    else {
        fhdr.timestamp = 0;
    }

    ofile.write((const char*)&fhdr, sizeof(BlockHeader) );
    ofile.write((const char*)buf, len);
    return true;
}

bool Dvr::wr_by_rm_first(const std::string filename, const uint8_t *buf, uint32_t len){
    return wr(filename, buf,len);
}

static void makeBufLogDat(std::stringstream& ss, const uint8_t* _buf, int _len){
    for (int i=0; i<_len; i++) {
        if((i)%32==0 && i!=0){
           ss << "\n  "; 
        }
        else if(i==0) {
            ss << "  ";
        }
        char tmpBuf[8]={0};
        snprintf(tmpBuf, sizeof(tmpBuf), "0x%02x,", _buf[i]);
        ss << tmpBuf;
    }
    ss << "\n";
}

bool Dvr::wr_hex_str_by_rm_first(const std::string& _filename, const uint8_t* _buf, int _len, std::string _desc){
    std::stringstream ss;
    ss << _desc;
    makeBufLogDat(ss, _buf, _len);
    return Dvr::wr_by_rm_first(_filename, (uint8_t*)ss.str().c_str(), ss.str().size() );
}

DvrReader::Status DvrReader::open_file(std::string _filename){
    m_ifile.open(_filename);
    if(!m_ifile.is_open()){
        return Status::OpenFileErr;
    }
    return Status::Ok;
}

// sync 
// _pre_ms : pre read time 
DvrReader::Status DvrReader::get_file_block(int _pre_ms){
    m_cur_status = "";
    m_cur_fhdr = Dvr::BlockHeader();
    // ifile.ignore(skipsize);
    std::streamsize rdsize = sizeof(Dvr::BlockHeader);
    auto re = m_ifile.read((char*)m_cur_buf, rdsize ).gcount();
    if( re != rdsize ){
        m_cur_status = "read over";
        m_end_tms = now_millisec();
        return Status::Err;
    }
    m_cur_fhdr = *(Dvr::BlockHeader*)m_cur_buf;
    
    rdsize = m_cur_fhdr.len;
    if(rdsize > m_max_buflen){
        m_cur_status = "block to max " + to_string(rdsize);
        m_end_tms = now_millisec();
        return Status::Err;
    }
    re = m_ifile.read((char*)m_cur_buf, rdsize ).gcount();
    if( re != rdsize ){
        m_cur_status = "read over";
        m_end_tms = now_millisec();
        return Status::Err;
    }  
    m_fblock_cnt++;

    if(_pre_ms>0){
        auto cur_ms = now_millisec();
        if(m_begin_tms == -1 ){
            m_begin_tms = cur_ms;
            m_first_tms = m_cur_fhdr.timestamp;
        }

        auto rd_timestamp = m_cur_fhdr.timestamp - m_first_tms;
        auto cur_timestamp = cur_ms - m_begin_tms;
        if( rd_timestamp - cur_timestamp  > _pre_ms ){
            do{
                usleep(2*1000);
                cur_timestamp = now_millisec() - m_begin_tms;
            }while(rd_timestamp - cur_timestamp > _pre_ms);
        }
    }
    return Status::Ok;
}

std::string DvrReader::rd_all(std::string filename){
    std::ifstream file(filename);
    if (file.is_open()) {
        std::string content((std::istreambuf_iterator<char>(file)), (std::istreambuf_iterator<char>()));
        file.close();
        return content;
    } else {
        LOG_E("open err %s", filename.c_str() );
        return "";
    }   
}

}


