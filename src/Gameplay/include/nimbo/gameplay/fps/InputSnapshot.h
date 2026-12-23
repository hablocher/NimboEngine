/** @file
 * @brief Snapshot de ações semânticas que a simulação recebe por quadro. */
#pragma once

namespace nimbo::gameplay::fps {

/**
 * @brief Instantâneo agnóstico de comandos de entrada em um frame para jogador FPS.
 * O snapshot é consumido pela simulação sem conhecer teclado, mouse ou gamepad.
 */
struct InputSnapshot {
    bool moveForward{false};
    bool moveBackward{false};
    bool moveLeft{false};
    bool moveRight{false};
    bool jump{false};
    bool fire{false};
    bool reset{false};
    bool pause{false};
    bool toggleBodyFollow{false}; ///< Alterna corpo livre e corpo que segue a visão.
    bool toggleJumpStrength{false}; ///< Alterna entre perfis de salto.
    bool toggleFlight{false}; ///< Solicita ligar ou desligar o voo.
    bool descend{false};
    bool crouch{false};
    bool sprint{false};
    bool teleport{false};
};

} // namespace nimbo::gameplay::fps
