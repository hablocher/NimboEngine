#pragma once

#include <cstdint>
#include <string_view>

namespace nimbo::input {

/// Identificadores agnósticos e padronizados para botões de controle de jogo (Gamepad).
/// Inclui correspondências para os padrões Xbox e PlayStation.
enum class GamepadButton : std::uint8_t {
    Unknown = 0,

    // Botões de Ação Frontais (Face Buttons)
    A = 1,          ///< Xbox A / PlayStation Cross (X) / Nintendo B
    B = 2,          ///< Xbox B / PlayStation Circle (O) / Nintendo A
    X = 3,          ///< Xbox X / PlayStation Square ([]) / Nintendo Y
    Y = 4,          ///< Xbox Y / PlayStation Triangle (/_\) / Nintendo X

    // Botões de Ombro e Gatilhos (como botões digitais)
    LeftBumper = 5,  ///< LB / L1
    RightBumper = 6, ///< RB / R1
    LeftTrigger = 7, ///< LT / L2 (pressionado além do limiar digital)
    RightTrigger = 8,///< RT / R2 (pressionado além do limiar digital)

    // Alavancas Clicáveis (Thumbsticks click)
    LeftThumb = 9,   ///< L3 / Left Stick Click
    RightThumb = 10, ///< R3 / Right Stick Click

    // D-Pad (Direcional Digital)
    DpadUp = 11,
    DpadDown = 12,
    DpadLeft = 13,
    DpadRight = 14,

    // Botões de Menu e Sistema
    Start = 15,      ///< Start / Options / Menu
    Back = 16,       ///< Back / View / Share / Select
    Guide = 17       ///< Xbox Button / PS Button / Home
};

// Aliases para layout PlayStation
inline constexpr GamepadButton GamepadCross = GamepadButton::A;
inline constexpr GamepadButton GamepadCircle = GamepadButton::B;
inline constexpr GamepadButton GamepadSquare = GamepadButton::X;
inline constexpr GamepadButton GamepadTriangle = GamepadButton::Y;
inline constexpr GamepadButton GamepadL1 = GamepadButton::LeftBumper;
inline constexpr GamepadButton GamepadR1 = GamepadButton::RightBumper;
inline constexpr GamepadButton GamepadL2Button = GamepadButton::LeftTrigger;
inline constexpr GamepadButton GamepadR2Button = GamepadButton::RightTrigger;
inline constexpr GamepadButton GamepadL3 = GamepadButton::LeftThumb;
inline constexpr GamepadButton GamepadR3 = GamepadButton::RightThumb;
inline constexpr GamepadButton GamepadOptions = GamepadButton::Start;
inline constexpr GamepadButton GamepadShare = GamepadButton::Back;

/// Identificadores agnósticos para eixos analógicos contínuos de Gamepad.
enum class GamepadAxis : std::uint8_t {
    None = 0,
    LeftX = 1,       ///< Alavanca esquerda horizontal (-1.0 esq .. +1.0 dir)
    LeftY = 2,       ///< Alavanca esquerda vertical (-1.0 baixo .. +1.0 cima)
    RightX = 3,      ///< Alavanca direita horizontal (-1.0 esq .. +1.0 dir)
    RightY = 4,      ///< Alavanca direita vertical (-1.0 baixo .. +1.0 cima)
    LeftTrigger = 5, ///< Gatilho esquerdo (0.0 solto .. 1.0 pressionado)
    RightTrigger = 6 ///< Gatilho direito (0.0 solto .. 1.0 pressionado)
};

// Aliases para layout PlayStation
inline constexpr GamepadAxis GamepadL2 = GamepadAxis::LeftTrigger;
inline constexpr GamepadAxis GamepadR2 = GamepadAxis::RightTrigger;

/// Retorna a representação textual legível de um GamepadButton.
std::string_view gamepadButtonToString(GamepadButton button) noexcept;

/// Converte um nome textual para o GamepadButton correspondente.
GamepadButton stringToGamepadButton(std::string_view name) noexcept;

/// Retorna a representação textual legível de um GamepadAxis.
std::string_view gamepadAxisToString(GamepadAxis axis) noexcept;

/// Converte um nome textual para o GamepadAxis correspondente.
GamepadAxis stringToGamepadAxis(std::string_view name) noexcept;

} // namespace nimbo::input
