/** @file
 * @brief Identificação da plataforma em tempo de compilação. */
#pragma once

#include <string_view>

namespace nimbo::platform {

/// Retorna o nome da plataforma detectada em tempo de compilação.
constexpr std::string_view currentPlatformName() {
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#elif defined(__linux__)
    return "Linux";
#else
    return "Unknown";
#endif
}

} // namespace nimbo::platform
