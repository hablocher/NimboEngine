#include "nimbo/input/Input.h"
#include "nimbo/input/InputManager.h"
#include "nimbo/input/InputMap.h"
#include "nimbo/input/KeyCode.h"
#include "nimbo/input/SdlGamepadBackend.h"
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <cmath>
#include <iostream>
#include <memory>

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "Falha no teste de input: " << message << std::endl;
        std::exit(1);
    }
}

void testKeyCodes() {
    using namespace nimbo::input;

    require(rawKeyToKeyCode('w') == KeyCode::W, "rawKey 'w' deve mapear para KeyCode::W");
    require(rawKeyToKeyCode('W') == KeyCode::W, "rawKey 'W' deve mapear para KeyCode::W");
    require(rawKeyToKeyCode('a') == KeyCode::A, "rawKey 'a' deve mapear para KeyCode::A");
    require(rawKeyToKeyCode('s') == KeyCode::S, "rawKey 's' deve mapear para KeyCode::S");
    require(rawKeyToKeyCode('d') == KeyCode::D, "rawKey 'd' deve mapear para KeyCode::D");
    require(rawKeyToKeyCode(' ') == KeyCode::Space, "rawKey ' ' deve mapear para KeyCode::Space");
    require(rawKeyToKeyCode(27) == KeyCode::Escape, "rawKey 27 deve mapear para KeyCode::Escape");
    require(rawKeyToKeyCode('1') == KeyCode::Num1, "rawKey '1' deve mapear para KeyCode::Num1");
    require(rawKeyToKeyCode('2') == KeyCode::Num2, "rawKey '2' deve mapear para KeyCode::Num2");
    require(rawKeyToKeyCode(1001) == KeyCode::F1, "rawKey 1001 deve mapear para KeyCode::F1");
    require(rawKeyToKeyCode(1005) == KeyCode::F5, "rawKey 1005 deve mapear para KeyCode::F5");
    require(rawKeyToKeyCode(1006) == KeyCode::F6, "rawKey 1006 deve mapear para KeyCode::F6");

    require(!keyCodeToString(KeyCode::W).empty(), "Nome de KeyCode::W não deve ser vazio");
    require(!mouseButtonToString(MouseButton::Left).empty(), "Nome de MouseButton::Left não deve ser vazio");
}

void testInputMap() {
    using namespace nimbo::input;

    const auto defaultMap = InputMap::createDefaultFpsMap();
    require(!defaultMap.actionBindings().empty(), "Default FPS map deve conter bindings de acao");
    require(!defaultMap.axisBindings().empty(), "Default FPS map deve conter bindings de eixos");

    InputMap customMap;
    customMap.bindActionKey("CustomJump", KeyCode::Space);
    customMap.bindActionMouseButton("CustomFire", MouseButton::Left);
    customMap.bindAxisMouse("CustomLookX", MouseAxis::X, 2.0F);
    customMap.bindAxisKeys("CustomSteer", KeyCode::D, KeyCode::A, 1.5F);

    require(customMap.actionBindings().size() == 2, "Custom map deve ter 2 acoes");
    require(customMap.axisBindings().size() == 2, "Custom map deve ter 2 eixos");

    customMap.clear();
    require(customMap.actionBindings().empty(), "Acoes devem estar vazias apos clear");
    require(customMap.axisBindings().empty(), "Eixos devem estar vazios apos clear");
}

