#pragma once

#include <chrono>

namespace nimbo::core {

/// Duração de alta resolução usada pelo relógio da engine; a unidade base é o segundo.
using Duration = std::chrono::duration<double>;

/**
 * @brief Contrato de relógio para medir tempo sem depender de uma implementação de plataforma.
 * Permite substituir o relógio em testes e separar tempo de simulação de tempo de parede.
 * @see https://en.cppreference.com/w/cpp/chrono
 */
class IClock {
public:
    virtual ~IClock() = default;
    /// Retorna o tempo decorrido desde a origem definida pela implementação.
    virtual Duration elapsed() const = 0;
};

} // namespace nimbo::core
