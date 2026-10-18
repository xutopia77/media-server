#include "DataBuffer.hpp"
#include <cstring>
namespace nsMedia {
DataBuffer::DataBuffer(size_t data_size) {
    m_buffer      = new char[data_size + PRE_RESERVE_HEADER_SIZE];
    m_buffer_size = data_size;
    m_start       = PRE_RESERVE_HEADER_SIZE;
    m_end         = PRE_RESERVE_HEADER_SIZE;
    m_data_len    = 0;
    std::memset(m_buffer, 0, data_size);
}

DataBuffer::DataBuffer(const DataBuffer& input) {
    m_sent_flag     = input.m_sent_flag;
    m_dst_ip        = input.m_dst_ip;
    m_dst_port      = input.m_dst_port;


    m_buffer        = new char[input.m_buffer_size + PRE_RESERVE_HEADER_SIZE];
    m_buffer_size   = input.m_buffer_size;
    m_data_len      = input.m_data_len;
    m_start         = input.m_start;
    m_end           = input.m_end;

    memcpy(m_buffer, input.m_buffer, m_data_len);
}

DataBuffer& DataBuffer::operator=(const DataBuffer& input) {
    m_sent_flag     = input.m_sent_flag;
    m_dst_ip        = input.m_dst_ip;
    m_dst_port      = input.m_dst_port;


    m_buffer        = new char[input.m_buffer_size + PRE_RESERVE_HEADER_SIZE];
    m_buffer_size   = input.m_buffer_size;
    m_data_len      = input.m_data_len;
    m_start         = input.m_start;
    m_end           = input.m_end;

    memcpy(m_buffer, input.m_buffer, m_data_len);
    return *this;
}

DataBuffer::~DataBuffer() {
    if (m_buffer)
    {
        delete[] m_buffer;
        m_buffer = nullptr;
    }
}

int DataBuffer::append_data(const char* input_data, size_t input_len) {
    if ((input_data == nullptr) || (input_len == 0)) {
        return 0;
    }

    bool is_overlap = (input_data >= m_buffer && input_data < m_buffer + m_buffer_size);
    char* temp_data = nullptr;
    
    if (is_overlap) {
        temp_data = new char[input_len];
        memcpy(temp_data, input_data, input_len);
        input_data = temp_data;
    }

    if ((size_t)m_end + input_len > (m_buffer_size - PRE_RESERVE_HEADER_SIZE)) {
        if (m_data_len + input_len >= (m_buffer_size - PRE_RESERVE_HEADER_SIZE)) {
            int new_len = m_data_len + (int)input_len + EXTRA_LEN;
            char* new_buffer = new char[new_len];
            memcpy(new_buffer + PRE_RESERVE_HEADER_SIZE, m_buffer + m_start, m_data_len);
            memcpy(new_buffer + PRE_RESERVE_HEADER_SIZE + m_data_len, input_data, input_len);
            delete[] m_buffer;
            m_buffer      = new_buffer;
            m_buffer_size = new_len;
            m_data_len    += input_len;
            m_start     = PRE_RESERVE_HEADER_SIZE;
            m_end       = m_start + m_data_len;
            if (temp_data) delete[] temp_data;
            return m_data_len;
        }
        if (m_data_len >= m_start) {
            char* temp_p = new char[m_data_len];
            memcpy(temp_p, m_buffer + m_start, m_data_len);
            memcpy(m_buffer + PRE_RESERVE_HEADER_SIZE, temp_p, m_data_len);
            delete[] temp_p;
        } else {
            memmove(m_buffer + PRE_RESERVE_HEADER_SIZE, m_buffer + m_start, m_data_len);
        }
        
        memcpy(m_buffer + PRE_RESERVE_HEADER_SIZE + m_data_len, input_data, input_len);
        
        m_data_len += input_len;
        m_start     = PRE_RESERVE_HEADER_SIZE;
        m_end       = m_start + m_data_len;
        if (temp_data) delete[] temp_data;
        return m_data_len;
    }

    memcpy(m_buffer + m_end, input_data, input_len);
    m_data_len += (int)input_len;
    m_end += (int)input_len;

    if (temp_data) delete[] temp_data;
    return m_data_len;
}

char* DataBuffer::consume_data(int consume_len) {
    if (consume_len > m_data_len) {
        LOG_E("consume_len:%d, m_data_len:%d", consume_len, m_data_len);
        return nullptr;
    }

    if (consume_len < 0) {
        if ((m_start + consume_len) < 0) {
            return nullptr;
        }
    }
    m_start    += consume_len;
    m_data_len -= consume_len;

    return m_buffer + m_start;
}

void DataBuffer::reset() {
    m_start    = PRE_RESERVE_HEADER_SIZE;
    m_end      = PRE_RESERVE_HEADER_SIZE;
    m_data_len = 0;
}

char* DataBuffer::data() {
    return m_buffer + m_start;
}

size_t DataBuffer::data_len() {
    return m_data_len;
}

bool DataBuffer::require(size_t len) {
    if ((int)len <= m_data_len) {
        return true;
    }
    return false;
}
}