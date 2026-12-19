#include "core/null_logger.hpp"

namespace core::logger {
    
NullLogger::NullLogger() {

}
bool NullLogger::log_level(LogLevel level) {
    (void)level;
    return false;
}

void NullLogger::log_impl(LogLevel level, std::string msg) {
    (void)level;
    (void)msg;
    return;
}

} // namespace core::logger