void testInputManagerActionsAndTransitions() {
    using namespace nimbo::input;

    InputManager manager;

    // Frame 1: Pressiona tecla W e botao esquerdo do mouse
    manager.injectKeyDown(KeyCode::W);
    manager.injectMouseButton(MouseButton::Left, true);

    require(manager.isKeyDown(KeyCode::W), "W deve estar Down");
    require(manager.isKeyPressed(KeyCode::W), "W deve estar Pressed no 1o frame");
    require(!manager.isKeyReleased(KeyCode::W), "W nao deve estar Released");

    require(manager.isMouseButtonDown(MouseButton::Left), "Mouse Left deve estar Down");
    require(manager.isMouseButtonPressed(MouseButton::Left), "Mouse Left deve estar Pressed");

    require(manager.isActionDown("MoveForward"), "Acao MoveForward deve estar Down");
    require(manager.isActionJustPressed("MoveForward"), "Acao MoveForward deve estar JustPressed");
    require(manager.isActionDown("Fire"), "Acao Fire deve estar Down");
    require(manager.isActionJustPressed("Fire"), "Acao Fire deve estar JustPressed");

    // Fim do Frame 1
    manager.endFrame();

    // Frame 2: Continua segurando W e Mouse Left
    require(manager.isKeyDown(KeyCode::W), "W deve continuar Down no 2o frame");
    require(!manager.isKeyPressed(KeyCode::W), "W nao deve mais ser JustPressed no 2o frame");
    require(manager.isActionDown("MoveForward"), "MoveForward deve continuar Down");
    require(!manager.isActionJustPressed("MoveForward"), "MoveForward nao deve ser JustPressed no 2o frame");

    require(manager.isMouseButtonDown(MouseButton::Left), "Mouse Left deve continuar Down no 2o frame");
    require(!manager.isMouseButtonPressed(MouseButton::Left), "Mouse Left nao deve ser JustPressed");

    // Frame 3: Solta W e Mouse Left
    manager.injectKeyUp(KeyCode::W);
    manager.injectMouseButton(MouseButton::Left, false);

    require(!manager.isKeyDown(KeyCode::W), "W nao deve estar Down");
    require(manager.isKeyReleased(KeyCode::W), "W deve estar Released no frame de liberacao");
    require(manager.isActionJustReleased("MoveForward"), "MoveForward deve estar JustReleased");

    require(!manager.isMouseButtonDown(MouseButton::Left), "Mouse Left nao deve estar Down");
    require(manager.isMouseButtonReleased(MouseButton::Left), "Mouse Left deve estar Released");
    require(manager.isActionJustReleased("Fire"), "Fire deve estar JustReleased");

    manager.endFrame();

    // Frame 4: Tudo inativo
    require(!manager.isKeyReleased(KeyCode::W), "W nao deve ser Released no proximo frame");
    require(!manager.isMouseButtonReleased(MouseButton::Left), "Mouse Left nao deve ser Released");
}

void testInputManagerAxes() {
    using namespace nimbo::input;

    InputManager manager;

    // Injeta movimento de mouse
    manager.injectMouseMove(10, -5);
    manager.injectMouseMove(5, -2);

    require(std::abs(manager.getAxis("LookX") - 15.0F) < 1e-4F, "LookX deve somar deltas de mouse");
    require(std::abs(manager.getAxis("LookY") - (-7.0F)) < 1e-4F, "LookY deve somar deltas de mouse");

    // Eixo emulado por teclado MoveXAxis (D = +1, A = -1)
    manager.injectKeyDown(KeyCode::D);
    require(std::abs(manager.getAxis("MoveXAxis") - 1.0F) < 1e-4F, "MoveXAxis deve ser +1 com D pressionado");

    manager.injectKeyDown(KeyCode::A);
    require(std::abs(manager.getAxis("MoveXAxis") - 0.0F) < 1e-4F, "MoveXAxis deve ser 0 com D e A pressionados");

    manager.endFrame();

    // Apos endFrame, deltas de mouse voltam a zero
    require(std::abs(manager.getAxis("LookX")) < 1e-4F, "LookX deve zerar apos endFrame");
    require(std::abs(manager.getAxis("LookY")) < 1e-4F, "LookY deve zerar apos endFrame");

    // Reset limpa tudo
    manager.reset();
    require(!manager.isKeyDown(KeyCode::D), "D deve estar liberado apos reset");
}

