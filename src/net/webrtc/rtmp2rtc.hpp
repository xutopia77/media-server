#ifndef RTMP2RTC_HPP
#define RTMP2RTC_HPP
#include "MediaPkt.hpp"
#include <map>
#include <memory>
namespace nsMedia {
class RoomSrv;

/**
 * @brief 流写入rtc，流包含rtmp，fileplay
 */
class Rtmp2RtcWriter : public AvWriterBase
{
public:
    explicit Rtmp2RtcWriter(std::shared_ptr<RoomSrv> roomSrv);
    virtual ~Rtmp2RtcWriter();

private:
    std::shared_ptr<RoomSrv> m_roomSrv;

public:
    virtual int write_packet(MediaPkt::Ptr) override;
    virtual std::string get_key() override;
    virtual std::string get_writerid() override;
    virtual void close_writer() override;
    virtual bool is_inited() override;
    virtual void set_init_flag(bool flag) override;
};
}
#endif
