#pragma once

#include <mutex>
#include <string>

class Logger {
public:
    explicit Logger(std::string log_file_path);
    void info(const std::string& message);
    void warn(const std::string& message);
    void error(const std::string& message);

private:
    void write(const std::string& level, const std::string& message);
    std::string nowLocalTime() const;

    std::string log_file_path_;
    std::mutex mutex_;
};
