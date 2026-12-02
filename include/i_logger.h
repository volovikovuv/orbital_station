#pragma once
#include "i_log_formatter.h"
#include "log_event.h"
#include <memory>

class ILogger {
public:
    virtual ~ILogger() = default;

    virtual void log(const LogEvent& event) = 0;
    virtual void setFormatter(std::unique_ptr<ILogFormatter> formatter) = 0;
};