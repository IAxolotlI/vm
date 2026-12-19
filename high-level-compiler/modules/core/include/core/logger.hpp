#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <string>
#include <thread>
#include <vector>

namespace core::logger {

enum class LogLevel {
    TRACE,
    DEBUG,
    INFO,
    WARNING,
    ERROR,
    CRITICAL,
};

struct LogConfig {
    LogLevel min_level;
    std::size_t queue_size;
    bool colored_output;
};

struct LogDecorators {
    std::string color;
    std::string tag;
};

class ILogger {
protected:
    virtual bool log_level(LogLevel level) = 0;
    virtual void log_impl(LogLevel level, std::string msg) = 0;
public:
    virtual ~ILogger() = default;
    template <class... Args> 
    void log(LogLevel level, std::format_string<Args...> f, Args&&... a) {
        if (!log_level(level)) return;
        log_impl(level, std::format(f, a...));
    }
    template <class... Args> 
    void trace(std::format_string<Args...> f, Args&&... a) { 
        log(LogLevel::TRACE, f, std::forward<Args>(a)...); 
    }
    template <class... Args> 
    void debug(std::format_string<Args...> f, Args&&... a) { 
        log(LogLevel::DEBUG, f, std::forward<Args>(a)...); 
    }
    template <class... Args> 
    void info(std::format_string<Args...> f, Args&&... a) { 
        log(LogLevel::INFO, f, std::forward<Args>(a)...); 
    }
    template <class... Args> 
    void error(std::format_string<Args...> f, Args&&... a) { 
        log(LogLevel::ERROR, f, std::forward<Args>(a)...); 
    }
    template <class... Args> 
    void critical(std::format_string<Args...> f, Args&&... a) { 
        log(LogLevel::CRITICAL, f, std::forward<Args>(a)...); 
    }
    template <class... Args> 
    void warning(std::format_string<Args...> f, Args&&... a) { 
        log(LogLevel::WARNING, f, std::forward<Args>(a)...); 
    }
};

class Logger {
public:
    static Logger& get_instance();

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    Logger(Logger&&) = delete;
    Logger& operator=(Logger&&) = delete;

    void log(LogLevel level, const std::string& msg);
    void init(const LogConfig& cfg);
    void shutdown();

    LogLevel get_min_lvl() const {return m_config.min_level;}

private:
    struct LogEntry {
        std::string msg;
        LogLevel level;
        std::chrono::system_clock::time_point timestamp;
    };

    Logger() = default;
    ~Logger() = default;

    std::vector<LogEntry> m_queue;
    std::condition_variable m_cond;
    std::atomic<bool> m_shutdown;
    std::atomic<bool> m_flushed;
    std::thread m_worker;
    LogConfig m_config;
    std::mutex m_mutex;

    void run();
    void write(const LogEntry& entry);
    LogDecorators get_decorator(LogLevel lvl);
};

};  // namespace core::logger

#define _CL_LOG_LEVEL_TEST(lvl, ...) \
    do { \
        if (lvl >= core::logger::Logger::get_instance().get_min_lvl()) { \
            core::logger::Logger::get_instance().log(lvl,std::format(__VA_ARGS__));\
        }\
    } while(false)

#define LOG_TRACE(...) _CL_LOG_LEVEL_TEST(core::logger::LogLevel::TRACE, __VA_ARGS__)
#define LOG_DEBUG(...) _CL_LOG_LEVEL_TEST(core::logger::LogLevel::DEBUG, __VA_ARGS__)
#define LOG_INFO(...) _CL_LOG_LEVEL_TEST(core::logger::LogLevel::INFO, __VA_ARGS__)
#define LOG_WARNING(...) _CL_LOG_LEVEL_TEST(core::logger::LogLevel::WARNING, __VA_ARGS__)
#define LOG_ERROR(...) _CL_LOG_LEVEL_TEST(core::logger::LogLevel::ERROR, __VA_ARGS__)
#define LOG_CRITICAL(...) _CL_LOG_LEVEL_TEST(core::logger::LogLevel::CRITICAL, __VA_ARGS__)
