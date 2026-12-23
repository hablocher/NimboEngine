#pragma once

#include <string_view>

namespace nimbo::core {

/// Registra mensagem informativa no backend de log da plataforma.
void logInfo(std::string_view message);
/// Registra aviso recuperável.
void logWarning(std::string_view message);
/// Registra erro sem encerrar a aplicação automaticamente.
void logError(std::string_view message);

/// Instala captura de falhas não tratadas durante a vida do objeto.
class CrashDiagnostics {
public:
    /// Instala captura de exceções e sinais durante a vida do objeto.
    CrashDiagnostics();
    /// Restaura os handlers anteriores ao destruir o objeto.
    ~CrashDiagnostics();
    CrashDiagnostics(const CrashDiagnostics&) = delete;
    CrashDiagnostics& operator=(const CrashDiagnostics&) = delete;
};

} // namespace nimbo::core
