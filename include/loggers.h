#pragma once
#include "i_logger.h"
#include <fstream>
#include <memory>
#include <string>

class NullLogger : public ILogger {
public:
    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
};

class ConsoleLogger : public ILogger {
private:
    std::unique_ptr<ILogFormatter> formatter_;

public:
    explicit ConsoleLogger(std::unique_ptr<ILogFormatter> formatter = nullptr);

    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
};

class FileLogger : public ILogger {
private:
    std::ofstream file_;
    std::unique_ptr<ILogFormatter> formatter_;

public:
    explicit FileLogger(const std::string& filename,
                        std::unique_ptr<ILogFormatter> formatter = nullptr);
    ~FileLogger() override = default;

    FileLogger(const FileLogger&) = delete;
    FileLogger& operator=(const FileLogger&) = delete;

    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
};