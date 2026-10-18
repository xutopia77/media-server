#ifdef __FOR_OVER_H_

#ifndef HLS_WRITER_HPP
#define HLS_WRITER_HPP
#include <stdint.h>
#include <stddef.h>
#include <string>

#include "MediaPkt.hpp"
#include "HlsWorker.hpp"

class HlsWriter : public AvWriterBase
{
public:
    HlsWriter(boost::asio::io_context& io_context,
            const std::string& path, bool rec_enable);
    virtual ~HlsWriter();

    void run();

public:
    virtual int write_packet(MediaPkt::Ptr) override;
    virtual std::string get_key() override;
    virtual std::string get_writerid() override;
    virtual void close_writer() override;
    virtual bool is_inited() override;
    virtual void set_init_flag(bool flag) override;

private:
    HlsWorker work_;
};

#endif
#endif
