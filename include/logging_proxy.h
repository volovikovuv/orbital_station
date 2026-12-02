#pragma once
#include "i_logger.h"
#include <memory>
#include <string>

class LoggingProxy : public ILogger {
private:
    std::unique_ptr<ILogger> currentLogger_;
    std::unique_ptr<ILogFormatter> formatter_;

public:
    LoggingProxy(std::unique_ptr<ILogger> logger,
                 std::unique_ptr<ILogFormatter> formatter);
    ~LoggingProxy() override = default;

    LoggingProxy(const LoggingProxy&) = delete;
    LoggingProxy& operator=(const LoggingProxy&) = delete;

    void log(const LogEvent& event) override;

    void setLogger(std::unique_ptr<ILogger> logger);
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;

    bool setLoggerFromString(const std::string& type);
    bool setFormatterFromString(const std::string& type);
};