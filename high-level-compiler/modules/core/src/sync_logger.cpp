#include "core/sync_logger.hpp"

namespace core::logger {

LoggerSync::LoggerSync(LogLevel min_level, std::ostream& out)
    : m_min_level{min_level}
    , m_out{out}
{}

void LoggerSync::log_impl(LogLevel level, std::string msg) {
    auto decor = get_decorator(level);
    auto timestamp = std::chrono::system_clock::now();
    auto local_time = std::chrono::zoned_time{std::chrono::current_zone(), timestamp};
    auto time_str = std::format("{:%Y-%m-%d %H:%M:%S}", local_time);
    std::println(m_out, "{}[{}][{}] {}\033[0m", decor.color, decor.tag, time_str, msg);
}

bool LoggerSync::log_level(LogLevel level) {
    return level > m_min_level;
}

LogDecorators LoggerSync::get_decorator(LogLevel lvl) {
    switch (lvl) {
        case (LogLevel::TRACE):
            return {.color = "\033[90m", .tag = "TRACE"};
        case (LogLevel::DEBUG):
            return {.color = "\033[0;36m", .tag = "DEBUG"};
        case (LogLevel::INFO):
            return {.color = "", .tag = "INFO"};
        case (LogLevel::WARNING):
            return {.color = "\033[1;33m", .tag = "WARNING"};
        case (LogLevel::ERROR):
            return {.color = "\033[1;31m", .tag = "ERROR"};
        case (LogLevel::CRITICAL):
            return {.color = "\033[1;31m", .tag = "CRITICAL"};
    }
    return {.color = "", .tag = "UNDEFINED"};
}

} // namespace core::logger