void testGamepadTypesAndAliases() {
    using namespace nimbo::input;

    require(gamepadButtonToString(GamepadButton::A) == "A", "GamepadButton::A deve converter para 'A'");
    require(gamepadButtonToString(GamepadCross) == "A", "GamepadCross deve ser alias de GamepadButton::A");
    require(gamepadButtonToString(GamepadSquare) == "X", "GamepadSquare deve ser alias de GamepadButton::X");
    require(gamepadButtonToString(GamepadCircle) == "B", "GamepadCircle deve ser alias de GamepadButton::B");
    require(gamepadButtonToString(GamepadTriangle) == "Y", "GamepadTriangle deve ser alias de GamepadButton::Y");
    require(gamepadButtonToString(GamepadL1) == "LeftBumper", "GamepadL1 deve ser alias de LeftBumper");
    require(gamepadButtonToString(GamepadR1) == "RightBumper", "GamepadR1 deve ser alias de RightBumper");
    require(gamepadButtonToString(GamepadL3) == "LeftThumb", "GamepadL3 deve ser alias de LeftThumb");
    require(gamepadButtonToString(GamepadR3) == "RightThumb", "GamepadR3 deve ser alias de RightThumb");

    require(stringToGamepadButton("Cross") == GamepadButton::A, "'Cross' deve mapear para GamepadButton::A");
    require(stringToGamepadButton("Square") == GamepadButton::X, "'Square' deve mapear para GamepadButton::X");
    require(stringToGamepadButton("Circle") == GamepadButton::B, "'Circle' deve mapear para GamepadButton::B");
    require(stringToGamepadButton("Triangle") == GamepadButton::Y, "'Triangle' deve mapear para GamepadButton::Y");
    require(stringToGamepadButton("L1") == GamepadButton::LeftBumper, "'L1' deve mapear para LeftBumper");
    require(stringToGamepadButton("R1") == GamepadButton::RightBumper, "'R1' deve mapear para RightBumper");
    require(stringToGamepadButton("Options") == GamepadButton::Start, "'Options' deve mapear para Start");
    require(stringToGamepadButton("Share") == GamepadButton::Back, "'Share' deve mapear para Back");

    require(gamepadAxisToString(GamepadAxis::LeftX) == "LeftX", "LeftX deve converter para 'LeftX'");
    require(gamepadAxisToString(GamepadL2) == "LeftTrigger", "GamepadL2 deve ser alias de LeftTrigger");
    require(gamepadAxisToString(GamepadR2) == "RightTrigger", "GamepadR2 deve ser alias de RightTrigger");
    require(stringToGamepadAxis("L2") == GamepadAxis::LeftTrigger, "'L2' deve mapear para LeftTrigger");
    require(stringToGamepadAxis("R2") == GamepadAxis::RightTrigger, "'R2' deve mapear para RightTrigger");
}

