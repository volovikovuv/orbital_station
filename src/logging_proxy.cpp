#include "../include/logging_proxy.h"
#include "../include/log_formatters.h"
#include "../include/loggers.h"
#include <algorithm>
#include <cctype>
#include <exception>
#include <iostream>
#include <sstream>
#include <utility>

namespace {

std::string toLowerCopy(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](const unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

void trimRight(std::string& value) {
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' || value.back() == '\r')) {
        value.pop_back();
    }
}

}

LoggingProxy::LoggingProxy(std::unique_ptr<ILogger> logger,
                           std::unique_ptr<ILogFormatter> formatter)
    : currentLogger_(logger ? std::move(logger) : std::make_unique<NullLogger>()),
      formatter_(formatter ? std::move(formatter) : std::make_unique<TextFormatter>()) {
    currentLogger_->setFormatter(nullptr);
}

void LoggingProxy::log(const LogEvent& event) {
    if (!currentLogger_) {
        return;
    }

    const std::string formatted = formatter_ ? formatter_->format(event) : event.message;
    const LogEvent preparedEvent(event.timestamp, event.level, event.source, formatted);

    try {
        currentLogger_->log(preparedEvent);
    } catch (const std::exception& ex) {
        std::cerr << "Ошибка записи лога: " << ex.what() << '\n';
    }
}

void LoggingProxy::setLogger(std::unique_ptr<ILogger> logger) {
    if (!logger) {
        return;
    }
    logger->setFormatter(nullptr);
    currentLogger_ = std::move(logger);
}

void LoggingProxy::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter) {
        return;
    }
    formatter_ = std::move(formatter);
}

bool LoggingProxy::setLoggerFromString(const std::string& type) {
    std::istringstream iss(type);
    std::string mode;
    if (!(iss >> mode)) {
        return false;
    }

    mode = toLowerCopy(mode);

    if (mode == "console") {
        std::string extra;
        if (iss >> extra) {
            return false;
        }
        setLogger(std::make_unique<ConsoleLogger>());
        return true;
    }

    if (mode == "null") {
        std::string extra;
        if (iss >> extra) {
            return false;
        }
        setLogger(std::make_unique<NullLogger>());
        return true;
    }

    if (mode == "file") {
        iss >> std::ws;
        std::string filename;
        std::getline(iss, filename);
        trimRight(filename);

        if (filename.empty()) {
            filename = "station.log";
        }

        try {
            auto fileLogger = std::make_unique<FileLogger>(filename);
            setLogger(std::move(fileLogger));
            return true;
        } catch (const std::exception& ex) {
            std::cerr << "Не удалось переключиться на файловый логгер: " << ex.what() << '\n';
            return false;
        }
    }

    return false;
}

bool LoggingProxy::setFormatterFromString(const std::string& type) {
    auto newFormatter = createFormatter(type);
    if (!newFormatter) {
        return false;
    }

    setFormatter(std::move(newFormatter));
    return true;
}