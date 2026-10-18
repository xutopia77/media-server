#ifndef LOGGER_HPP
#define LOGGER_HPP

#include <string>
#include <stdint.h>
#include <stdarg.h>
#include <cstdio>
#include <stdexcept>
#include <assert.h>
#include <stdio.h>
#include <sstream>
#include <iostream>
#include <assert.h>
#include <map>
#include <string.h>

#ifndef WIN32
#include <unistd.h>
#endif

#include "appKernel.h"
#include "timeex.hpp"

#define __LOGGER_BUFFER_SIZE (20*1024)

enum LOGGER_LEVEL {
    LOGGER_NONE_LEVEL,
    LOGGER_ERROR_LEVEL,
    LOGGER_WARN_LEVEL,
    LOGGER_INFO_LEVEL,
    LOGGER_DEBUG_LEVEL,
    LOGGER_TRACE_LEVEL,
};

class Logger {
public:
    enum LOGGER_LEVEL m_file_level = LOGGER_DEBUG_LEVEL;
    enum LOGGER_LEVEL m_console_level = LOGGER_INFO_LEVEL;
    Logger(const std::string filename = "") : m_filename(filename) {}
    ~Logger() {
#ifdef __linux__
        sync();
#endif
    }

public:
    void set_filename(const std::string &filename, bool rm_first=true);
    void set_console_level(enum LOGGER_LEVEL level) { m_console_level = level; }
    void set_file_level(enum LOGGER_LEVEL level) { m_file_level = level; }
    bool set_console_level(std::string _strLvl);
    bool set_file_level(std::string _strLvl);
    bool b_cant_out(LOGGER_LEVEL _lvl){
        return m_file_level >= _lvl || m_console_level >= _lvl ;
    }
    void Logf(LOGGER_LEVEL _lvl, const char *_file, int _line, const char *_buf, bool _isn=true);
private:
    std::string m_filename;
    std::string m_filenameInfo;
};

inline bool Logger::set_console_level(std::string _strLvl) {
    static std::map<std::string, LOGGER_LEVEL> lvlMap = {
        {"NONE", LOGGER_NONE_LEVEL}, {"ERROR", LOGGER_ERROR_LEVEL}, {"WARN", LOGGER_WARN_LEVEL},
        {"INFO", LOGGER_INFO_LEVEL}, {"DEBUG", LOGGER_DEBUG_LEVEL}, {"TRACE", LOGGER_TRACE_LEVEL}};

    if (lvlMap.find(_strLvl) == lvlMap.end()) {
        fprintf(stderr, "not find str lvl=%s\n", _strLvl.c_str());
        return false;
    }
    set_console_level(lvlMap[_strLvl]);
    return true;
}

inline bool Logger::set_file_level(std::string _strLvl) {
    static std::map<std::string, LOGGER_LEVEL> lvlMap = {
        {"NONE", LOGGER_NONE_LEVEL}, {"ERROR", LOGGER_ERROR_LEVEL}, {"WARN", LOGGER_WARN_LEVEL},
        {"INFO", LOGGER_INFO_LEVEL}, {"DEBUG", LOGGER_DEBUG_LEVEL}, {"TRACE", LOGGER_TRACE_LEVEL}};

    if (lvlMap.find(_strLvl) == lvlMap.end()) {
        fprintf(stderr, "not find str lvl=%s\n", _strLvl.c_str());
        return false;
    }
    set_file_level(lvlMap[_strLvl]);
    return true;
}

inline void Logger::set_filename(const std::string &filename, bool rm_first) {
    m_filename = filename;
    auto removeLogSuffix = [](const std::string &str) -> std::string {
        const std::string logSuffix = ".log";
        size_t pos = str.rfind(logSuffix);
        if (pos != std::string::npos && pos + logSuffix.size() == str.size()) {
            return str.substr(0, pos);
        }
        return str;
    };
    if (m_filename.empty()) {
        return;
    }

    m_filenameInfo = removeLogSuffix(m_filename);
    if (m_filenameInfo.empty()) {
        m_filenameInfo = m_filename + "-I.log";
    }
    else {
        m_filenameInfo += "-I.log";
    }

    if (rm_first) {
        if (!m_filenameInfo.empty()) {
            std::string cmd = "rm -rf " + m_filenameInfo;
            system(cmd.c_str());
        }
        if (!m_filename.empty()) {
            std::string cmd = "rm -rf " + m_filename;
            system(cmd.c_str());
        }
    }
}

