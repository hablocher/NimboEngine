#pragma once

#include "nimbo/input/Gamepad.h"
#include "nimbo/input/KeyCode.h"

#include <string>
#include <string_view>
#include <vector>

namespace nimbo::input {

/// Associação entre uma ação semântica e acionadores físicos (teclas, botões de mouse ou controle).
struct ActionBinding {
    std::string actionName{};
    std::vector<KeyCode> keys{};
    std::vector<MouseButton> mouseButtons{};
    std::vector<GamepadButton> gamepadButtons{};
};

/// Associação entre um eixo analógico e fontes de entrada (mouse delta, teclas opostas ou analógico de gamepad).
struct AxisBinding {
    std::string axisName{};
    MouseAxis mouseAxis{MouseAxis::None};
    float mouseScale{0.0F};
    KeyCode positiveKey{KeyCode::Unknown};
    KeyCode negativeKey{KeyCode::Unknown};
    float keyScale{1.0F};
    GamepadAxis gamepadAxis{GamepadAxis::None};
    float gamepadScale{1.0F};
};

/// Mapa configurável de correspondência entre entradas de hardware e ações de gameplay.
class InputMap {
public:
    InputMap() = default;

    /// Cria e retorna um mapa de entrada pré-configurado com os padrões convencionais de jogos FPS (Teclado, Mouse e Gamepad).
    static InputMap createDefaultFpsMap();

    /// Associa uma tecla física a uma ação semântica (ex: "MoveForward", KeyCode::W).
    void bindActionKey(std::string_view actionName, KeyCode key);

    /// Associa um botão do mouse a uma ação semântica (ex: "Fire", MouseButton::Left).
    void bindActionMouseButton(std::string_view actionName, MouseButton button);

    /// Associa um botão de controle a uma ação semântica (ex: "Jump", GamepadButton::A).
    void bindActionGamepad(std::string_view actionName, GamepadButton button);

    /// Associa um eixo analógico do mouse a um eixo semântico (ex: "LookX", MouseAxis::X).
    void bindAxisMouse(std::string_view axisName, MouseAxis axis, float scale = 1.0F);

    /// Associa duas teclas opostas para emular um eixo analógico (ex: "MoveY", KeyCode::W (+1), KeyCode::S (-1)).
    void bindAxisKeys(std::string_view axisName, KeyCode positiveKey, KeyCode negativeKey, float scale = 1.0F);

    /// Associa um eixo analógico de controle a um eixo semântico (ex: "MoveXAxis", GamepadAxis::LeftX).
    void bindAxisGamepad(std::string_view axisName, GamepadAxis axis, float scale = 1.0F);

    /// Limpa todas as associações de ações e eixos.
    void clear() noexcept;

    const std::vector<ActionBinding>& actionBindings() const noexcept { return actionBindings_; }
    const std::vector<AxisBinding>& axisBindings() const noexcept { return axisBindings_; }

private:
    std::vector<ActionBinding> actionBindings_{};
    std::vector<AxisBinding> axisBindings_{};
};

} // namespace nimbo::input
