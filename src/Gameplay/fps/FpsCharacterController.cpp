/** @file
 * @brief Controle cinemático de movimento, salto, voo e teletransporte. */
#include "nimbo/gameplay/fps/FpsCharacterController.h"

#include <algorithm>
#include <cmath>

namespace nimbo::gameplay::fps {
namespace {

TraversalVector toTraversal(physics::Vector3 value) {
    return {value.x, value.y, value.z};
}

} // namespace

void FpsCharacterController::updateMovement(
    float deltaSeconds,
    const FpsLocomotionInput& input,
    const FpsMovementEnvironment& env,
    LadderController& ladder,
    FlightController& flight,
    physics::Vector3& inOutPosition,
    float& inOutVerticalVelocity,
    bool& inOutGrounded,
    bool& inOutCrouching,
    float viewYaw,
    float bodyYaw,
    JumpStrength jumpStrength) {
    // Escada tem prioridade: impede que gravidade e colisão horizontal interrompam a subida.
    if (ladder.onLadder()) {
        if (input.jump) {
            const auto* active = ladder.activeLadder();
            if (active != nullptr) {
                inOutPosition.x += active->outwardNormal.x * 0.4F;
                inOutPosition.z += active->outwardNormal.z * 0.4F;
            }
            ladder.detach();
            inOutVerticalVelocity = 4.0F;
            inOutGrounded = false;
            return;
        }

        const float deltaY = ladder.updateClimb(deltaSeconds, input.forward, input.backward);
        inOutPosition.y += deltaY;
        inOutVerticalVelocity = 0.0F;
        inOutGrounded = false;

        const TraversalVector pos = toTraversal(inOutPosition);
        if (ladder.reachedTop(pos)) {
            const auto* active = ladder.activeLadder();
            if (active != nullptr) {
                inOutPosition.y = active->bottomCenter.y + active->height;
                inOutPosition.x -= active->outwardNormal.x * 0.9F;
                inOutPosition.z -= active->outwardNormal.z * 0.9F;
            }
            ladder.detach();
            inOutGrounded = true;
        } else if (deltaY < 0.0F && (ladder.reachedBottom(pos) || inOutPosition.y <= env.boundsMin.y)) {
            ladder.detach();
            inOutPosition.y = env.boundsMin.y;
            inOutGrounded = true;
        }
        return;
    }

    if (!flight.active() && !env.ladders.empty() && (input.forward || input.backward || input.jump)) {
        const TraversalVector lookDir{std::sin(viewYaw), 0.0F, std::cos(viewYaw)};
        if (ladder.tryAttach(toTraversal(inOutPosition), lookDir, env.ladders)) {
            const auto* active = ladder.activeLadder();
            if (active != nullptr) {
                inOutPosition.x = active->bottomCenter.x;
                inOutPosition.z = active->bottomCenter.z + active->outwardNormal.z * (env.playerRadius + 0.10F);
            }
            inOutVerticalVelocity = 0.0F;
            return;
        }
    }

    // Resolve movimento planar e colisão antes de aplicar gravidade; a altura efetiva muda ao agachar.
    const float standingHeight = env.playerHeight;
    const float crouchHeight = std::max(0.8F, standingHeight * 0.55F);

    KinematicEnvironment kinEnv;
    kinEnv.bounds = {toTraversal(env.boundsMin), toTraversal(env.boundsMax)};
    kinEnv.obstacles = env.obstacles;
    kinEnv.ramps = env.ramps;
    kinEnv.maxStepHeight = env.maxStepHeight;
    kinEnv.playerRadius = env.playerRadius;

    // Gerenciamento de agachamento (crouch)
    if (input.crouch) {
        inOutCrouching = true;
    } else if (inOutCrouching) {
        // Só levanta se houver espaço livre até o teto para a altura em pé
        kinEnv.playerHeight = standingHeight;
        const float standCeiling = findCeilingHeight(toTraversal(inOutPosition), inOutPosition.y, kinEnv);
        if (inOutPosition.y <= standCeiling) {
            inOutCrouching = false;
        }
    }

    const float effectiveHeight = inOutCrouching ? crouchHeight : standingHeight;
    kinEnv.playerHeight = effectiveHeight;
    const float sprintBoost = (input.sprint && !inOutCrouching) ? std::max(1.0F, env.sprintMultiplier) : 1.0F;
    const float effectiveSpeed = inOutCrouching ? (env.moveSpeed * 0.55F) : (env.moveSpeed * sprintBoost);

    const float horizontal = static_cast<float>(input.right) - static_cast<float>(input.left);
    const float forward = static_cast<float>(input.forward) - static_cast<float>(input.backward);
    const float bodyDirectionX = std::sin(bodyYaw);
    const float bodyDirectionZ = std::cos(bodyYaw);
    const TraversalVector desiredHorizontal{
        (forward * bodyDirectionX - horizontal * bodyDirectionZ) * effectiveSpeed * deltaSeconds,
        0.0F,
        (forward * bodyDirectionZ + horizontal * bodyDirectionX) * effectiveSpeed * deltaSeconds};

    const KinematicStepResult kinResult = resolveKinematicMovement(
        toTraversal(inOutPosition),
        desiredHorizontal,
        kinEnv);

    inOutPosition.x = kinResult.newPosition.x;
    inOutPosition.z = kinResult.newPosition.z;
    if (inOutGrounded && (kinResult.steppedUp || kinResult.onSlope)) {
        inOutPosition.y = kinResult.newPosition.y;
        inOutVerticalVelocity = 0.0F;
    }

    // Voo e gravidade são exclusivos; o teto limita tanto subida quanto o salto.
    const bool flightPermitted = flight.canFlyAt(toTraversal(inOutPosition), env.flightZones);
    if (flight.active()) {
        if (!flightPermitted) {
            flight.toggle();
        } else {
            const float ceilingY = findCeilingHeight(toTraversal(inOutPosition), inOutPosition.y, kinEnv);
            inOutVerticalVelocity = flight.verticalVelocity(input.jump, input.descend);
            inOutPosition.y = std::clamp(
                inOutPosition.y + inOutVerticalVelocity * deltaSeconds,
                env.boundsMin.y,
                ceilingY);
            inOutGrounded = inOutPosition.y <= env.boundsMin.y;
        }
    } else {
        const float groundY = findGroundHeight(toTraversal(inOutPosition), inOutPosition.y, kinEnv);
        const float ceilingY = findCeilingHeight(toTraversal(inOutPosition), inOutPosition.y, kinEnv);

        if (input.jump && inOutGrounded) {
            if (inOutPosition.y < ceilingY - 0.05F) {
                inOutVerticalVelocity = jumpProfile(jumpStrength).initialVelocity;
                inOutGrounded = false;
            }
        }

        if (inOutGrounded && !input.jump) {
            if (std::abs(inOutPosition.y - groundY) <= 0.45F) {
                inOutPosition.y = groundY;
                inOutVerticalVelocity = 0.0F;
            } else {
                inOutGrounded = false;
            }
        }

        if (!inOutGrounded) {
            inOutVerticalVelocity -= env.gravity * deltaSeconds;
            inOutPosition.y += inOutVerticalVelocity * deltaSeconds;

            // Se bater no teto durante a subida, interrompe o pulo e cai imediatamente
            if (inOutVerticalVelocity > 0.0F && inOutPosition.y >= ceilingY) {
                inOutPosition.y = ceilingY;
                inOutVerticalVelocity = 0.0F;
            }

            if (inOutPosition.y <= groundY) {
                inOutPosition.y = groundY;
                inOutVerticalVelocity = 0.0F;
                inOutGrounded = true;
            }
        }
    }
    flight.update(deltaSeconds, inOutGrounded, flightPermitted);
}

TeleportResult FpsCharacterController::executeTeleport(
    TeleportController& controller,
    const TeleportParams& params,
    physics::Vector3& inOutPosition,
    float& inOutVerticalVelocity,
    bool& inOutGrounded) {
    const float horizontalScale = params.isFlying ? std::cos(params.pitch) : 1.0F;

    TeleportRequest request;
    request.origin = toTraversal(params.origin);
    request.direction = {
        std::sin(params.yaw) * horizontalScale,
        params.isFlying ? std::sin(params.pitch) : 0.0F,
        std::cos(params.yaw) * horizontalScale};
    request.bounds = {
        toTraversal(params.boundsMin),
        {params.boundsMax.x, std::max(params.flightCeiling, params.origin.y), params.boundsMax.z}};
    request.bodyRadius = params.bodyRadius;
    request.bodyHeight = params.bodyHeight;
    request.obstacles = params.obstacles;

    const TeleportResult result = controller.tryTeleport(request);
    if (!result.accepted) {
        return result;
    }

    inOutPosition = {result.destination.x, result.destination.y, result.destination.z};
    inOutVerticalVelocity = 0.0F;
    inOutGrounded = inOutPosition.y <= params.boundsMin.y;
    return result;
}

} // namespace nimbo::gameplay::fps
