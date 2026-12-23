/** @file
 * @brief Mapeamento de teclas e botões para ações semânticas da aplicação. */
#include "nimbo/input/InputMap.h"

#include <algorithm>

namespace nimbo::input {

InputMap InputMap::createDefaultFpsMap() {
    InputMap map;

    // Locomoção FPS padrão
    map.bindActionKey("MoveForward", KeyCode::W);
    map.bindActionKey("MoveForward", KeyCode::Up);
    map.bindActionKey("MoveBackward", KeyCode::S);
    map.bindActionKey("MoveBackward", KeyCode::Down);
    map.bindActionKey("MoveLeft", KeyCode::A);
    map.bindActionKey("MoveLeft", KeyCode::Left);
    map.bindActionKey("MoveRight", KeyCode::D);
    map.bindActionKey("MoveRight", KeyCode::Right);

    // Ações de salto e mobilidade
    map.bindActionKey("Jump", KeyCode::Space);
    map.bindActionKey("Descend", KeyCode::C);
    map.bindActionKey("Crouch", KeyCode::LeftCtrl);
    map.bindActionKey("Crouch", KeyCode::RightCtrl);
    map.bindActionKey("Crouch", KeyCode::C);
    map.bindActionKey("Sprint", KeyCode::LeftShift);
    map.bindActionKey("Sprint", KeyCode::RightShift);
    map.bindActionKey("ToggleJumpStrength", KeyCode::J);
    map.bindActionKey("ToggleFlight", KeyCode::F);
    map.bindActionKey("Teleport", KeyCode::E);

    // Combate e armas
    map.bindActionMouseButton("Fire", MouseButton::Left);
    map.bindActionKey("WeaponSlot1", KeyCode::Num1);
    map.bindActionKey("WeaponSlot2", KeyCode::Num2);

    // Sistema e interface
    map.bindActionKey("Pause", KeyCode::P);
    map.bindActionKey("Reset", KeyCode::R);
    map.bindActionKey("SpawnBot", KeyCode::B);
    map.bindActionKey("SpawnBot", KeyCode::N);
    map.bindActionKey("ToggleBodyFollow", KeyCode::T);
    map.bindActionKey("InvertMouseX", KeyCode::X);
    map.bindActionKey("ToggleMusic", KeyCode::M);
    map.bindActionGamepad("ToggleMusic", GamepadButton::DpadUp);
    map.bindActionKey("ToggleMouseCapture", KeyCode::F10);
    map.bindActionKey("ToggleHelp", KeyCode::F1);
    map.bindActionKey("ToggleGamepad", KeyCode::F8);
    map.bindActionKey("ToggleNeuralAi", KeyCode::F9);
    map.bindActionKey("QuickSave", KeyCode::F5);
    map.bindActionKey("QuickLoad", KeyCode::F6);
    map.bindActionKey("Quit", KeyCode::Escape);

    // Eixos de câmera (mouse)
    map.bindAxisMouse("LookX", MouseAxis::X, 1.0F);
    map.bindAxisMouse("LookY", MouseAxis::Y, 1.0F);

    // Eixos emulados por teclado
    map.bindAxisKeys("MoveXAxis", KeyCode::D, KeyCode::A, 1.0F);
    map.bindAxisKeys("MoveYAxis", KeyCode::W, KeyCode::S, 1.0F);

    // Gamepad - Eixos analógicos (alavancas esquerda e direita)
    map.bindAxisGamepad("MoveXAxis", GamepadAxis::LeftX, 1.0F);
    map.bindAxisGamepad("MoveYAxis", GamepadAxis::LeftY, 1.0F);
    map.bindAxisGamepad("LookX", GamepadAxis::RightX, 1.0F);
    map.bindAxisGamepad("LookY", GamepadAxis::RightY, 1.0F);

    // Gamepad - Locomoção digital via D-Pad (suporte cruzado a analógico + digital)
    map.bindActionGamepad("MoveForward", GamepadButton::DpadUp);
    map.bindActionGamepad("MoveBackward", GamepadButton::DpadDown);
    map.bindActionGamepad("MoveLeft", GamepadButton::DpadLeft);
    map.bindActionGamepad("MoveRight", GamepadButton::DpadRight);

    // Gamepad - Ações e botões (Xbox e PlayStation)
    map.bindActionGamepad("Jump", GamepadButton::A);               // Xbox A / PS Cross
    map.bindActionGamepad("Descend", GamepadButton::B);            // Xbox B / PS Circle
    map.bindActionGamepad("Crouch", GamepadButton::B);             // Xbox B / PS Circle
    map.bindActionGamepad("Teleport", GamepadButton::X);           // Xbox X / PS Square
    map.bindActionGamepad("ToggleFlight", GamepadButton::Y);       // Xbox Y / PS Triangle
    map.bindActionGamepad("Fire", GamepadButton::RightTrigger);    // RT / R2
    map.bindActionGamepad("Fire", GamepadButton::RightBumper);     // RB / R1 (também dispara para máxima acessibilidade)
    map.bindActionGamepad("WeaponSlot1", GamepadButton::LeftBumper);  // LB / L1
    map.bindActionGamepad("WeaponSlot2", GamepadButton::RightBumper); // RB / R1
    map.bindActionGamepad("ToggleJumpStrength", GamepadButton::LeftThumb); // L3
    map.bindActionGamepad("ToggleBodyFollow", GamepadButton::RightThumb);  // R3
    map.bindActionGamepad("Pause", GamepadButton::Start);          // Start / Options
    map.bindActionGamepad("ToggleHelp", GamepadButton::Back);      // Back / Share
    map.bindActionGamepad("Reset", GamepadButton::Guide);          // Botão Xbox / PS / Home para Reset

    return map;
}

void InputMap::bindActionKey(std::string_view actionName, KeyCode key) {
    if (key == KeyCode::Unknown || actionName.empty()) return;

    for (auto& binding : actionBindings_) {
        if (binding.actionName == actionName) {
            if (std::find(binding.keys.begin(), binding.keys.end(), key) == binding.keys.end()) {
                binding.keys.push_back(key);
            }
            return;
        }
    }

    ActionBinding newBinding;
    newBinding.actionName = std::string(actionName);
    newBinding.keys.push_back(key);
    actionBindings_.push_back(std::move(newBinding));
}

void InputMap::bindActionMouseButton(std::string_view actionName, MouseButton button) {
    if (button == MouseButton::None || actionName.empty()) return;

    for (auto& binding : actionBindings_) {
        if (binding.actionName == actionName) {
            if (std::find(binding.mouseButtons.begin(), binding.mouseButtons.end(), button) == binding.mouseButtons.end()) {
                binding.mouseButtons.push_back(button);
            }
            return;
        }
    }

    ActionBinding newBinding;
    newBinding.actionName = std::string(actionName);
    newBinding.mouseButtons.push_back(button);
    actionBindings_.push_back(std::move(newBinding));
}

void InputMap::bindAxisMouse(std::string_view axisName, MouseAxis axis, float scale) {
    if (axisName.empty()) return;

    for (auto& binding : axisBindings_) {
        if (binding.axisName == axisName) {
            binding.mouseAxis = axis;
            binding.mouseScale = scale;
            return;
        }
    }

    AxisBinding newBinding;
    newBinding.axisName = std::string(axisName);
    newBinding.mouseAxis = axis;
    newBinding.mouseScale = scale;
    axisBindings_.push_back(std::move(newBinding));
}

void InputMap::bindAxisKeys(std::string_view axisName, KeyCode positiveKey, KeyCode negativeKey, float scale) {
    if (axisName.empty()) return;

    for (auto& binding : axisBindings_) {
        if (binding.axisName == axisName) {
            binding.positiveKey = positiveKey;
            binding.negativeKey = negativeKey;
            binding.keyScale = scale;
            return;
        }
    }

    AxisBinding newBinding;
    newBinding.axisName = std::string(axisName);
    newBinding.positiveKey = positiveKey;
    newBinding.negativeKey = negativeKey;
    newBinding.keyScale = scale;
    axisBindings_.push_back(std::move(newBinding));
}

void InputMap::bindActionGamepad(std::string_view actionName, GamepadButton button) {
    if (button == GamepadButton::Unknown || actionName.empty()) return;

    for (auto& binding : actionBindings_) {
        if (binding.actionName == actionName) {
            if (std::find(binding.gamepadButtons.begin(), binding.gamepadButtons.end(), button) == binding.gamepadButtons.end()) {
                binding.gamepadButtons.push_back(button);
            }
            return;
        }
    }

    ActionBinding newBinding;
    newBinding.actionName = std::string(actionName);
    newBinding.gamepadButtons.push_back(button);
    actionBindings_.push_back(std::move(newBinding));
}

void InputMap::bindAxisGamepad(std::string_view axisName, GamepadAxis axis, float scale) {
    if (axisName.empty()) return;

    for (auto& binding : axisBindings_) {
        if (binding.axisName == axisName) {
            binding.gamepadAxis = axis;
            binding.gamepadScale = scale;
            return;
        }
    }

    AxisBinding newBinding;
    newBinding.axisName = std::string(axisName);
    newBinding.gamepadAxis = axis;
    newBinding.gamepadScale = scale;
    axisBindings_.push_back(std::move(newBinding));
}

void InputMap::clear() noexcept {
    actionBindings_.clear();
    axisBindings_.clear();
}

} // namespace nimbo::input