inline void Logger::Logf(LOGGER_LEVEL _lvl, const char *_file, int _line, const char *_buf, bool _isn) {
    static std::map<LOGGER_LEVEL, std::string> levelDescMap = {{LOGGER_TRACE_LEVEL, "T"},
                                                               {LOGGER_DEBUG_LEVEL, "D"},
                                                               {LOGGER_INFO_LEVEL, "I"},
                                                               {LOGGER_WARN_LEVEL, "W"},
                                                               {LOGGER_ERROR_LEVEL, "E"}};
    
    auto _log_process_file_name = [](const char *_file) -> const char* {
        char *pFileName = (char *)strrchr(_file, '/');
        if (NULL == pFileName) {
            pFileName = (char *)_file;
        }
        else {
            pFileName = pFileName + 1;
        }
        return pFileName;
    };
    
    std::stringstream ss;
    const std::string strTime_ = get_now_str();
    std::string strTime = strTime_.substr(5, strTime_.size());
    
    #ifdef APP_RELEASE 
    ss << "[" << levelDescMap[_lvl] << "] " << "[" << strTime << "]:" << _buf;
    #else
    ss << "[" << levelDescMap[_lvl] << "] " << "[" << strTime << "] " << _log_process_file_name(_file) << "#" << _line
       << " : " << _buf;
    #endif

    if (_isn) {
        ss << "\r\n";
    }

    if (!m_filename.empty()) {
        if (m_file_level >= _lvl) {
            FILE *file_p = fopen(m_filename.c_str(), "ab+");
            if (file_p) {
                fwrite(ss.str().c_str(), ss.str().length(), 1, file_p);
                fclose(file_p);
            }
            if (LOGGER_INFO_LEVEL >= _lvl) {
                if (!m_filenameInfo.empty()) {
                    FILE *file_p = fopen(m_filenameInfo.c_str(), "ab+");
                    if (file_p) {
                        fwrite(ss.str().c_str(), ss.str().length(), 1, file_p);
                        fclose(file_p);
                    }
                }
            }
        }
    }
    if (m_console_level >= _lvl) {
        std::cout << ss.str();
    }
}

inline Logger& get_logger() {
    static Logger g_logger;
    return g_logger;
}

#define g_logger get_logger()

inline void _LogUtilf(bool _isn, LOGGER_LEVEL _lvl, const char* _file, int _line, const char* fmt, ...) {
    if ( !g_logger.b_cant_out(_lvl) ) {
        return;
    }
    thread_local char buff[__LOGGER_BUFFER_SIZE];
    char* buffer = buff;
    size_t bsize = sizeof(buff);
    va_list ap;
    va_start(ap, fmt);
    int ret_len = vsnprintf(buffer, bsize, fmt, ap);
    buffer[ret_len] = 0;
    va_end(ap);
    g_logger.Logf(_lvl, _file, _line, buffer, _isn );
}

inline void _LogInfoData(LOGGER_LEVEL _lvl, const char* _file, int _line,  const uint8_t* data, size_t len, const char* dscr) {
    if ( !g_logger.b_cant_out(_lvl) ) {
        return;
    }
    char print_data[16*1024];
    size_t print_len = 0;
    const int MAX_LINES = 12;
    int line = 0;
    int index = 0;
    print_len += snprintf(print_data, sizeof(print_data), "%s", dscr);
    for (index = 0; index < (int)len; index++) {
        if ((index%16) == 0) {
            print_len += snprintf(print_data + print_len, sizeof(print_data) - print_len, "\r\n");
            if (++line > MAX_LINES) {
                break;
            }
        }
        print_len += snprintf(print_data + print_len, sizeof(print_data) - print_len,
            " %02x", *(static_cast<const uint8_t*>(data + index)));
    }

    print_data[print_len] = 0;
    g_logger.Logf(_lvl, _file, _line, print_data, true );
}

