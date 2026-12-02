#pragma once
#include <string>

#ifdef ERROR
#undef ERROR
#endif

enum class LogLevel {
    INFO,
    WARNING,
    ERROR,
    ALERT
};

std::string logLevelToString(LogLevel level);

struct LogEvent {
    std::string timestamp;
    LogLevel level;
    std::string source;
    std::string message;

    LogEvent(LogLevel lvl, const std::string& src, const std::string& msg);
    LogEvent(const std::string& ts, LogLevel lvl, const std::string& src, const std::string& msg);

    static std::string getCurrentTimestamp();
};