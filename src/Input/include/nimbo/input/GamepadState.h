#pragma once

#include "nimbo/input/Gamepad.h"

#include <array>
#include <cstddef>
#include <string>

namespace nimbo::input {

/// Estado instantâneo de um controle de jogo (Gamepad), contendo botões e eixos analógicos.
struct GamepadState {
    int id{-1};
    bool connected{false};
    std::string name{};

    static constexpr std::size_t kMaxButtons = 32;

    std::array<bool, kMaxButtons> buttonDown{};
    std::array<bool, kMaxButtons> buttonPressed{};
    std::array<bool, kMaxButtons> buttonReleased{};

    // Eixos analógicos filtrados (com deadzone aplicada)
    float leftStickX{0.0F};     ///< -1.0F a +1.0F
    float leftStickY{0.0F};     ///< -1.0F a +1.0F
    float rightStickX{0.0F};    ///< -1.0F a +1.0F
    float rightStickY{0.0F};    ///< -1.0F a +1.0F
    float leftTrigger{0.0F};    ///< 0.0F a +1.0F
    float rightTrigger{0.0F};   ///< 0.0F a +1.0F

    bool isButtonDown(GamepadButton button) const noexcept {
        const auto idx = static_cast<std::size_t>(button);
        return idx < kMaxButtons && buttonDown[idx];
    }

    bool isButtonPressed(GamepadButton button) const noexcept {
        const auto idx = static_cast<std::size_t>(button);
        return idx < kMaxButtons && buttonPressed[idx];
    }

    bool isButtonReleased(GamepadButton button) const noexcept {
        const auto idx = static_cast<std::size_t>(button);
        return idx < kMaxButtons && buttonReleased[idx];
    }

    float getAxis(GamepadAxis axis) const noexcept {
        switch (axis) {
            case GamepadAxis::LeftX: return leftStickX;
            case GamepadAxis::LeftY: return leftStickY;
            case GamepadAxis::RightX: return rightStickX;
            case GamepadAxis::RightY: return rightStickY;
            case GamepadAxis::LeftTrigger: return leftTrigger;
            case GamepadAxis::RightTrigger: return rightTrigger;
            case GamepadAxis::None:
            default:
                return 0.0F;
        }
    }
};

} // namespace nimbo::input
