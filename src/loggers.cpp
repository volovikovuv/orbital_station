#include "../include/loggers.h"
#include <iostream>
#include <stdexcept>
#include <utility>

void NullLogger::log(const LogEvent&) {}

void NullLogger::setFormatter(std::unique_ptr<ILogFormatter>) {}

ConsoleLogger::ConsoleLogger(std::unique_ptr<ILogFormatter> formatter)
    : formatter_(std::move(formatter)) {}

void ConsoleLogger::log(const LogEvent& event) {
    const std::string output = formatter_ ? formatter_->format(event) : event.message;
    std::cout << output << '\n';
}

void ConsoleLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    formatter_ = std::move(formatter);
}

FileLogger::FileLogger(const std::string& filename, std::unique_ptr<ILogFormatter> formatter)
    : file_(filename, std::ios::app), formatter_(std::move(formatter)) {
    if (!file_.is_open()) {
        throw std::runtime_error("FileLogger: не удалось открыть файл '" + filename + "' для записи.");
    }
}

void FileLogger::log(const LogEvent& event) {
    if (!file_.is_open()) {
        throw std::runtime_error("FileLogger: попытка записи в закрытый файл.");
    }

    const std::string output = formatter_ ? formatter_->format(event) : event.message;
    file_ << output << '\n';
    file_.flush();

    if (!file_.good()) {
        throw std::runtime_error("FileLogger: ошибка записи в файл.");
    }
}

void FileLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    formatter_ = std::move(formatter);
}