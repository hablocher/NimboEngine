/** @file
 * @brief Ponte entre eventos de entrada e snapshots semânticos da simulação FPS. */
#include "nimbo/gameplay/fps/FpsInputBridge.h"

namespace nimbo::gameplay::fps {

FpsInputBridge::FpsInputBridge(input::InputMap inputMap, std::unique_ptr<input::IGamepadBackend> gamepad)
    : inputManager_(std::move(inputMap)) {
    inputManager_.setGamepadBackend(gamepad ? std::move(gamepad) : input::createDefaultGamepadBackend());
}

bool FpsInputBridge::handleKeyPressed(const renderer::KeyEvent& event, renderer::IHud* hud) {
    if (event.key == 'z' && event.alt && !event.repeat) {
        if (hud) hud->setHudVisible(!hud->isHudVisible());
        return true;
    }
    inputManager_.injectKeyDown(input::rawKeyToKeyCode(event.key));
    return true;
}

bool FpsInputBridge::handleKeyReleased(const renderer::KeyEvent& event) {
    inputManager_.injectKeyUp(input::rawKeyToKeyCode(event.key));
    return true;
}

bool FpsInputBridge::handleMouseMoved(const renderer::MouseMoveEvent& event, renderer::IHud* hud) {
    if (hud && hud->isMenuVisible()) {
        return false;
    }
    if (!hud || !hud->isMouseCaptured()) {
        return false;
    }
    inputManager_.injectMouseMove(event.deltaX, event.deltaY);
    return true;
}

bool FpsInputBridge::handleMousePressed(const renderer::MouseButtonEvent& event, renderer::IHud* hud) {
    if (hud && hud->isMenuVisible()) {
        return false;
    }
    if (!hud || !hud->isMouseCaptured()) {
        if (event.button == renderer::MouseButton::Left && hud) {
            if (hud->isHelpVisible()) {
                hud->setHelpVisible(false);
            }
            hud->setMouseCaptured(true);
            return true;
        }
        return false;
    }
    inputManager_.injectMouseButton(static_cast<input::MouseButton>(event.button), true);
    return true;
}

bool FpsInputBridge::handleMouseReleased(const renderer::MouseButtonEvent& event, renderer::IHud* hud) {
    if (hud && hud->isMenuVisible()) {
        return false;
    }
    if (hud && hud->isMouseCaptured()) {
        inputManager_.injectMouseButton(static_cast<input::MouseButton>(event.button), false);
    }
    return true;
}

FpsFrameActions FpsInputBridge::processFrame(float currentYaw, float currentPitch, renderer::IHud* hud, float dt) {
    FpsFrameActions actions;

    if (inputManager_.isActionJustPressed("ToggleGamepad")) {
        gamepadEnabled_ = !gamepadEnabled_;
        actions.gamepadToggled = true;
        actions.gamepadEnabled = gamepadEnabled_;
    }

    if (gamepadEnabled_) {
        inputManager_.pollGamepads();
    } else {
        inputManager_.clearGamepads();
    }

    if (inputManager_.isActionJustPressed("Quit")) {
        actions.shouldQuit = true;
    }
    if (inputManager_.isActionJustPressed("ToggleHelp")) {
        if (hud) hud->setHelpVisible(!hud->isHelpVisible());
    }
    if (inputManager_.isActionJustPressed("ToggleMouseCapture")) {
        if (hud) hud->setMouseCaptured(!hud->isMouseCaptured());
    }
    if (inputManager_.isActionJustPressed("QuickSave")) {
        actions.quickSave = true;
    }
    if (inputManager_.isActionJustPressed("QuickLoad")) {
        actions.quickLoad = true;
    }
    if (inputManager_.isActionJustPressed("SpawnBot")) {
        actions.spawnBot = true;
    }
    if (inputManager_.isActionJustPressed("ToggleMusic")) {
        actions.toggleMusic = true;
    }
    if (inputManager_.isActionJustPressed("ToggleNeuralAi")) {
        actions.toggleNeuralAi = true;
    }
    if (inputManager_.isActionJustPressed("WeaponSlot1")) {
        actions.selectWeapon = WeaponKind::Hitscan;
    }
    if (inputManager_.isActionJustPressed("WeaponSlot2")) {
        actions.selectWeapon = WeaponKind::Projectile;
    }
    if (inputManager_.isActionJustPressed("InvertMouseX")) {
        invertMouseX_ = !invertMouseX_;
    }
    if (inputManager_.isActionJustPressed("InvertMouseY")) {
        invertMouseY_ = !invertMouseY_;
    }

    const bool isFreeCursor = hud && (hud->isMenuVisible() || hud->isHelpVisible() || hud->isAltCursorMode());

    // Processar eixos de visão / rotação de câmera
    // Quando em modo cursor livre (ALT mantido pressionado ou menus ativos), a câmera congela
    const float mouseX = isFreeCursor ? 0.0F : static_cast<float>(inputManager_.mouseDeltaX());
    const float mouseY = isFreeCursor ? 0.0F : static_cast<float>(inputManager_.mouseDeltaY());

    // Controle analógico direito fornece taxa angular contínua (-1.0 a +1.0)
    float stickX = 0.0F;
    float stickY = 0.0F;
    if (const auto* gp = inputManager_.primaryGamepad()) {
        stickX = gp->rightStickX;
        stickY = gp->rightStickY;
    }

    const float mouseDeltaAngleX = mouseX * mouseSensitivity_ * (invertMouseX_ ? -1.0F : 1.0F);
    const float mouseDeltaAngleY = mouseY * mouseSensitivity_ * (invertMouseY_ ? -1.0F : 1.0F);

    const float safeDt = std::clamp(dt, 0.001F, 0.1F);
    const float stickDeltaAngleX = stickX * gamepadLookSensitivity_ * safeDt * (invertMouseX_ ? -1.0F : 1.0F);
    const float stickDeltaAngleY = stickY * gamepadLookSensitivity_ * safeDt * (invertMouseY_ ? -1.0F : 1.0F);

    const float totalDeltaYaw = mouseDeltaAngleX + stickDeltaAngleX;
    const float totalDeltaPitch = mouseDeltaAngleY + stickDeltaAngleY;

    if (totalDeltaYaw != 0.0F || totalDeltaPitch != 0.0F) {
        float newYaw = currentYaw - totalDeltaYaw;
        constexpr float kTwoPi = 6.2831853F;
        while (newYaw >= kTwoPi) newYaw -= kTwoPi;
        while (newYaw < 0.0F) newYaw += kTwoPi;

        constexpr float kPitchLimit = 1.3962634F;
        float newPitch = std::clamp(currentPitch - totalDeltaPitch, -kPitchLimit, kPitchLimit);

        actions.newYaw = newYaw;
        actions.newPitch = newPitch;

        const float swayX = mouseX * (invertMouseX_ ? -1.0F : 1.0F) + (stickDeltaAngleX / std::max(mouseSensitivity_, 0.0001F));
        const float swayY = mouseY * (invertMouseY_ ? -1.0F : 1.0F) + (stickDeltaAngleY / std::max(mouseSensitivity_, 0.0001F));
        actions.lookDeltaX = swayX;
        actions.lookDeltaY = swayY;
    } else {
        actions.newYaw = currentYaw;
        actions.newPitch = currentPitch;
    }

    // Mapeamento semântico de locomoção e ações (teclado, mouse, analógico esquerdo e d-pad do controle)
    const float moveY = inputManager_.getAxis("MoveYAxis");
    const float moveX = inputManager_.getAxis("MoveXAxis");

    actions.locomotion.moveForward = inputManager_.isActionDown("MoveForward") || moveY > 0.15F;
    actions.locomotion.moveBackward = inputManager_.isActionDown("MoveBackward") || moveY < -0.15F;
    actions.locomotion.moveLeft = inputManager_.isActionDown("MoveLeft") || moveX < -0.15F;
    actions.locomotion.moveRight = inputManager_.isActionDown("MoveRight") || moveX > 0.15F;
    actions.locomotion.jump = inputManager_.isActionDown("Jump");
    actions.locomotion.descend = inputManager_.isActionDown("Descend");
    actions.locomotion.crouch = inputManager_.isActionDown("Crouch");
    actions.locomotion.sprint = inputManager_.isActionDown("Sprint");
    actions.locomotion.fire = !isFreeCursor && inputManager_.isActionDown("Fire");
    actions.locomotion.pause = inputManager_.isActionDown("Pause");

    actions.locomotion.reset = inputManager_.isActionJustPressed("Reset");
    actions.locomotion.toggleBodyFollow = inputManager_.isActionJustPressed("ToggleBodyFollow");
    actions.locomotion.toggleJumpStrength = inputManager_.isActionJustPressed("ToggleJumpStrength");
    actions.locomotion.toggleFlight = inputManager_.isActionJustPressed("ToggleFlight");
    actions.locomotion.teleport = inputManager_.isActionJustPressed("Teleport");

    return actions;
}

void FpsInputBridge::endFrame() noexcept {
    inputManager_.endFrame();
}

} // namespace nimbo::gameplay::fps
