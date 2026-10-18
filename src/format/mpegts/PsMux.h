
#ifndef _PSMUX_H
#define _PSMUX_H

#include "MediaPkt.hpp"
#include "mpeg-ps.h"
#include "utils.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
namespace nsMedia {
class PsMux {
protected:
    PsMux() {}
public:
    using Ptr = std::shared_ptr<PsMux>;
    std::string m_status;
    std::function<void(const char* _buf, size_t _len )> m_pkt_cbk;
    ~PsMux() {}
    static PsMux::Ptr New();
    virtual bool handle_pkt(const MediaPkt::Ptr _pkt) = 0;
};

class PsMuxImpl : public PsMux{
    private:
        uint32_t m_buf_max_size = 1024*1024*2;
        uint32_t m_cur_buf_size = 0;
        char* m_mux_buf = nullptr;
        struct ps_muxer_func_t m_handler;
        ps_muxer_t* m_ps_ctx = nullptr;
        std::map<int, int> m_streams;
        static void* ps_alloc(void* /*param*/, size_t bytes);
        static void ps_free(void* /*param*/, void* /*packet*/);
        static int ps_write(void* param, int stream, void* packet, size_t bytes);
        bool init();
        std::vector<uint8_t> m_sps;
        std::vector<uint8_t> m_pps;
        std::vector<uint8_t> m_sei;
        bool do_mux(const MediaPkt::Ptr& _pkt);
    public:
        PsMuxImpl(){
            m_mux_buf = new char[m_buf_max_size];
            init();
        }
        ~PsMuxImpl(){
            if(m_mux_buf){
                delete [] m_mux_buf;
                m_mux_buf = nullptr;
            }
            if(m_ps_ctx){
                ps_muxer_destroy(m_ps_ctx);
                m_ps_ctx = nullptr;
            }
        }
        virtual bool handle_pkt(const MediaPkt::Ptr _pkt) override;
};
}
#endif
