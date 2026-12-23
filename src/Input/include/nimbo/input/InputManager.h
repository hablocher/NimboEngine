#pragma once

#include "nimbo/input/GamepadState.h"
#include "nimbo/input/IGamepadBackend.h"
#include "nimbo/input/InputMap.h"

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace nimbo::input {

/// Gerenciador central de entrada agnóstico.
/// Recebe eventos de baixo nível de qualquer backend de janela/dispositivo (teclado, mouse e controles),
/// processa bordas de subida/descida e responde a consultas semânticas de ações e eixos.
///
/// ### Conceitos Fundamentais e Links de Estudo:
/// - **Padrão de Mapeamento Semântico de Entrada (Action/Axis Mapping)**:
///   Desacopla os botões físicos de hardware (ex: `KeyCode::Space` ou `GamepadButton::A`) do significado no jogo
///   (ex: ação `"Jump"`). Isso permite remapeamento arbitrário de teclas sem modificar a lógica de gameplay.
///   Wikis e referências:
///   - Padrão Command para entradas de jogos: https://gameprogrammingpatterns.com/command.html
///   - Arquitetura orientada a eventos vs Polling: https://en.wikipedia.org/wiki/Event-driven_programming
/// - **Detecção de Borda (Edge Triggering - Borda de Subida e Descida)**:
///   Diferencia o estado contínuo (tecla mantida pressionada / *held*) de impulsos de frame único
///   (*just pressed* no frame inicial e *just released* no frame final).
///   Wiki: https://en.wikipedia.org/wiki/Signal_edge
class InputManager {
public:
    explicit InputManager(InputMap inputMap = InputMap::createDefaultFpsMap());

    /// Injeta evento de tecla pressionada.
    void injectKeyDown(KeyCode key) noexcept;

    /// Injeta evento de tecla liberada.
    void injectKeyUp(KeyCode key) noexcept;

    /// Injeta evento de botão de mouse pressionado ou liberado.
    void injectMouseButton(MouseButton button, bool pressed) noexcept;

    /// Injeta deslocamento relativo do cursor do mouse.
    void injectMouseMove(int deltaX, int deltaY) noexcept;

    /// Injeta ou substitui o estado de um controle (útil para testes automatizados ou emulação).
    void injectGamepadState(GamepadState state);

    /// Define o backend de hardware para controles (ex: SdlGamepadBackend).
    void setGamepadBackend(std::unique_ptr<IGamepadBackend> backend) noexcept;
    IGamepadBackend* gamepadBackend() const noexcept { return gamepadBackend_.get(); }

    /// Consulta os controles conectados através do backend ativo.
    void pollGamepads();

    /// Retorna a lista de controles atualmente detectados.
    const std::vector<GamepadState>& gamepads() const noexcept { return gamepads_; }

    /// Verifica se há pelo menos um controle conectado.
    bool hasGamepadConnected() const noexcept;

    /// Retorna o controle principal (índice 0), se houver.
    const GamepadState* primaryGamepad() const noexcept;

    /// Consulta estado de botões de controle diretamente.
    bool isGamepadButtonDown(GamepadButton button, int gamepadIndex = 0) const noexcept;
    bool isGamepadButtonPressed(GamepadButton button, int gamepadIndex = 0) const noexcept;
    bool isGamepadButtonReleased(GamepadButton button, int gamepadIndex = 0) const noexcept;

    /// Consulta valor de eixo analógico de controle diretamente (-1.0 a +1.0 ou 0.0 a 1.0).
    float getGamepadAxis(GamepadAxis axis, int gamepadIndex = 0) const noexcept;

    /// Aciona a vibração (rumble) no controle especificado.
    bool setGamepadRumble(float lowFreq, float highFreq, std::uint32_t durationMs, int gamepadIndex = 0);

    /// Interrompe imediatamente qualquer vibração ativa em todos os controles conectados.
    void stopAllRumble() noexcept;

    /// Limpa deltas e estados transientes de borda de subida/descida ao final do frame.
    void endFrame() noexcept;

    /// Limpa todos os estados de controles (usado quando o gamepad é desativado).
    void clearGamepads() noexcept;

    /// Reseta todo o estado de teclas, botões e controles.
    void reset() noexcept;

    // --- Consultas diretas de hardware ---
    /// Verifica se a tecla física está atualmente pressionada.
    bool isKeyDown(KeyCode key) const noexcept;
    /// Verifica se a tecla física iniciou o pressionamento neste frame.
    bool isKeyPressed(KeyCode key) const noexcept;
    /// Verifica se a tecla física foi liberada neste frame.
    bool isKeyReleased(KeyCode key) const noexcept;

    /// Verifica se o botão do mouse está mantido pressionado.
    bool isMouseButtonDown(MouseButton button) const noexcept;
    /// Verifica se o botão do mouse foi clicado neste frame.
    bool isMouseButtonPressed(MouseButton button) const noexcept;
    /// Verifica se o botão do mouse foi solto neste frame.
    bool isMouseButtonReleased(MouseButton button) const noexcept;

    /// Deslocamento horizontal relativo acumulado do ponteiro do mouse neste frame.
    int mouseDeltaX() const noexcept { return mouseDeltaX_; }
    /// Deslocamento vertical relativo acumulado do ponteiro do mouse neste frame.
    int mouseDeltaY() const noexcept { return mouseDeltaY_; }

    // --- Consultas semânticas de Ações (Agnósticas - Teclado, Mouse e Gamepad) ---
    /// Verifica se qualquer tecla, botão de mouse ou botão de controle associado à ação está ativo.
    bool isActionDown(std::string_view actionName) const noexcept;

    /// Verifica se a ação foi ativada exatamente neste frame (borda de subida).
    bool isActionJustPressed(std::string_view actionName) const noexcept;

    /// Verifica se a ação foi liberada exatamente neste frame (borda de descida).
    bool isActionJustReleased(std::string_view actionName) const noexcept;

    // --- Consultas semânticas de Eixos (Agnósticos - Mouse, Teclado e Gamepad) ---
    /// Retorna o valor analógico contínuo do eixo (combinando mouse delta, teclas e analógicos de gamepad).
    float getAxis(std::string_view axisName) const noexcept;

    /// Obtém o mapa de configurações e associações de entrada atual.
    const InputMap& inputMap() const noexcept { return inputMap_; }
    /// Substitui o mapa de configurações e associações de entrada.
    void setInputMap(InputMap inputMap) noexcept { inputMap_ = std::move(inputMap); }

private:
    static constexpr std::size_t kMaxKeyCodes = 128;
    static constexpr std::size_t kMaxMouseButtons = 8;

    InputMap inputMap_{};

    std::array<bool, kMaxKeyCodes> keyDown_{};
    std::array<bool, kMaxKeyCodes> keyPressed_{};
    std::array<bool, kMaxKeyCodes> keyReleased_{};

    std::array<bool, kMaxMouseButtons> mouseDown_{};
    std::array<bool, kMaxMouseButtons> mousePressed_{};
    std::array<bool, kMaxMouseButtons> mouseReleased_{};

    int mouseDeltaX_{0};
    int mouseDeltaY_{0};

    std::unique_ptr<IGamepadBackend> gamepadBackend_{};
    std::vector<GamepadState> gamepads_{};
};

} // namespace nimbo::input
