#include "core/log_manager.h"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <thread>

namespace jester {

LogManager::LogManager(const std::string& log_file, LogLevel level)
    : min_level_(level) {
    
    // Create logs directory if it doesn't exist
    std::filesystem::path log_path(log_file);
    if (log_path.has_parent_path()) {
        std::filesystem::create_directories(log_path.parent_path());
    }
    
    log_file_.open(log_file, std::ios::app);
    if (!log_file_.is_open()) {
        throw std::runtime_error("Failed to open log file: " + log_file);
    }
    
    // Write session start marker
    log_file_ << "\n========================================\n";
    log_file_ << "Session started: " << GetTimestamp() << "\n";
    log_file_ << "========================================\n";
    log_file_.flush();
}

LogManager::~LogManager() {
    if (log_file_.is_open()) {
        log_file_ << "========================================\n";
        log_file_ << "Session ended: " << GetTimestamp() << "\n";
        log_file_ << "========================================\n\n";
        log_file_.close();
    }
}

void LogManager::Log(LogLevel level, const std::string& message) {
    if (level < min_level_) {
        return;
    }
    
    WriteLog(level, message);
}

void LogManager::SetLevel(LogLevel level) {
    std::lock_guard<std::mutex> lock(mutex_);
    min_level_ = level;
}

void LogManager::Flush() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (log_file_.is_open()) {
        log_file_.flush();
    }
}

void LogManager::WriteLog(LogLevel level, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    std::ostringstream oss;
    oss << "[" << GetTimestamp() << "] "
        << "[" << LogLevelToString(level) << "] "
        << "[Thread:" << std::this_thread::get_id() << "] "
        << message;
    
    std::string log_line = oss.str();
    
    // Write to file
    if (log_file_.is_open()) {
        log_file_ << log_line << std::endl;
    }
    
    // Also print to console for warnings and errors
    if (level >= LogLevel::WARNING) {
        std::cerr << log_line << std::endl;
    } else if (level >= LogLevel::INFO) {
        std::cout << log_line << std::endl;
    }
}

std::string LogManager::GetTimestamp() const {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()) % 1000;

    std::tm timeinfo;
#ifdef _WIN32
    localtime_s(&timeinfo, &time);
#else
    localtime_r(&time, &timeinfo);
#endif

    std::ostringstream oss;
    oss << std::put_time(&timeinfo, "%Y-%m-%d %H:%M:%S");
    oss << '.' << std::setfill('0') << std::setw(3) << ms.count();

    return oss.str();
}

} // namespace jester
