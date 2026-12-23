#pragma once

#include "nimbo/input/GamepadState.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace nimbo::input {

/// Interface abstrata para backends de hardware de controle (ex: SDL2, XInput, DirectInput).
class IGamepadBackend {
public:
    virtual ~IGamepadBackend() = default;

    /// Consulta o estado de todos os controles conectados e atualiza o vetor outStates.
    virtual void poll(std::vector<GamepadState>& outStates) = 0;

    /// Aciona a vibração (force feedback / rumble) no controle especificado.
    /// lowFreq e highFreq variam de 0.0F a 1.0F; durationMs define a duração em milissegundos.
    virtual bool setRumble(
        int gamepadId,
        float lowFreq,
        float highFreq,
        std::uint32_t durationMs) = 0;

    /// Define o limiar de deadzone radial para as alavancas analógicas (0.0F a 1.0F, padrão ~0.15F).
    virtual void setStickDeadzone(float deadzone) noexcept = 0;

    /// Define o limiar de deadzone para os gatilhos analógicos (0.0F a 1.0F, padrão ~0.05F).
    virtual void setTriggerDeadzone(float deadzone) noexcept = 0;
};

std::unique_ptr<IGamepadBackend> createDefaultGamepadBackend();

} // namespace nimbo::input
