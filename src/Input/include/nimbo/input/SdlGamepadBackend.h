/** @file
 * @brief Adaptador SDL2 do contrato de gamepad da engine. */
#pragma once

#include "nimbo/input/IGamepadBackend.h"

#include <memory>
#include <unordered_map>
#include <vector>

struct _SDL_GameController;
typedef struct _SDL_GameController SDL_GameController;

namespace nimbo::input {

/// Implementação do IGamepadBackend utilizando a API GameController do SDL2.
/// Suporta nativamente Xbox (Series/One/360), PlayStation (DualShock 4 / DualSense PS5),
/// Nintendo Switch Pro e controles genéricos com mapeamento automático via banco de dados SDL.
class SdlGamepadBackend final : public IGamepadBackend {
public:
    SdlGamepadBackend();
    ~SdlGamepadBackend() override;

    /// Atualiza conexões, eixos e bordas dos botões; produz um estado por controle.
    void poll(std::vector<GamepadState>& outStates) override;

    /// Aciona motores de vibração em intensidades de 0 a 1 e duração em milissegundos.
    bool setRumble(
        int gamepadId,
        float lowFreq,
        float highFreq,
        std::uint32_t durationMs) override;

    void setStickDeadzone(float deadzone) noexcept override { stickDeadzone_ = deadzone; }
    void setTriggerDeadzone(float deadzone) noexcept override { triggerDeadzone_ = deadzone; }

    float stickDeadzone() const noexcept { return stickDeadzone_; }
    float triggerDeadzone() const noexcept { return triggerDeadzone_; }

private:
    struct ControllerInstance {
        int joystickId{-1};
        SDL_GameController* controller{nullptr};
        std::string name{};
        std::array<bool, GamepadState::kMaxButtons> previousButtonDown{};
    };

    /// Descobre controles conectados e libera os que foram desconectados.
    void refreshConnectedControllers();
    /// Fecha controles antes de encerrar o subsistema SDL.
    void closeAllControllers();

    float applyStickDeadzone(float value) const noexcept;
    float applyTriggerDeadzone(float value) const noexcept;

    std::unordered_map<int, ControllerInstance> controllers_{};
    bool sdlInitialized_{false};
    float stickDeadzone_{0.15F};
    float triggerDeadzone_{0.05F};
};

} // namespace nimbo::input
