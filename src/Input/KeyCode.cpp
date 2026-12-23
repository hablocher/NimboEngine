/** @file
 * @brief Normalização e conversão de códigos de teclas entre backends. */
#include "nimbo/input/KeyCode.h"

#include <cctype>

namespace nimbo::input {

std::string_view keyCodeToString(KeyCode code) noexcept {
    switch (code) {
        case KeyCode::A: return "A";
        case KeyCode::B: return "B";
        case KeyCode::C: return "C";
        case KeyCode::D: return "D";
        case KeyCode::E: return "E";
        case KeyCode::F: return "F";
        case KeyCode::G: return "G";
        case KeyCode::H: return "H";
        case KeyCode::I: return "I";
        case KeyCode::J: return "J";
        case KeyCode::K: return "K";
        case KeyCode::L: return "L";
        case KeyCode::M: return "M";
        case KeyCode::N: return "N";
        case KeyCode::O: return "O";
        case KeyCode::P: return "P";
        case KeyCode::Q: return "Q";
        case KeyCode::R: return "R";
        case KeyCode::S: return "S";
        case KeyCode::T: return "T";
        case KeyCode::U: return "U";
        case KeyCode::V: return "V";
        case KeyCode::W: return "W";
        case KeyCode::X: return "X";
        case KeyCode::Y: return "Y";
        case KeyCode::Z: return "Z";
        case KeyCode::Num0: return "0";
        case KeyCode::Num1: return "1";
        case KeyCode::Num2: return "2";
        case KeyCode::Num3: return "3";
        case KeyCode::Num4: return "4";
        case KeyCode::Num5: return "5";
        case KeyCode::Num6: return "6";
        case KeyCode::Num7: return "7";
        case KeyCode::Num8: return "8";
        case KeyCode::Num9: return "9";
        case KeyCode::Escape: return "Escape";
        case KeyCode::Space: return "Space";
        case KeyCode::Return: return "Return";
        case KeyCode::Tab: return "Tab";
        case KeyCode::Backspace: return "Backspace";
        case KeyCode::Delete: return "Delete";
        case KeyCode::LeftShift: return "LeftShift";
        case KeyCode::RightShift: return "RightShift";
        case KeyCode::LeftCtrl: return "LeftCtrl";
        case KeyCode::RightCtrl: return "RightCtrl";
        case KeyCode::LeftAlt: return "LeftAlt";
        case KeyCode::RightAlt: return "RightAlt";
        case KeyCode::Up: return "Up";
        case KeyCode::Down: return "Down";
        case KeyCode::Left: return "Left";
        case KeyCode::Right: return "Right";
        case KeyCode::F1: return "F1";
        case KeyCode::F2: return "F2";
        case KeyCode::F3: return "F3";
        case KeyCode::F4: return "F4";
        case KeyCode::F5: return "F5";
        case KeyCode::F6: return "F6";
        case KeyCode::F7: return "F7";
        case KeyCode::F8: return "F8";
        case KeyCode::F9: return "F9";
        case KeyCode::F10: return "F10";
        case KeyCode::F11: return "F11";
        case KeyCode::F12: return "F12";
        default: return "Unknown";
    }
}

KeyCode stringToKeyCode(std::string_view name) noexcept {
    if (name.empty()) return KeyCode::Unknown;
    if (name.size() == 1) {
        const char c = static_cast<char>(std::toupper(name[0]));
        if (c >= 'A' && c <= 'Z') {
            return static_cast<KeyCode>(static_cast<int>(KeyCode::A) + (c - 'A'));
        }
        if (c >= '0' && c <= '9') {
            return static_cast<KeyCode>(static_cast<int>(KeyCode::Num0) + (c - '0'));
        }
    }
    if (name == "Escape" || name == "ESC") return KeyCode::Escape;
    if (name == "Space" || name == "SPACE") return KeyCode::Space;
    if (name == "Return" || name == "ENTER") return KeyCode::Return;
    if (name == "Tab") return KeyCode::Tab;
    if (name == "Backspace") return KeyCode::Backspace;
    if (name == "Delete") return KeyCode::Delete;
    if (name == "LeftShift" || name == "Shift") return KeyCode::LeftShift;
    if (name == "RightShift") return KeyCode::RightShift;
    if (name == "LeftCtrl" || name == "Ctrl") return KeyCode::LeftCtrl;
    if (name == "RightCtrl") return KeyCode::RightCtrl;
    if (name == "LeftAlt" || name == "Alt") return KeyCode::LeftAlt;
    if (name == "RightAlt") return KeyCode::RightAlt;
    if (name == "Up") return KeyCode::Up;
    if (name == "Down") return KeyCode::Down;
    if (name == "Left") return KeyCode::Left;
    if (name == "Right") return KeyCode::Right;
    if (name == "F1") return KeyCode::F1;
    if (name == "F2") return KeyCode::F2;
    if (name == "F3") return KeyCode::F3;
    if (name == "F4") return KeyCode::F4;
    if (name == "F5") return KeyCode::F5;
    if (name == "F6") return KeyCode::F6;
    if (name == "F7") return KeyCode::F7;
    if (name == "F8") return KeyCode::F8;
    if (name == "F9") return KeyCode::F9;
    if (name == "F10") return KeyCode::F10;
    if (name == "F11") return KeyCode::F11;
    if (name == "F12") return KeyCode::F12;
    return KeyCode::Unknown;
}

KeyCode rawKeyToKeyCode(int rawKey) noexcept {
    if (rawKey == 27) return KeyCode::Escape;
    if (rawKey == ' ') return KeyCode::Space;
    if (rawKey == '\r' || rawKey == '\n') return KeyCode::Return;
    if (rawKey == '\t') return KeyCode::Tab;
    if (rawKey == 1001) return KeyCode::F1;
    if (rawKey == 1002) return KeyCode::F2;
    if (rawKey == 1003) return KeyCode::F3;
    if (rawKey == 1004) return KeyCode::F4;
    if (rawKey == 1005) return KeyCode::F5;
    if (rawKey == 1006) return KeyCode::F6;
    if (rawKey == 1010) return KeyCode::LeftCtrl;
    if (rawKey == 1011) return KeyCode::RightCtrl;
    if (rawKey == 1012) return KeyCode::LeftAlt;
    if (rawKey == 1013) return KeyCode::RightAlt;
    if (rawKey == 1015 || rawKey == 1073742049) return KeyCode::LeftShift;
    if (rawKey == 1016 || rawKey == 1073742053) return KeyCode::RightShift;

    if (rawKey >= 'a' && rawKey <= 'z') {
        return static_cast<KeyCode>(static_cast<int>(KeyCode::A) + (rawKey - 'a'));
    }
    if (rawKey >= 'A' && rawKey <= 'Z') {
        return static_cast<KeyCode>(static_cast<int>(KeyCode::A) + (rawKey - 'A'));
    }
    if (rawKey >= '0' && rawKey <= '9') {
        return static_cast<KeyCode>(static_cast<int>(KeyCode::Num0) + (rawKey - '0'));
    }

    return KeyCode::Unknown;
}

std::string_view mouseButtonToString(MouseButton button) noexcept {
    switch (button) {
        case MouseButton::Left: return "Left";
        case MouseButton::Right: return "Right";
        case MouseButton::Middle: return "Middle";
        case MouseButton::Button4: return "Button4";
        case MouseButton::Button5: return "Button5";
        default: return "None";
    }
}

MouseButton stringToMouseButton(std::string_view name) noexcept {
    if (name == "Left" || name == "LEFT" || name == "mouse1") return MouseButton::Left;
    if (name == "Right" || name == "RIGHT" || name == "mouse2") return MouseButton::Right;
    if (name == "Middle" || name == "MIDDLE" || name == "mouse3") return MouseButton::Middle;
    if (name == "Button4" || name == "mouse4") return MouseButton::Button4;
    if (name == "Button5" || name == "mouse5") return MouseButton::Button5;
    return MouseButton::None;
}

} // namespace nimbo::input
