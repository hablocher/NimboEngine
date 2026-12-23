#pragma once

#include "nimbo/gameplay/fps/FpsCameraController.h"
#include "nimbo/gameplay/fps/FpsWeapons.h"
#include "nimbo/gameplay/fps/InputSnapshot.h"
#include "nimbo/input/InputManager.h"
#include "nimbo/renderer/IHud.h"
#include "nimbo/renderer/IInputListener.h"

#include <optional>

namespace nimbo::gameplay::fps {

/// Consolida o resultado semântico do processamento de entrada a cada frame FPS.
struct FpsFrameActions {
    InputSnapshot locomotion{};
    float newYaw{0.0F};
    float newPitch{0.0F};
    float lookDeltaX{0.0F};
    float lookDeltaY{0.0F};
    bool shouldQuit{false};
    bool quickSave{false};
    bool quickLoad{false};
    bool spawnBot{false};
    bool toggleMusic{false};
    bool toggleNeuralAi{false};
    bool gamepadToggled{false};
    bool gamepadEnabled{true};
    std::optional<WeaponKind> selectWeapon{};
};

/// Ponte agnóstica de entrada para aplicações FPS.
/// Gerencia InputManager, sensitividade e inversão de eixos, captura do ponteiro do mouse
/// e despacho padronizado de eventos de janela para ações de locomoção e câmera.
class FpsInputBridge {
public:
    explicit FpsInputBridge(input::InputMap inputMap = input::InputMap::createDefaultFpsMap(),
                            std::unique_ptr<input::IGamepadBackend> gamepad = nullptr);

    /// Trata pressionamento de tecla (ex: Alt+Z para HUD, injeção no InputManager).
    bool handleKeyPressed(const renderer::KeyEvent& event, renderer::IHud* hud);

    /// Trata liberação de tecla.
    bool handleKeyReleased(const renderer::KeyEvent& event);

    /// Trata movimento relativo do mouse quando capturado.
    bool handleMouseMoved(const renderer::MouseMoveEvent& event, renderer::IHud* hud);

    /// Trata clique do mouse (captura no clique inicial sobre a janela quando livre).
    bool handleMousePressed(const renderer::MouseButtonEvent& event, renderer::IHud* hud);

    /// Trata liberação de botão do mouse.
    bool handleMouseReleased(const renderer::MouseButtonEvent& event, renderer::IHud* hud);

    /// Processa o estado de eixos e botões para o frame atual, retornando as ações consolidadas.
    FpsFrameActions processFrame(float currentYaw, float currentPitch, renderer::IHud* hud, float dt = 0.016F);

    /// Limpa deltas transientes de borda de subida/descida do InputManager ao final do frame.
    void endFrame() noexcept;

    /// Consulta se o eixo horizontal X do mouse está invertido.
    bool invertMouseX() const noexcept { return invertMouseX_; }
    /// Define a inversão do eixo horizontal X do mouse.
    void setInvertMouseX(bool invert) noexcept { invertMouseX_ = invert; }

    /// Consulta se o eixo vertical Y do mouse está invertido.
    bool invertMouseY() const noexcept { return invertMouseY_; }
    /// Define a inversão do eixo vertical Y do mouse.
    void setInvertMouseY(bool invert) noexcept { invertMouseY_ = invert; }

    /// Consulta a sensibilidade de rotação do ponteiro do mouse.
    float mouseSensitivity() const noexcept { return mouseSensitivity_; }
    /// Define a sensibilidade de rotação do ponteiro do mouse.
    void setMouseSensitivity(float sensitivity) noexcept { mouseSensitivity_ = sensitivity; }

    /// Consulta a sensibilidade de rotação de câmera nos analógicos do gamepad.
    float gamepadLookSensitivity() const noexcept { return gamepadLookSensitivity_; }
    /// Define a sensibilidade de rotação de câmera nos analógicos do gamepad.
    void setGamepadLookSensitivity(float sensitivity) noexcept { gamepadLookSensitivity_ = sensitivity; }

    /// Consulta se a leitura do controle/gamepad está habilitada.
    bool isGamepadEnabled() const noexcept { return gamepadEnabled_; }
    /// Habilita ou desabilita a leitura e resposta a gamepads conectados.
    void setGamepadEnabled(bool enabled) noexcept { gamepadEnabled_ = enabled; }

    /// Interrompe imediatamente qualquer vibração e rumble em todos os gamepads ativos.
    void stopRumble() noexcept { inputManager_.stopAllRumble(); }

    /// Obtém referência mutável ao gerenciador de entrada e mapeamentos.
    input::InputManager& inputManager() noexcept { return inputManager_; }
    /// Obtém referência constante ao gerenciador de entrada e mapeamentos.
    const input::InputManager& inputManager() const noexcept { return inputManager_; }

private:
    input::InputManager inputManager_;
    bool invertMouseX_{false};
    bool invertMouseY_{false};
    float mouseSensitivity_{0.003F};
    float gamepadLookSensitivity_{2.5F};
    bool gamepadEnabled_{true};
};

} // namespace nimbo::gameplay::fps
