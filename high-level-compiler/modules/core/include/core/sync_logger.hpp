#pragma once
#include "core/logger.hpp"
#include <iostream>
#include <string>

namespace core::logger {

class LoggerSync : public ILogger {
public:
    LoggerSync(LogLevel min_level, std::ostream& out);
private:
    virtual bool log_level(LogLevel level) override;
    virtual void log_impl(LogLevel level, std::string msg) override;
    LogDecorators get_decorator(LogLevel lvl);
    LogLevel m_min_level;
    std::ostream& m_out;
};

} // namespace core::logger
