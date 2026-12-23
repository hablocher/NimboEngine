/** @file
 * @brief Snapshot cinemático de jogador sem dependência de backend. */
#pragma once

#include "nimbo/physics/Physics.h"
#include "nimbo/gameplay/Traversal.h"

namespace nimbo::gameplay::fps {

/**
 * @brief Estado cinemático e de recursos de um jogador em primeira pessoa.
 * Posição e yaw do corpo são separados da visão para permitir olhar livre.
 * @see https://en.wikipedia.org/wiki/First-person_shooter
 */
struct PlayerState {
    physics::Vector3 position{0.0F, 0.0F, 5.0F};
    float yaw{0.0F}; ///< Orientação horizontal da visão em radianos.
    float pitch{0.0F}; ///< Inclinação vertical da visão em radianos.
    float bodyYaw{0.0F}; ///< Orientação do corpo, independente da visão quando configurado.
    float verticalVelocity{0.0F};
    float health{100.0F};
    float ammo{12.0F};
    float stamina{100.0F};
    float maxStamina{100.0F};
    bool grounded{true};
    bool crouching{false};
    bool sprinting{false};
    bool staminaExhausted{false}; ///< Impede sprint até a estamina se recuperar.
    bool bodyFollowsView{true};
    JumpStrength jumpStrength{JumpStrength::Medium};
};

} // namespace nimbo::gameplay::fps
