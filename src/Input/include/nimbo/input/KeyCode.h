#pragma once

#include <cstdint>
#include <string_view>

namespace nimbo::input {

/// Códigos padronizados e agnósticos de teclas de teclado físico.
enum class KeyCode : std::uint16_t {
    Unknown = 0,

    // Letras
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,

    // Dígitos numéricos
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,

    // Teclas de controle e navegação
    Escape, Space, Return, Tab, Backspace, Delete,
    LeftShift, RightShift, LeftCtrl, RightCtrl, LeftAlt, RightAlt,
    Up, Down, Left, Right,

    // Teclas de função
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12
};

/// Botões padronizados de mouse.
enum class MouseButton : std::uint8_t {
    None = 0,
    Left = 1,
    Right = 2,
    Middle = 3,
    Button4 = 4,
    Button5 = 5
};

/// Eixos de movimento analógico do mouse.
enum class MouseAxis : std::uint8_t {
    None = 0,
    X = 1,
    Y = 2,
    Wheel = 3
};

/// Converte um KeyCode para representação textual legível.
std::string_view keyCodeToString(KeyCode code) noexcept;

/// Converte um nome textual para o KeyCode correspondente.
KeyCode stringToKeyCode(std::string_view name) noexcept;

/// Converte um MouseButton para representação textual legível.
std::string_view mouseButtonToString(MouseButton button) noexcept;

/// Converte um nome textual para o MouseButton correspondente.
MouseButton stringToMouseButton(std::string_view name) noexcept;

/// Mapeia um código numérico bruto (ex: ASCII ou virtual key) para KeyCode agnóstico.
KeyCode rawKeyToKeyCode(int rawKey) noexcept;

} // namespace nimbo::input
