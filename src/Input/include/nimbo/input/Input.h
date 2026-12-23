#pragma once

#include <cstdint>
#include <string_view>

namespace nimbo::input {

/// Ações semânticas independentes de teclas físicas ou dispositivos.
enum class Action : std::uint8_t {
    MoveForward,
    MoveBackward,
    MoveLeft,
    MoveRight,
    Jump,
    Fire,
    Use
};

/// Contrato de consulta de ações e eixos normalizados.
class IInput {
public:
    virtual ~IInput() = default;
    /// Indica se a ação está pressionada no quadro atual.
    virtual bool isPressed(Action action) const = 0;
    /// Retorna o valor de um eixo nomeado.
    virtual float axis(std::string_view name) const = 0;
};

} // namespace nimbo::input
