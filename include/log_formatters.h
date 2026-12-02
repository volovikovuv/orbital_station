#pragma once
#include "i_log_formatter.h"
#include <memory>
#include <string>

class TextFormatter : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;
};

class JsonFormatter : public ILogFormatter {
private:
    static std::string escapeJson(const std::string& value);

public:
    std::string format(const LogEvent& event) const override;
};

class CsvFormatter : public ILogFormatter {
private:
    static std::string sanitizeCsv(const std::string& value);

public:
    std::string format(const LogEvent& event) const override;
};

std::unique_ptr<ILogFormatter> createFormatter(const std::string& type);