/** @file
 * @brief Implementação e fábrica padrão do contrato de gamepad. */
#include "nimbo/input/Gamepad.h"

namespace nimbo::input {

std::string_view gamepadButtonToString(GamepadButton button) noexcept {
    switch (button) {
        case GamepadButton::A: return "A";
        case GamepadButton::B: return "B";
        case GamepadButton::X: return "X";
        case GamepadButton::Y: return "Y";
        case GamepadButton::LeftBumper: return "LeftBumper";
        case GamepadButton::RightBumper: return "RightBumper";
        case GamepadButton::LeftTrigger: return "LeftTrigger";
        case GamepadButton::RightTrigger: return "RightTrigger";
        case GamepadButton::LeftThumb: return "LeftThumb";
        case GamepadButton::RightThumb: return "RightThumb";
        case GamepadButton::DpadUp: return "DpadUp";
        case GamepadButton::DpadDown: return "DpadDown";
        case GamepadButton::DpadLeft: return "DpadLeft";
        case GamepadButton::DpadRight: return "DpadRight";
        case GamepadButton::Start: return "Start";
        case GamepadButton::Back: return "Back";
        case GamepadButton::Guide: return "Guide";
        case GamepadButton::Unknown:
        default:
            return "Unknown";
    }
}

GamepadButton stringToGamepadButton(std::string_view name) noexcept {
    if (name == "A" || name == "Cross") return GamepadButton::A;
    if (name == "B" || name == "Circle") return GamepadButton::B;
    if (name == "X" || name == "Square") return GamepadButton::X;
    if (name == "Y" || name == "Triangle") return GamepadButton::Y;
    if (name == "LeftBumper" || name == "LB" || name == "L1") return GamepadButton::LeftBumper;
    if (name == "RightBumper" || name == "RB" || name == "R1") return GamepadButton::RightBumper;
    if (name == "LeftTrigger" || name == "LT" || name == "L2") return GamepadButton::LeftTrigger;
    if (name == "RightTrigger" || name == "RT" || name == "R2") return GamepadButton::RightTrigger;
    if (name == "LeftThumb" || name == "L3") return GamepadButton::LeftThumb;
    if (name == "RightThumb" || name == "R3") return GamepadButton::RightThumb;
    if (name == "DpadUp") return GamepadButton::DpadUp;
    if (name == "DpadDown") return GamepadButton::DpadDown;
    if (name == "DpadLeft") return GamepadButton::DpadLeft;
    if (name == "DpadRight") return GamepadButton::DpadRight;
    if (name == "Start" || name == "Options" || name == "Menu") return GamepadButton::Start;
    if (name == "Back" || name == "Select" || name == "Share" || name == "View") return GamepadButton::Back;
    if (name == "Guide" || name == "Home" || name == "PS") return GamepadButton::Guide;
    return GamepadButton::Unknown;
}

std::string_view gamepadAxisToString(GamepadAxis axis) noexcept {
    switch (axis) {
        case GamepadAxis::LeftX: return "LeftX";
        case GamepadAxis::LeftY: return "LeftY";
        case GamepadAxis::RightX: return "RightX";
        case GamepadAxis::RightY: return "RightY";
        case GamepadAxis::LeftTrigger: return "LeftTrigger";
        case GamepadAxis::RightTrigger: return "RightTrigger";
        case GamepadAxis::None:
        default:
            return "None";
    }
}

GamepadAxis stringToGamepadAxis(std::string_view name) noexcept {
    if (name == "LeftX") return GamepadAxis::LeftX;
    if (name == "LeftY") return GamepadAxis::LeftY;
    if (name == "RightX") return GamepadAxis::RightX;
    if (name == "RightY") return GamepadAxis::RightY;
    if (name == "LeftTrigger" || name == "LT" || name == "L2") return GamepadAxis::LeftTrigger;
    if (name == "RightTrigger" || name == "RT" || name == "R2") return GamepadAxis::RightTrigger;
    return GamepadAxis::None;
}

} // namespace nimbo::input
