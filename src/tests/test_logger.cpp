#include <gtest/gtest.h>
#include "logger.hpp"
#include <cstdio>
#include <fstream>
#include <sstream>

// Regression: the file sink level is controlled by LOG_SET_FILE_LEVEL
// independently of the console level (previously file output was always DEBUG).
TEST(LoggerFileLevel, FileLevelFiltersFileOutputOnly) {
    const std::string logPath = "/tmp/unit_tests_logger_filelevel.log";
    ::remove(logPath.c_str());

    // isolate the global logger: silence console, file level = WARN
    auto oldConsole = g_logger.m_console_level;
    auto oldFile = g_logger.m_file_level;
    LOG_SET_LEVEL(LOGGER_NONE_LEVEL);
    LOG_SET_FILE_LEVEL(LOGGER_WARN_LEVEL);
    LOG_SET_FILE(logPath);

    LOG_D("filelevel debug line must NOT be written");
    LOG_I("filelevel info line must NOT be written");
    LOG_W("filelevel warn line must be written");
    LOG_E("filelevel error line must be written");

    // restore before reading so later tests keep default behavior
    LOG_SET_FILE("");
    LOG_SET_FILE_LEVEL(oldFile);
    LOG_SET_LEVEL(oldConsole);

    std::ifstream f(logPath);
    std::stringstream ss;
    ss << f.rdbuf();
    std::string content = ss.str();

    EXPECT_EQ(content.find("debug line must NOT"), std::string::npos);
    EXPECT_EQ(content.find("info line must NOT"), std::string::npos);
    EXPECT_NE(content.find("warn line must be written"), std::string::npos);
    EXPECT_NE(content.find("error line must be written"), std::string::npos);

    ::remove(logPath.c_str());
}

// Console level must not affect the file sink filter decision (b_cant_out
// passes when EITHER sink accepts the level; each sink filters on its own).
TEST(LoggerFileLevel, ConsoleLevelDoesNotBlockFileOutput) {
    const std::string logPath = "/tmp/unit_tests_logger_console2file.log";
    ::remove(logPath.c_str());

    auto oldConsole = g_logger.m_console_level;
    auto oldFile = g_logger.m_file_level;
    LOG_SET_LEVEL(LOGGER_ERROR_LEVEL);  // console: ERROR only
    LOG_SET_FILE_LEVEL(LOGGER_TRACE_LEVEL);  // file: everything
    LOG_SET_FILE(logPath);

    LOG_D("console2file debug line must be written to file");

    LOG_SET_FILE("");
    LOG_SET_FILE_LEVEL(oldFile);
    LOG_SET_LEVEL(oldConsole);

    std::ifstream f(logPath);
    std::stringstream ss;
    ss << f.rdbuf();
    std::string content = ss.str();

    EXPECT_NE(content.find("console2file debug line"), std::string::npos);

    ::remove(logPath.c_str());
}
