/** @file
 * @brief Consolidação de eventos de entrada e bordas de pressionamento/liberação. */
#include "nimbo/input/InputManager.h"

namespace nimbo::input {

InputManager::InputManager(InputMap inputMap)
    : inputMap_(std::move(inputMap)) {
    reset();
}

void InputManager::injectKeyDown(KeyCode key) noexcept {
    const auto idx = static_cast<std::size_t>(key);
    if (idx >= kMaxKeyCodes) return;

    if (!keyDown_[idx]) {
        keyPressed_[idx] = true;
    }
    keyDown_[idx] = true;
}

void InputManager::injectKeyUp(KeyCode key) noexcept {
    const auto idx = static_cast<std::size_t>(key);
    if (idx >= kMaxKeyCodes) return;

    if (keyDown_[idx]) {
        keyReleased_[idx] = true;
    }
    keyDown_[idx] = false;
}

void InputManager::injectMouseButton(MouseButton button, bool pressed) noexcept {
    const auto idx = static_cast<std::size_t>(button);
    if (idx >= kMaxMouseButtons) return;

    if (pressed) {
        if (!mouseDown_[idx]) {
            mousePressed_[idx] = true;
        }
        mouseDown_[idx] = true;
    } else {
        if (mouseDown_[idx]) {
            mouseReleased_[idx] = true;
        }
        mouseDown_[idx] = false;
    }
}

void InputManager::injectMouseMove(int deltaX, int deltaY) noexcept {
    mouseDeltaX_ += deltaX;
    mouseDeltaY_ += deltaY;
}

void InputManager::injectGamepadState(GamepadState state) {
    for (auto& gp : gamepads_) {
        if (gp.id == state.id) {
            gp = std::move(state);
            return;
        }
    }
    gamepads_.push_back(std::move(state));
}

void InputManager::setGamepadBackend(std::unique_ptr<IGamepadBackend> backend) noexcept {
    gamepadBackend_ = std::move(backend);
}

void InputManager::pollGamepads() {
    if (gamepadBackend_) {
        gamepadBackend_->poll(gamepads_);
    }
}

bool InputManager::hasGamepadConnected() const noexcept {
    for (const auto& gp : gamepads_) {
        if (gp.connected) return true;
    }
    return false;
}

const GamepadState* InputManager::primaryGamepad() const noexcept {
    for (const auto& gp : gamepads_) {
        if (gp.connected) return &gp;
    }
    return nullptr;
}

bool InputManager::isGamepadButtonDown(GamepadButton button, int gamepadIndex) const noexcept {
    if (gamepadIndex >= 0 && static_cast<std::size_t>(gamepadIndex) < gamepads_.size()) {
        return gamepads_[gamepadIndex].isButtonDown(button);
    }
    return false;
}

bool InputManager::isGamepadButtonPressed(GamepadButton button, int gamepadIndex) const noexcept {
    if (gamepadIndex >= 0 && static_cast<std::size_t>(gamepadIndex) < gamepads_.size()) {
        return gamepads_[gamepadIndex].isButtonPressed(button);
    }
    return false;
}

bool InputManager::isGamepadButtonReleased(GamepadButton button, int gamepadIndex) const noexcept {
    if (gamepadIndex >= 0 && static_cast<std::size_t>(gamepadIndex) < gamepads_.size()) {
        return gamepads_[gamepadIndex].isButtonReleased(button);
    }
    return false;
}

float InputManager::getGamepadAxis(GamepadAxis axis, int gamepadIndex) const noexcept {
    if (gamepadIndex >= 0 && static_cast<std::size_t>(gamepadIndex) < gamepads_.size()) {
        return gamepads_[gamepadIndex].getAxis(axis);
    }
    return 0.0F;
}

bool InputManager::setGamepadRumble(float lowFreq, float highFreq, std::uint32_t durationMs, int gamepadIndex) {
    if (gamepadBackend_) {
        return gamepadBackend_->setRumble(gamepadIndex, lowFreq, highFreq, durationMs);
    }
    return false;
}

void InputManager::stopAllRumble() noexcept {
    if (gamepadBackend_) {
        gamepadBackend_->setRumble(-1, 0.0F, 0.0F, 0);
    }
}

void InputManager::endFrame() noexcept {
    keyPressed_.fill(false);
    keyReleased_.fill(false);
    mousePressed_.fill(false);
    mouseReleased_.fill(false);
    mouseDeltaX_ = 0;
    mouseDeltaY_ = 0;

    for (auto& gp : gamepads_) {
        gp.buttonPressed.fill(false);
        gp.buttonReleased.fill(false);
    }
}

void InputManager::clearGamepads() noexcept {
    stopAllRumble();
    gamepads_.clear();
}

void InputManager::reset() noexcept {
    stopAllRumble();
    keyDown_.fill(false);
    keyPressed_.fill(false);
    keyReleased_.fill(false);
    mouseDown_.fill(false);
    mousePressed_.fill(false);
    mouseReleased_.fill(false);
    mouseDeltaX_ = 0;
    mouseDeltaY_ = 0;
    gamepads_.clear();
}

bool InputManager::isKeyDown(KeyCode key) const noexcept {
    const auto idx = static_cast<std::size_t>(key);
    return (idx < kMaxKeyCodes) ? keyDown_[idx] : false;
}

bool InputManager::isKeyPressed(KeyCode key) const noexcept {
    const auto idx = static_cast<std::size_t>(key);
    return (idx < kMaxKeyCodes) ? keyPressed_[idx] : false;
}

bool InputManager::isKeyReleased(KeyCode key) const noexcept {
    const auto idx = static_cast<std::size_t>(key);
    return (idx < kMaxKeyCodes) ? keyReleased_[idx] : false;
}

bool InputManager::isMouseButtonDown(MouseButton button) const noexcept {
    const auto idx = static_cast<std::size_t>(button);
    return (idx < kMaxMouseButtons) ? mouseDown_[idx] : false;
}

bool InputManager::isMouseButtonPressed(MouseButton button) const noexcept {
    const auto idx = static_cast<std::size_t>(button);
    return (idx < kMaxMouseButtons) ? mousePressed_[idx] : false;
}

bool InputManager::isMouseButtonReleased(MouseButton button) const noexcept {
    const auto idx = static_cast<std::size_t>(button);
    return (idx < kMaxMouseButtons) ? mouseReleased_[idx] : false;
}

bool InputManager::isActionDown(std::string_view actionName) const noexcept {
    const auto* gp = primaryGamepad();

    for (const auto& binding : inputMap_.actionBindings()) {
        if (binding.actionName == actionName) {
            for (KeyCode key : binding.keys) {
                if (isKeyDown(key)) return true;
            }
            for (MouseButton btn : binding.mouseButtons) {
                if (isMouseButtonDown(btn)) return true;
            }
            if (gp) {
                for (GamepadButton btn : binding.gamepadButtons) {
                    if (gp->isButtonDown(btn)) return true;
                }
            }
            return false;
        }
    }
    return false;
}

bool InputManager::isActionJustPressed(std::string_view actionName) const noexcept {
    const auto* gp = primaryGamepad();

    for (const auto& binding : inputMap_.actionBindings()) {
        if (binding.actionName == actionName) {
            for (KeyCode key : binding.keys) {
                if (isKeyPressed(key)) return true;
            }
            for (MouseButton btn : binding.mouseButtons) {
                if (isMouseButtonPressed(btn)) return true;
            }
            if (gp) {
                for (GamepadButton btn : binding.gamepadButtons) {
                    if (gp->isButtonPressed(btn)) return true;
                }
            }
            return false;
        }
    }
    return false;
}

bool InputManager::isActionJustReleased(std::string_view actionName) const noexcept {
    const auto* gp = primaryGamepad();

    for (const auto& binding : inputMap_.actionBindings()) {
        if (binding.actionName == actionName) {
            for (KeyCode key : binding.keys) {
                if (isKeyReleased(key)) return true;
            }
            for (MouseButton btn : binding.mouseButtons) {
                if (isMouseButtonReleased(btn)) return true;
            }
            if (gp) {
                for (GamepadButton btn : binding.gamepadButtons) {
                    if (gp->isButtonReleased(btn)) return true;
                }
            }
            return false;
        }
    }
    return false;
}

float InputManager::getAxis(std::string_view axisName) const noexcept {
    const auto* gp = primaryGamepad();

    for (const auto& binding : inputMap_.axisBindings()) {
        if (binding.axisName == axisName) {
            float value = 0.0F;

            // Eixo de mouse
            if (binding.mouseAxis == MouseAxis::X) {
                value += static_cast<float>(mouseDeltaX_) * binding.mouseScale;
            } else if (binding.mouseAxis == MouseAxis::Y) {
                value += static_cast<float>(mouseDeltaY_) * binding.mouseScale;
            }

            // Teclas emulando eixo (+1 / -1)
            if (binding.positiveKey != KeyCode::Unknown && isKeyDown(binding.positiveKey)) {
                value += 1.0F * binding.keyScale;
            }
            if (binding.negativeKey != KeyCode::Unknown && isKeyDown(binding.negativeKey)) {
                value -= 1.0F * binding.keyScale;
            }

            // Eixo analógico de Gamepad
            if (gp && binding.gamepadAxis != GamepadAxis::None) {
                value += gp->getAxis(binding.gamepadAxis) * binding.gamepadScale;
            }

            return value;
        }
    }
    return 0.0F;
}

} // namespace nimbo::input
