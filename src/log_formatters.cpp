#include "../include/log_formatters.h"
#include <algorithm>
#include <cctype>
#include <sstream>

std::string TextFormatter::format(const LogEvent& event) const {
    std::ostringstream oss;
    oss << '[' << event.timestamp << "] "
        << '[' << logLevelToString(event.level) << "] "
        << '[' << event.source << "] "
        << event.message;
    return oss.str();
}

std::string JsonFormatter::escapeJson(const std::string& value) {
    std::ostringstream oss;
    for (const char ch : value) {
        switch (ch) {
            case '"':  oss << "\\\""; break;
            case '\\': oss << "\\\\"; break;
            case '\b': oss << "\\b";  break;
            case '\f': oss << "\\f";  break;
            case '\n': oss << "\\n";  break;
            case '\r': oss << "\\r";  break;
            case '\t': oss << "\\t";  break;
            default:   oss << ch;     break;
        }
    }
    return oss.str();
}

std::string JsonFormatter::format(const LogEvent& event) const {
    std::ostringstream oss;
    oss << "{\"timestamp\": \"" << event.timestamp
        << "\", \"level\": \"" << logLevelToString(event.level)
        << "\", \"source\": \"" << escapeJson(event.source)
        << "\", \"message\": \"" << escapeJson(event.message)
        << "\"}";
    return oss.str();
}

std::string CsvFormatter::sanitizeCsv(const std::string& value) {
    std::string result = value;
    for (char& ch : result) {
        if (ch == ';' || ch == '\n' || ch == '\r') {
            ch = ' ';
        }
    }
    return result;
}

std::string CsvFormatter::format(const LogEvent& event) const {
    std::ostringstream oss;
    oss << sanitizeCsv(event.timestamp) << ';'
        << logLevelToString(event.level) << ';'
        << sanitizeCsv(event.source) << ';'
        << sanitizeCsv(event.message);
    return oss.str();
}

std::unique_ptr<ILogFormatter> createFormatter(const std::string& type) {
    std::string normalized = type;
    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                   [](const unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

    if (normalized == "text") {
        return std::make_unique<TextFormatter>();
    }
    if (normalized == "json") {
        return std::make_unique<JsonFormatter>();
    }
    if (normalized == "csv") {
        return std::make_unique<CsvFormatter>();
    }
    return nullptr;
}