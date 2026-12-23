/** @file
 * @brief Implementação do logger e da captura de falhas da plataforma. */
#include "nimbo/core/Logger.h"

#include <iostream>
#include <mutex>

namespace nimbo::core {
namespace {

std::mutex logMutex;

void log(std::ostream& stream, std::string_view level, std::string_view message) {
    const std::lock_guard lock(logMutex);
    stream << '[' << level << "] " << message << '\n' << std::flush;
}

} // namespace

void logInfo(std::string_view message) {
    log(std::cout, "INFO", message);
}

void logWarning(std::string_view message) {
    log(std::cout, "WARNING", message);
}

void logError(std::string_view message) {
    log(std::cerr, "ERROR", message);
}


} // namespace nimbo::core
