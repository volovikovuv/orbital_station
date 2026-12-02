#pragma once
#include "log_event.h"
#include <string>

class ILogFormatter {
public:
    virtual ~ILogFormatter() = default;

    virtual std::string format(const LogEvent& event) const = 0;
};