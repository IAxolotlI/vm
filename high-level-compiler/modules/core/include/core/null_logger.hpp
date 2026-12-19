#pragma once
#include "core/logger.hpp"

namespace core::logger {

class NullLogger : public ILogger {
public:
    NullLogger();
private:
    virtual bool log_level(LogLevel level) override;
    virtual void log_impl(LogLevel level, std::string msg) override;
};

} // namespace core::logger
