#include "logger.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

Logger::Logger(std::string log_file_path)
    : log_file_path_(std::move(log_file_path)) {
    std::filesystem::path p(log_file_path_);
    std::error_code ec;
    std::filesystem::create_directories(p.parent_path(), ec);
}

void Logger::info(const std::string& message) {
    write("INFO", message);
}

void Logger::warn(const std::string& message) {
    write("WARN", message);
}

void Logger::error(const std::string& message) {
    write("ERROR", message);
}

void Logger::write(const std::string& level, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ofstream out(log_file_path_, std::ios::app);
    if (!out.is_open()) {
        return;
    }
    out << nowLocalTime() << " [" << level << "] " << message << "\n";
}

std::string Logger::nowLocalTime() const {
    using clock = std::chrono::system_clock;
    const auto now = clock::now();
    const std::time_t t = clock::to_time_t(now);
    std::tm local_tm {};
#ifdef _WIN32
    localtime_s(&local_tm, &t);
#else
    localtime_r(&t, &local_tm);
#endif
    std::ostringstream oss;
    oss << std::put_time(&local_tm, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}
