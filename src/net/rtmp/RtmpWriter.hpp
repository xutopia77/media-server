#ifndef RTMP_WRITER_HPP
#define RTMP_WRITER_HPP
#include "RtmpPub.hpp"
#include "MediaPkt.hpp"
#include <memory>

namespace nsMedia {
namespace nsRtmp {




class RtmpServerSession;
class RtmpWriter : public AvWriterBase
{
public:
    RtmpWriter(RtmpServerSession* session);
    virtual ~RtmpWriter();

public:
    virtual int write_packet(MediaPkt::Ptr) override;
    virtual std::string get_key() override;
    virtual std::string get_writerid() override;
    virtual void close_writer() override;
    virtual bool is_inited() override;
    virtual void set_init_flag(bool flag) override;

private:
    RtmpServerSession* session_;
    bool init_flag_ = false;
    bool closed_ = false;
};

typedef std::shared_ptr<RtmpWriter> RTMP_WRITER_PTR;
}}
#endif