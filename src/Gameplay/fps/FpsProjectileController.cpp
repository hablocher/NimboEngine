/** @file
 * @brief Transformações e colisões de projéteis sem dependência do renderizador. */
#include "nimbo/gameplay/fps/FpsProjectileController.h"

#include <cmath>

namespace nimbo::gameplay::fps {

void FpsProjectileController::calculateSpawnTransform(
    const physics::Vector3& eyePosition,
    float pitch,
    float yaw,
    float forwardDistance,
    float speed,
    physics::Vector3& outPosition,
    physics::Vector3& outVelocity) noexcept {
    const float cosPitch = std::cos(pitch);
    const physics::Vector3 direction{
        std::sin(yaw) * cosPitch,
        std::sin(pitch),
        std::cos(yaw) * cosPitch};

    outPosition = {
        eyePosition.x + direction.x * forwardDistance,
        eyePosition.y + direction.y * forwardDistance,
        eyePosition.z + direction.z * forwardDistance};

    outVelocity = {
        direction.x * speed,
        direction.y * speed,
        direction.z * speed};
}

bool FpsProjectileController::syncPhysicalBody(
    physics::IRigidBodyWorld& world,
    bool active,
    const physics::Vector3& initialPosition,
    const physics::Vector3& initialVelocity,
    physics::IRigidBodyWorld::BodyHandle& inOutHandle,
    bool& inOutBodyActive,
    renderer::ISceneNode* node,
    float minY,
    float maxY) {
    if (!active) {
        if (inOutBodyActive) {
            world.destroyBody(inOutHandle);
            inOutHandle = 0;
            inOutBodyActive = false;
        }
        if (node) {
            node->setVisible(false);
        }
        return true;
    }

    if (!inOutBodyActive) {
        if (world.createBox(
                inOutHandle,
                initialPosition,
                {0.15F, 0.15F, 0.15F},
                true,
                0.2F,
                0.4F)) {
            world.setLinearVelocity(inOutHandle, initialVelocity);
            inOutBodyActive = true;
        }
    }

    if (inOutBodyActive) {
        const auto currentPosition = world.bodyPosition(inOutHandle);
        if (node) {
            node->setPosition(currentPosition.x, currentPosition.y, currentPosition.z);
            node->setVisible(true);
        }
        if (currentPosition.y <= minY || currentPosition.y >= maxY) {
            return false; // Projétil saiu dos limites verticais e deve expirar
        }
    }

    return true;
}

std::size_t FpsProjectileController::checkCylinderHit(
    const physics::Vector3& projectilePos,
    std::span<const TargetCylinder> targets,
    float projectileRadius) noexcept {
    for (std::size_t i = 0; i < targets.size(); ++i) {
        if (!targets[i].alive) {
            continue;
        }
        const auto& targetPos = targets[i].position;
        const float dx = projectilePos.x - targetPos.x;
        const float dy = projectilePos.y - targetPos.y;
        const float dz = projectilePos.z - targetPos.z;
        const float totalRadius = targets[i].radius + projectileRadius;

        // O teste é radial em XZ e intervalar em Y; evita raiz quadrada por alvo.
        if (dx * dx + dz * dz <= totalRadius * totalRadius && std::abs(dy) <= targets[i].halfHeight) {
            return i;
        }
    }
    return targets.size();
}

std::size_t FpsProjectileController::selectHitscanCylinder(
    const physics::Vector3& origin,
    float yaw,
    std::span<const TargetCylinder> targets,
    float maxDistance) noexcept {
    const float directionZ = std::cos(yaw);
    const float directionX = std::sin(yaw);
    float closestDistance = maxDistance;
    std::size_t selected = targets.size();

    for (std::size_t index = 0; index < targets.size(); ++index) {
        if (!targets[index].alive) {
            continue;
        }
        const physics::Vector3 toTarget{
            targets[index].position.x - origin.x,
            0.0F,
            targets[index].position.z - origin.z};
        const float forwardDistance = toTarget.x * directionX + toTarget.z * directionZ;
        // Projeção perpendicular no plano: evita aceitar alvos atrás ou fora do raio.
        const float lateralDistance =
            std::abs(toTarget.x * directionZ - toTarget.z * directionX);
        if (forwardDistance > 0.0F && lateralDistance <= targets[index].radius
            && forwardDistance < closestDistance) {
            closestDistance = forwardDistance;
            selected = index;
        }
    }
    return selected;
}

physics::Vector3 FpsProjectileController::calculateRaycastEnd(
    const physics::IRigidBodyWorld& world,
    const physics::Vector3& start,
    float pitch,
    float yaw,
    float maxDistance) {
    physics::Vector3 rayDir{
        std::sin(yaw) * std::cos(pitch),
        std::sin(pitch),
        std::cos(yaw) * std::cos(pitch)};
    const float len = std::sqrt(rayDir.x * rayDir.x + rayDir.y * rayDir.y + rayDir.z * rayDir.z);
    if (len > 0.0001F) {
        rayDir.x /= len;
        rayDir.y /= len;
        rayDir.z /= len;
    }

    const auto hit = world.raycast(start, rayDir, maxDistance);
    if (hit.hit) {
        return hit.position;
    }

    return {
        start.x + rayDir.x * maxDistance,
        start.y + rayDir.y * maxDistance,
        start.z + rayDir.z * maxDistance};
}

} // namespace nimbo::gameplay::fps
