#ifndef DATA_BUFFER_H
#define DATA_BUFFER_H
#include "logger.hpp"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <string>
#include <vector>
#include <memory>
namespace nsMedia {
#define EXTRA_LEN (10*1024)

#define PRE_RESERVE_HEADER_SIZE 200

class DataBuffer
{
public:
    DataBuffer(size_t data_size = EXTRA_LEN);
    ~DataBuffer();

    DataBuffer(const DataBuffer& input);//deep copy
    DataBuffer& operator=(const DataBuffer& input);//deep copy

public:
    int append_data(const char* input_data, size_t input_len);
    char* consume_data(int consume_len);
    void reset();

    char* data();
    size_t data_len();
    bool require(size_t len);

public:
    bool m_sent_flag     = false;
    std::string m_dst_ip;
    uint16_t    m_dst_port = 0;

private:
    char* m_buffer       = nullptr;
    size_t m_buffer_size = 0;
    int m_data_len       = 0;
    int m_start          = PRE_RESERVE_HEADER_SIZE;
    int m_end            = 0;
};

typedef std::shared_ptr<DataBuffer> DATA_BUFFER_PTR;
}
#endif //DATA_BUFFER_H