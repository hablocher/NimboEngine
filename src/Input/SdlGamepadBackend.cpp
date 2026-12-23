/** @file
 * @brief Adaptador SDL2 para gamepad, eixos e vibração. */
#include "nimbo/input/SdlGamepadBackend.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>

namespace nimbo::input {
namespace {

float normalizeAxis(std::int16_t raw) noexcept {
    if (raw < 0) {
        return static_cast<float>(raw) / 32768.0F;
    }
    return static_cast<float>(raw) / 32767.0F;
}

float normalizeTrigger(std::int16_t raw) noexcept {
    if (raw <= 0) {
        return 0.0F;
    }
    return std::clamp(static_cast<float>(raw) / 32767.0F, 0.0F, 1.0F);
}

GamepadButton mapSdlButton(SDL_GameControllerButton button) noexcept {
    switch (button) {
        case SDL_CONTROLLER_BUTTON_A: return GamepadButton::A;
        case SDL_CONTROLLER_BUTTON_B: return GamepadButton::B;
        case SDL_CONTROLLER_BUTTON_X: return GamepadButton::X;
        case SDL_CONTROLLER_BUTTON_Y: return GamepadButton::Y;
        case SDL_CONTROLLER_BUTTON_BACK: return GamepadButton::Back;
        case SDL_CONTROLLER_BUTTON_GUIDE: return GamepadButton::Guide;
        case SDL_CONTROLLER_BUTTON_START: return GamepadButton::Start;
        case SDL_CONTROLLER_BUTTON_LEFTSTICK: return GamepadButton::LeftThumb;
        case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return GamepadButton::RightThumb;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return GamepadButton::LeftBumper;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return GamepadButton::RightBumper;
        case SDL_CONTROLLER_BUTTON_DPAD_UP: return GamepadButton::DpadUp;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return GamepadButton::DpadDown;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return GamepadButton::DpadLeft;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return GamepadButton::DpadRight;
        case SDL_CONTROLLER_BUTTON_MISC1: return GamepadButton::Back;
        default:
            return GamepadButton::Unknown;
    }
}

} // namespace

SdlGamepadBackend::SdlGamepadBackend() {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0) {
        sdlInitialized_ = true;
    }
}

SdlGamepadBackend::~SdlGamepadBackend() {
    closeAllControllers();
    if (sdlInitialized_) {
        SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
    }
}

float SdlGamepadBackend::applyStickDeadzone(float value) const noexcept {
    const float absVal = std::abs(value);
    if (absVal <= stickDeadzone_) {
        return 0.0F;
    }
    const float sign = (value > 0.0F) ? 1.0F : -1.0F;
    return std::clamp(sign * (absVal - stickDeadzone_) / (1.0F - stickDeadzone_), -1.0F, 1.0F);
}

float SdlGamepadBackend::applyTriggerDeadzone(float value) const noexcept {
    if (value <= triggerDeadzone_) {
        return 0.0F;
    }
    return std::clamp((value - triggerDeadzone_) / (1.0F - triggerDeadzone_), 0.0F, 1.0F);
}

void SdlGamepadBackend::refreshConnectedControllers() {
    if (!sdlInitialized_) {
        return;
    }

    const int numJoysticks = SDL_NumJoysticks();
    for (int i = 0; i < numJoysticks; ++i) {
        if (SDL_IsGameController(i)) {
            SDL_JoystickID jid = SDL_JoystickGetDeviceInstanceID(i);
            if (controllers_.find(jid) == controllers_.end()) {
                SDL_GameController* controller = SDL_GameControllerOpen(i);
                if (controller) {
                    const char* nameStr = SDL_GameControllerName(controller);
                    controllers_[jid] = ControllerInstance{
                        .joystickId = jid,
                        .controller = controller,
                        .name = nameStr ? std::string(nameStr) : "Gamepad",
                        .previousButtonDown = {}
                    };
                }
            }
        }
    }

    // Remove desconectados
    for (auto it = controllers_.begin(); it != controllers_.end();) {
        if (!SDL_GameControllerGetAttached(it->second.controller)) {
            SDL_GameControllerClose(it->second.controller);
            it = controllers_.erase(it);
        } else {
            ++it;
        }
    }
}

// Encerra imediatamente qualquer rumble ativo em cada controle e fecha os handles SDL
void SdlGamepadBackend::closeAllControllers() {
    for (auto& [id, instance] : controllers_) {
        if (instance.controller) {
            SDL_GameControllerRumble(instance.controller, 0, 0, 0);
            SDL_GameControllerClose(instance.controller);
        }
    }
    controllers_.clear();
    SDL_PumpEvents();
}

