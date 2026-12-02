#include "../include/log_event.h"
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

std::string logLevelToString(const LogLevel level) {
    switch (level) {
        case LogLevel::INFO:    return "INFO";
        case LogLevel::WARNING: return "WARNING";
        case LogLevel::ERROR:   return "ERROR";
        case LogLevel::ALERT:   return "ALERT";
    }
    return "INFO";
}

LogEvent::LogEvent(const LogLevel lvl, const std::string& src, const std::string& msg)
    : timestamp(getCurrentTimestamp()), level(lvl), source(src), message(msg) {}

LogEvent::LogEvent(const std::string& ts, const LogLevel lvl, const std::string& src, const std::string& msg)
    : timestamp(ts), level(lvl), source(src), message(msg) {}

std::string LogEvent::getCurrentTimestamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t currentTime = std::chrono::system_clock::to_time_t(now);

    std::tm localTime{};
#ifdef _WIN32
    localtime_s(&localTime, &currentTime);
#else
    localtime_r(&currentTime, &localTime);
#endif

    std::ostringstream oss;
    oss << std::put_time(&localTime, "%Y-%m-%dT%H:%M:%S");
    return oss.str();
}