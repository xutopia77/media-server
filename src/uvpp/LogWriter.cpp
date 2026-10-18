
#include "include/LogWriter.hpp"

#include <cstring>
#include <ctime>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <chrono>
namespace uv{


LogWriter *LogWriter::Instance() {
    static LogWriter single;
    return &single;
}

void LogWriter::registerInterface(WriteLogCallback callback) {
    callback_ = callback;
}

void LogWriter::ToHex(std::string &message, const char *data, unsigned int size) {
    for (unsigned int i = 0; i < size; i++) {
        char buf[8];
        std::sprintf(buf, " 0x%x ", (unsigned char)data[i]);
        message.append(buf);
    }
}

void LogWriter::ToHex(std::string &message, std::string &data) {
    ToHex(message, data.c_str(), (unsigned)(data.size()));
}
void LogWriter::setLevel(LogWriter::Level level) {
    level_ = level;
}

LogWriter::Level LogWriter::getLevel()
{
    return level_;
}

LogWriter::LogWriter()
    :callback_(nullptr),
    level_(Level::Error){
}

static std::string get_now_str1() {
        static auto now_millisec = []() -> int64_t {
        std::chrono::system_clock::duration d = std::chrono::system_clock::now().time_since_epoch();
        std::chrono::milliseconds mil = std::chrono::duration_cast<std::chrono::milliseconds>(d);

        return (int64_t)mil.count();
    };

    std::time_t t = std::time(nullptr);
    auto tm = std::localtime(&t);
    char dscr_sz[80];

    int now_ms = (int)(now_millisec()%1000);

    sprintf(dscr_sz, "%04d-%02d-%02d %02d:%02d:%02d.%03d",
        tm->tm_year+1900, tm->tm_mon, tm->tm_mday, 
        tm->tm_hour, tm->tm_min, tm->tm_sec, now_ms%1000);
    std::string desc(dscr_sz);
    return desc;
}

static const char *_log_process_file_name(const char *_file) {
    char *pFileName = (char *)strrchr(_file, '/');
    if (NULL == pFileName) {
        pFileName = (char *)_file;
    } else {
        pFileName = pFileName + 1;
    }
    return pFileName;
}

void LogWriter::Logf(LogWriter::Level _lvl, const char *_file, int _line, const char *_buf,
                  bool _isn) {
    static std::map<Level, char *> levelDescMap = {
        {Level::Trace, (char *)"T"},
        {Level::Debug, (char *)"D"},
        {Level::Info, (char *)"I"},
        {Level::Warn, (char *)"W"},
        {Level::Error, (char *)"E"},
        {Level::Fatal, (char *)"F"}};

    std::stringstream ss;
    const std::string strTime_ = get_now_str1();
    const char* strTime = strTime_.c_str() + 5;
    ss << "[" << levelDescMap[_lvl] << "] "
       << "[" << strTime << "] " << _log_process_file_name(_file) << "#" << _line
       << " : " << _buf;
    if (_isn) { ss << "\n"; }
    std::cout << ss.str();
}


}