void testGamepadInputManagerIntegration() {
    using namespace nimbo::input;

    InputManager manager;

    // Inicialmente sem controle
    require(!manager.hasGamepadConnected(), "Nenhum controle deve estar conectado inicialmente");
    require(manager.primaryGamepad() == nullptr, "primaryGamepad deve ser nullptr");

    // Injeta estado simulado de um controle de PlayStation / Xbox
    GamepadState gp;
    gp.id = 0;
    gp.connected = true;
    gp.name = "Simulated DualSense Wireless Controller";
    const auto btnCross = static_cast<std::size_t>(GamepadCross);
    gp.buttonDown[btnCross] = true;
    gp.buttonPressed[btnCross] = true;
    gp.leftStickX = 0.75F;
    gp.leftStickY = -0.50F;
    gp.rightStickX = 0.30F;
    gp.rightTrigger = 0.85F;

    manager.injectGamepadState(gp);

    require(manager.hasGamepadConnected(), "Controle deve estar conectado apos injecao");
    require(manager.primaryGamepad() != nullptr, "primaryGamepad deve ser valido");
    require(manager.primaryGamepad()->name == "Simulated DualSense Wireless Controller", "Nome do controle deve bater");

    // Consultas diretas
    require(manager.isGamepadButtonDown(GamepadButton::A), "Botao A/Cross deve estar Down");
    require(manager.isGamepadButtonPressed(GamepadCross), "Botao Cross deve estar Pressed");
    require(!manager.isGamepadButtonDown(GamepadButton::B), "Botao B nao deve estar Down");
    require(std::abs(manager.getGamepadAxis(GamepadAxis::LeftX) - 0.75F) < 1e-4F, "LeftX deve ser 0.75");
    require(std::abs(manager.getGamepadAxis(GamepadAxis::RightTrigger) - 0.85F) < 1e-4F, "RightTrigger deve ser 0.85");

    // Consultas semânticas via bindings padrão de FPS
    // Jump mapeia para GamepadButton::A / Cross
    require(manager.isActionDown("Jump"), "Acao 'Jump' deve estar Down via Gamepad A/Cross");
    require(manager.isActionJustPressed("Jump"), "Acao 'Jump' deve estar JustPressed via Gamepad");

    // MoveXAxis mapeia para GamepadAxis::LeftX
    require(std::abs(manager.getAxis("MoveXAxis") - 0.75F) < 1e-4F, "MoveXAxis deve ler LeftX do Gamepad");
    require(std::abs(manager.getAxis("MoveYAxis") - (-0.50F)) < 1e-4F, "MoveYAxis deve ler LeftY do Gamepad");
    require(std::abs(manager.getAxis("LookX") - 0.30F) < 1e-4F, "LookX deve ler RightX do Gamepad");

    // Fim de frame limpa JustPressed do Gamepad
    manager.endFrame();
    require(manager.isActionDown("Jump"), "Acao 'Jump' continua Down no 2o frame");
    require(!manager.isActionJustPressed("Jump"), "Acao 'Jump' nao deve ser JustPressed apos endFrame");

    // Teste de locomoção via D-Pad
    GamepadState dpadState;
    dpadState.id = 0;
    dpadState.connected = true;
    dpadState.buttonDown[static_cast<std::size_t>(GamepadButton::DpadUp)] = true;
    dpadState.buttonDown[static_cast<std::size_t>(GamepadButton::RightBumper)] = true;
    manager.injectGamepadState(dpadState);

    require(manager.isActionDown("MoveForward"), "DpadUp deve acionar MoveForward");
    require(manager.isActionDown("Fire"), "RB deve acionar Fire");

    // Backend SDL
    auto sdlBackend = std::make_unique<SdlGamepadBackend>();
    sdlBackend->setStickDeadzone(0.20F);
    sdlBackend->setTriggerDeadzone(0.08F);
    require(std::abs(sdlBackend->stickDeadzone() - 0.20F) < 1e-4F, "Deadzone deve ser 0.20");
    require(std::abs(sdlBackend->triggerDeadzone() - 0.08F) < 1e-4F, "Trigger deadzone deve ser 0.08");

    manager.setGamepadBackend(std::move(sdlBackend));
    require(manager.gamepadBackend() != nullptr, "gamepadBackend deve ser valido apos setGamepadBackend");
    manager.pollGamepads();

    // Teste de desativação e limpeza de Gamepads
    manager.clearGamepads();
    require(!manager.hasGamepadConnected(), "clearGamepads deve remover todos os controles ativos");

    // Teste de atalho ToggleGamepad no mapa padrão
    const auto fpsMap = InputMap::createDefaultFpsMap();
    bool hasToggleGamepad = false;
    for (const auto& binding : fpsMap.actionBindings()) {
        if (binding.actionName == "ToggleGamepad") {
            hasToggleGamepad = true;
            require(!binding.keys.empty(), "ToggleGamepad deve ter pelo menos uma tecla mapeada (F8)");
            break;
        }
    }
    require(hasToggleGamepad, "Mapa padrão FPS deve conter a acao ToggleGamepad");
}

} // namespace

int main() {
    testKeyCodes();
    testInputMap();
    testInputManagerActionsAndTransitions();
    testInputManagerAxes();
    testGamepadTypesAndAliases();
    testGamepadInputManagerIntegration();

    std::cout << "All input engine tests passed\n";
    return 0;
}
