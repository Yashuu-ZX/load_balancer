#pragma once

#include <string>
#include <fstream>
#include <mutex>
#include <sstream>
#include <iostream>
#include <chrono>
#include <iomanip>

namespace gateway {

enum class LogLevel {
    DEBUG,
    INFO,
    WARN,
    ERR,
    FATAL
};

/**
 * Simple thread-safe logger
 */
class Logger {
public:
    static Logger& getInstance();
    
    void init(const std::string& log_file, LogLevel level = LogLevel::INFO);
    void setLevel(LogLevel level);
    
    void debug(const std::string& message);
    void info(const std::string& message);
    void warn(const std::string& message);
    void error(const std::string& message);
    
private:
    Logger() = default;
    ~Logger();
    
    void log(LogLevel level, const std::string& message);
    std::string getTimestamp() const;
    std::string levelToString(LogLevel level) const;
    
    LogLevel level_ = LogLevel::INFO;
    std::ofstream file_;
    std::mutex mutex_;
};

// Convenience macros
#define LOG_DEBUG(msg) gateway::Logger::getInstance().debug(msg)
#define LOG_INFO(msg) gateway::Logger::getInstance().info(msg)
#define LOG_WARN(msg) gateway::Logger::getInstance().warn(msg)
#define LOG_ERROR(msg) gateway::Logger::getInstance().error(msg)

} // namespace gateway
