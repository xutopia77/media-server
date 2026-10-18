
#ifndef     UV_LOG_INTERFACE_HPP
#define     UV_LOG_INTERFACE_HPP

#include <cstdarg>
#include  <string>
#include  <functional>
#include  <vector>

#include "logger.hpp"

#define   USED_STD_OUT     1

namespace uv
{

class LogWriter
{
public:
    using WriteLogCallback = std::function<void(int,const std::string&)>;

    enum class Level{
        Trace,
        Debug,
        Info,
        Warn,
        Error,
        Fatal,
        LevelSize
    };
    static LogWriter* Instance();
    static void ToHex(std::string& message, const char* data, unsigned int size);
    static void ToHex(std::string& message, std::string& data);
    bool b_cant_out(Level _lvl){
        return _lvl < level_;
    }
public:
    void registerInterface(WriteLogCallback callback);
    void write(Level level, const std::string& data);
    void write(Level level, const std::string&& data);
    void setLevel(LogWriter::Level level);
    LogWriter::Level getLevel();
    const std::string& getLevelName(LogWriter::Level level);
    void Logf(Level _lvl, const char *_file, int _line, const char *_buf, bool _isn=true);
private:
    LogWriter();
    WriteLogCallback callback_;
    Level level_;
    std::vector<std::string> levelStr_;
    std::string nullLevel_;
};

extern LogWriter g_logger;

inline void _net_LogUtilf(bool _isn, LogWriter::Level _lvl, const char* _file, int _line, const char* fmt, ...) {
    // if ( LogWriter::Instance()->b_cant_out(_lvl) ) {
    //     return;
    // }
    char buffer[1024]={0};
    size_t bsize = sizeof(buffer);
    va_list ap;
    va_start(ap, fmt);
    int ret_len = vsnprintf(buffer, bsize, fmt, ap);
    buffer[ret_len] = 0;
    va_end(ap);
    LogWriter::Instance()->Logf(_lvl, _file, _line, buffer, _isn );
}

// #define NET_LOG_T(format, ...)  _net_LogUtilf(false, LogWriter::Level::Trace, __FILE__, __LINE__, format, ##__VA_ARGS__)
// #define NET_LOG_D(format, ...)  _net_LogUtilf(false, LogWriter::Level::Debug, __FILE__, __LINE__, format, ##__VA_ARGS__)
// #define NET_LOG_I(format, ...)  _net_LogUtilf(false, LogWriter::Level::Info, __FILE__, __LINE__, format, ##__VA_ARGS__)
// #define NET_LOG_W(format, ...)  _net_LogUtilf(false, LogWriter::Level::Warn, __FILE__, __LINE__, format, ##__VA_ARGS__)
// #define NET_LOG_E(format, ...)  _net_LogUtilf(false, LogWriter::Level::Error, __FILE__, __LINE__, format, ##__VA_ARGS__)

}
#endif 

