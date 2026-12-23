#pragma once

#include "nimbo/physics/Physics.h"

#include <cstdint>

namespace nimbo::renderer {

/// Cor RGBA normalizada; alfa é preservado por operações de multiplicação.
struct Color {
    float r{1.0F};
    float g{1.0F};
    float b{1.0F};
    float a{1.0F};

    /// Retorna branco opaco.
    static constexpr Color white() noexcept { return {1.0F, 1.0F, 1.0F, 1.0F}; }
    /// Retorna preto opaco.
    static constexpr Color black() noexcept { return {0.0F, 0.0F, 0.0F, 1.0F}; }

    /// Multiplica RGB sem alterar alfa.
    constexpr Color operator*(float s) const noexcept {
        return Color{r * s, g * s, b * s, a};
    }
};

/// Códigos de teclas portáveis usados pelo contrato de entrada.
namespace Key {
    inline constexpr int Escape = 27;
    inline constexpr int Space = ' ';
    inline constexpr int F1 = 1001;
    inline constexpr int F2 = 1002;
    inline constexpr int F3 = 1003;
    inline constexpr int F4 = 1004;
    inline constexpr int F5 = 1005;
    inline constexpr int F6 = 1006;
    inline constexpr int LeftCtrl = 1010;
    inline constexpr int RightCtrl = 1011;
    inline constexpr int LeftAlt = 1012;
    inline constexpr int RightAlt = 1013;
    inline constexpr int Alt = 1014;
    inline constexpr int LeftShift = 1015;
    inline constexpr int RightShift = 1016;
}

/// Evento de teclado com repetição e modificadores.
struct KeyEvent {
    int key{0};
    bool repeat{false};
    bool alt{false};
    bool shift{false};
    bool ctrl{false};
};

/// Delta relativo do mouse desde o último evento.
struct MouseMoveEvent {
    int deltaX{0};
    int deltaY{0};
};

/// Botões de mouse suportados pelo contrato.
enum class MouseButton : std::uint8_t {
    Left = 1,
    Right = 2,
    Middle = 3
};

/// Evento de pressionamento ou liberação de botão do mouse.
struct MouseButtonEvent {
    MouseButton button{MouseButton::Left};
};

} // namespace nimbo::renderer
