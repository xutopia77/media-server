#ifdef __FOR_OVER_H_

#include "HlsWriter.hpp"

HlsWriter::HlsWriter(boost::asio::io_context& io_context,
                    const std::string& path, bool rec_enable):work_(io_context)
{
    work_.set_path(path);
    work_.set_rec_enable(rec_enable);
}

HlsWriter::~HlsWriter()
{

}

void HlsWriter::run() {
    work_.run();
}

int HlsWriter::write_packet(MediaPkt::Ptr pkt_ptr) {
    auto new_pkt_ptr = pkt_ptr->copy();
    work_.insert_packet(new_pkt_ptr);
    return 0;
}

std::string HlsWriter::get_key() {
    //ignore
    return "";
}

std::string HlsWriter::get_writerid() {
    //ignore
    return "";
}

void HlsWriter::close_writer() {
    //ignore
    return;
}

bool HlsWriter::is_inited() {
    //ignore
    return true;
}

void HlsWriter::set_init_flag(bool flag) {
    //ignore
    return;
}

#endif