#pragma once

#include "core/types.h"
#include <string>
#include <fstream>
#include <mutex>
#include <filesystem>

namespace jester {

class LogManager {
public:
    explicit LogManager(const std::string& log_file, LogLevel level = LogLevel::INFO);
    ~LogManager();

    // Prevent copying
    LogManager(const LogManager&) = delete;
    LogManager& operator=(const LogManager&) = delete;

    void Log(LogLevel level, const std::string& message);
    void SetLevel(LogLevel level);
    void Flush();
    
    // Convenience methods
    void Trace(const std::string& msg) { Log(LogLevel::TRACE, msg); }
    void Debug(const std::string& msg) { Log(LogLevel::DEBUG, msg); }
    void Info(const std::string& msg) { Log(LogLevel::INFO, msg); }
    void Warning(const std::string& msg) { Log(LogLevel::WARNING, msg); }
    void Error(const std::string& msg) { Log(LogLevel::ERROR_LEVEL, msg); }
    void Fatal(const std::string& msg) { Log(LogLevel::FATAL, msg); }
    
private:
    void WriteLog(LogLevel level, const std::string& message);
    std::string GetTimestamp() const;
    
    std::ofstream log_file_;
    LogLevel min_level_;
    std::mutex mutex_;
};

} // namespace jester
