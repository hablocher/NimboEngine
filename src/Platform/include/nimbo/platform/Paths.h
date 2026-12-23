#pragma once

#include <filesystem>

namespace nimbo::platform {

/// Contrato para localizar diretórios do executável e dados do usuário sem APIs de SO no gameplay.
class IPaths {
public:
    virtual ~IPaths() = default;
    /// Retorna o diretório do executável atual.
    virtual std::filesystem::path executableDirectory() const = 0;
    /// Retorna o diretório de dados persistentes do usuário.
    virtual std::filesystem::path userDataDirectory() const = 0;
};

} // namespace nimbo::platform