#define LOG_HEX(_dat, _len, _desc )   _LogInfoData(LOGGER_INFO_LEVEL, __FILE__, __LINE__, _dat, _len, _desc )
#define LOG_HEX_T(_dat, _len, _desc ) _LogInfoData(LOGGER_TRACE_LEVEL, __FILE__, __LINE__, _dat, _len, _desc )
#define LOG_HEX_D(_dat, _len, _desc ) _LogInfoData(LOGGER_DEBUG_LEVEL, __FILE__, __LINE__, _dat, _len, _desc )
#define LOG_HEX_I(_dat, _len, _desc ) _LogInfoData(LOGGER_INFO_LEVEL, __FILE__, __LINE__, _dat, _len, _desc )
#define LOG_HEX_W(_dat, _len, _desc ) _LogInfoData(LOGGER_WARN_LEVEL, __FILE__, __LINE__, _dat, _len, _desc )
#define LOG_HEX_E(_dat, _len, _desc ) _LogInfoData(LOGGER_ERROR_LEVEL, __FILE__, __LINE__, _dat, _len, _desc )

#define LINE_LOG_T(format, ...)  _LogUtilf(true, LOGGER_TRACE_LEVEL, __FILE__, __LINE__, format, ##__VA_ARGS__)
#define LINE_LOG_D(format, ...)  _LogUtilf(true, LOGGER_DEBUG_LEVEL, __FILE__, __LINE__, format, ##__VA_ARGS__)
#define LINE_LOG_I(format, ...)  _LogUtilf(true, LOGGER_INFO_LEVEL, __FILE__, __LINE__, format, ##__VA_ARGS__)
#define LINE_LOG_W(format, ...)  _LogUtilf(true, LOGGER_WARN_LEVEL, __FILE__, __LINE__, format, ##__VA_ARGS__)
#define LINE_LOG_E(format, ...)  _LogUtilf(true, LOGGER_ERROR_LEVEL, __FILE__, __LINE__, format, ##__VA_ARGS__)


#define LOG_T  LINE_LOG_T 
#define LOG_D  LINE_LOG_D
#define LOG_I  LINE_LOG_I
#define LOG_W  LINE_LOG_W
#define LOG_E  LINE_LOG_E


// #define LOG_T(format, ...)  _LogUtilf(false, LOGGER_TRACE_LEVEL, __FILE__, __LINE__, format, ##__VA_ARGS__)
// #define LOG_D(format, ...)  _LogUtilf(false, LOGGER_DEBUG_LEVEL, __FILE__, __LINE__, format, ##__VA_ARGS__)
// #define LOG_I(format, ...)  _LogUtilf(false, LOGGER_INFO_LEVEL, __FILE__, __LINE__, format, ##__VA_ARGS__)
// #define LOG_W(format, ...)  _LogUtilf(false, LOGGER_WARN_LEVEL, __FILE__, __LINE__, format, ##__VA_ARGS__)
// #define LOG_E(format, ...)  _LogUtilf(false, LOGGER_ERROR_LEVEL, __FILE__, __LINE__, format, ##__VA_ARGS__)


#define NET_LOG_T LOG_T
#define NET_LOG_D LOG_D
#define NET_LOG_I LOG_I
#define NET_LOG_W LOG_W
#define NET_LOG_E LOG_E

#define SIP_LOG_T LOG_T
#define SIP_LOG_D LOG_D


#define LOG_T_LINE LINE_LOG_T
#define LOG_D_LINE LINE_LOG_D
#define LOG_I_LINE LINE_LOG_I
#define LOG_W_LINE LINE_LOG_W
#define LOG_E_LINE LINE_LOG_E


#define log_info_data LOG_HEX

#define LOG_SET_LEVEL(_lvl) g_logger.set_console_level(_lvl)
#define LOG_SET_FILE_LEVEL(_lvl) g_logger.set_file_level(_lvl)
#define LOG_SET_LEVEL_BY_STR(_strlvl) g_logger.set_console_level(_strlvl)
#define LOG_SET_FILE(_filename) g_logger.set_filename(_filename)

#define FATAL(...)  do{LOG_E(__VA_ARGS__);exit(-1);}while(0)
#define user_assert assert 
#define usr_assert(_expr)                                                            \
    do {                                                                             \
        if (!(_expr)) { FATAL("%s", #_expr); }                                       \
    } while (0)


class MediaServerError : public std::runtime_error
{
public:
    explicit MediaServerError(const char* description) : std::runtime_error(description)
    {
    }
};

#define MS_THROW_ERROR(desc, ...) \
    do \
    { \
        char exp_buffer[1024]; \
        int exp_ret_len = std::snprintf(exp_buffer, sizeof(exp_buffer), desc, ##__VA_ARGS__); \
        exp_buffer[exp_ret_len] = 0; \
        throw MediaServerError(exp_buffer); \
    } while (false)


#endif