void SdlGamepadBackend::poll(std::vector<GamepadState>& outStates) {
    if (!sdlInitialized_) {
        outStates.clear();
        return;
    }

    SDL_PumpEvents();
    SDL_GameControllerUpdate();
    refreshConnectedControllers();

    outStates.clear();
    outStates.reserve(controllers_.size());

    int logicalId = 0;
    for (auto& [jid, instance] : controllers_) {
        GamepadState state;
        state.id = logicalId++;
        state.connected = true;
        state.name = instance.name;

        // Leitura de botões padrão do GameController
        for (int b = SDL_CONTROLLER_BUTTON_A; b < SDL_CONTROLLER_BUTTON_MAX; ++b) {
            const auto btn = static_cast<SDL_GameControllerButton>(b);
            const auto targetBtn = mapSdlButton(btn);
            if (targetBtn == GamepadButton::Unknown) {
                continue;
            }

            const bool isDown = SDL_GameControllerGetButton(instance.controller, btn) != 0;
            const auto idx = static_cast<std::size_t>(targetBtn);
            if (idx < GamepadState::kMaxButtons) {
                state.buttonDown[idx] = isDown;
                state.buttonPressed[idx] = isDown && !instance.previousButtonDown[idx];
                state.buttonReleased[idx] = !isDown && instance.previousButtonDown[idx];
                instance.previousButtonDown[idx] = isDown;
            }
        }

        // Leitura e calibração de eixos analógicos
        const auto rawLeftX = SDL_GameControllerGetAxis(instance.controller, SDL_CONTROLLER_AXIS_LEFTX);
        const auto rawLeftY = SDL_GameControllerGetAxis(instance.controller, SDL_CONTROLLER_AXIS_LEFTY);
        const auto rawRightX = SDL_GameControllerGetAxis(instance.controller, SDL_CONTROLLER_AXIS_RIGHTX);
        const auto rawRightY = SDL_GameControllerGetAxis(instance.controller, SDL_CONTROLLER_AXIS_RIGHTY);
        const auto rawTriggerL = SDL_GameControllerGetAxis(instance.controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT);
        const auto rawTriggerR = SDL_GameControllerGetAxis(instance.controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);

        state.leftStickX = applyStickDeadzone(normalizeAxis(rawLeftX));
        // Em SDL, Y aponta para baixo (+1). No FPS padrão, para frente é +1.
        state.leftStickY = applyStickDeadzone(-normalizeAxis(rawLeftY));

        state.rightStickX = applyStickDeadzone(normalizeAxis(rawRightX));
        state.rightStickY = applyStickDeadzone(-normalizeAxis(rawRightY));

        state.leftTrigger = applyTriggerDeadzone(normalizeTrigger(rawTriggerL));
        state.rightTrigger = applyTriggerDeadzone(normalizeTrigger(rawTriggerR));

        // Gatilhos emulando botões digitais se ultrapassarem 50%
        const auto idxLT = static_cast<std::size_t>(GamepadButton::LeftTrigger);
        const bool ltDown = state.leftTrigger >= 0.5F;
        state.buttonDown[idxLT] = ltDown;
        state.buttonPressed[idxLT] = ltDown && !instance.previousButtonDown[idxLT];
        state.buttonReleased[idxLT] = !ltDown && instance.previousButtonDown[idxLT];
        instance.previousButtonDown[idxLT] = ltDown;

        const auto idxRT = static_cast<std::size_t>(GamepadButton::RightTrigger);
        const bool rtDown = state.rightTrigger >= 0.5F;
        state.buttonDown[idxRT] = rtDown;
        state.buttonPressed[idxRT] = rtDown && !instance.previousButtonDown[idxRT];
        state.buttonReleased[idxRT] = !rtDown && instance.previousButtonDown[idxRT];
        instance.previousButtonDown[idxRT] = rtDown;

        outStates.push_back(std::move(state));
    }
}

// Aplica vibração háptica nos motores de baixa e alta frequência do controle.
// Se gamepadId < 0, a instrução é propagada para todos os controles conectados (útil para interrupção global).
bool SdlGamepadBackend::setRumble(
    int gamepadId,
    float lowFreq,
    float highFreq,
    std::uint32_t durationMs) {
    if (!sdlInitialized_ || controllers_.empty()) {
        return false;
    }

    int currentIdx = 0;
    bool anySuccess = false;
    for (auto& [jid, instance] : controllers_) {
        if (currentIdx == gamepadId || gamepadId < 0) {
            const auto low16 = static_cast<std::uint16_t>(std::clamp(lowFreq, 0.0F, 1.0F) * 65535.0F);
            const auto high16 = static_cast<std::uint16_t>(std::clamp(highFreq, 0.0F, 1.0F) * 65535.0F);
            if (SDL_GameControllerRumble(instance.controller, low16, high16, durationMs) == 0) {
                anySuccess = true;
            }
            if (gamepadId >= 0) {
                // Força o processamento imediato dos pacotes de eventos do driver SDL/XInput
                SDL_PumpEvents();
                return anySuccess;
            }
        }
        ++currentIdx;
    }
    // Força o processamento imediato dos pacotes para garantir que os motores cessem sem atraso
    SDL_PumpEvents();
    return anySuccess;
}

std::unique_ptr<IGamepadBackend> createDefaultGamepadBackend() {
    return std::make_unique<SdlGamepadBackend>();
}

} // namespace nimbo::input
