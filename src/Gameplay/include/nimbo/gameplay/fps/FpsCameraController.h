#pragma once

#include "nimbo/gameplay/Traversal.h"
#include "nimbo/physics/Physics.h"
#include "nimbo/renderer/ICamera.h"
#include "nimbo/renderer/ISceneNode.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace nimbo::gameplay::fps {

/// Controlador de câmera em primeira e terceira pessoa acoplado ao ICamera da cena.
class FpsCameraController {
public:
    /// Resultado do cálculo de rotação de visão em primeira pessoa.
    struct LookAnglesResult {
        float yaw{0.0F};
        float pitch{0.0F};
    };

    /// Interseção analítica segmento-AABB (slab method) retornando fração t em [0, 1].
    static bool intersectSegmentBox(
        const physics::Vector3& start,
        const physics::Vector3& end,
        const TraversalBox& box,
        float& outT) noexcept {
        const float dx = end.x - start.x;
        const float dy = end.y - start.y;
        const float dz = end.z - start.z;
        float tMin = 0.0F;
        float tMax = 1.0F;

        auto clipAxis = [&](float p, float d, float bMin, float bMax) -> bool {
            if (std::abs(d) < 1e-6F) return p >= bMin && p <= bMax;
            float invD = 1.0F / d;
            float t1 = (bMin - p) * invD;
            float t2 = (bMax - p) * invD;
            if (t1 > t2) std::swap(t1, t2);
            tMin = std::max(tMin, t1);
            tMax = std::min(tMax, t2);
            return tMin <= tMax;
        };

        if (!clipAxis(start.x, dx, box.position.x - box.halfExtent.x, box.position.x + box.halfExtent.x) ||
            !clipAxis(start.y, dy, box.position.y - box.halfExtent.y, box.position.y + box.halfExtent.y) ||
            !clipAxis(start.z, dz, box.position.z - box.halfExtent.z, box.position.z + box.halfExtent.z)) {
            return false;
        }
        outT = tMin;
        return true;
    }

    /// Atualiza posição e orientação do nó da câmera para o ponto de vista em primeira pessoa.
    static void update(
        renderer::ICamera& camera,
        const physics::Vector3& playerPosition,
        float eyeHeight,
        float pitch,
        float yaw) noexcept {
        if (auto* node = camera.node()) {
            node->setPosition(playerPosition.x, playerPosition.y + eyeHeight, playerPosition.z);
            node->setOrientation(pitch, yaw - 3.14159265F, 0.0F);
        }
    }

    /// Atualiza a câmera em terceira pessoa com colisão contra paredes/obstáculos (raycast slab).
    static void updateThirdPerson(
        renderer::ICamera& camera,
        const physics::Vector3& playerPosition,
        float eyeHeight,
        float pitch,
        float yaw,
        float distance = 4.2F,
        float heightOffset = 1.1F,
        const physics::Vector3* boundsMin = nullptr,
        const physics::Vector3* boundsMax = nullptr,
        std::span<const TraversalBox> obstacles = {}) noexcept {
        if (auto* node = camera.node()) {
            const physics::Vector3 pivot{playerPosition.x, playerPosition.y + eyeHeight, playerPosition.z};
            const float forwardX = std::sin(yaw);
            const float forwardZ = std::cos(yaw);
            float camX = pivot.x - forwardX * distance;
            float camZ = pivot.z - forwardZ * distance;
            float camY = pivot.y + heightOffset - std::sin(pitch) * distance * 0.45F;

            if (boundsMin && boundsMax) {
                camX = std::clamp(camX, boundsMin->x + 0.4F, boundsMax->x - 0.4F);
                camZ = std::clamp(camZ, boundsMin->z + 0.4F, boundsMax->z - 0.4F);
                camY = std::clamp(camY, boundsMin->y + 0.5F, boundsMax->y - 0.4F);
            } else {
                camY = std::max(camY, playerPosition.y + 0.5F);
            }

            // Raycast contra obstáculos do mapa para evitar que a câmera atravesse paredes.
            const physics::Vector3 desired{camX, camY, camZ};
            float closestT = 1.0F;
            for (const auto& box : obstacles) {
                float hitT = 1.0F;
                if (intersectSegmentBox(pivot, desired, box, hitT) && hitT < closestT) {
                    closestT = hitT;
                }
            }
            if (closestT < 1.0F) {
                const float safeT = std::max(0.18F, closestT - 0.08F);
                camX = pivot.x + (desired.x - pivot.x) * safeT;
                camY = std::max(playerPosition.y + 0.85F, pivot.y + (desired.y - pivot.y) * safeT);
                camZ = pivot.z + (desired.z - pivot.z) * safeT;
            }

            node->setPosition(camX, camY, camZ);
            node->setOrientation(pitch * 0.65F, yaw - 3.14159265F, 0.0F);
        }
    }

    /// Aplica deslocamento do mouse nos eixos de visão com sensibilidade, inversão e limites angulares.
    static LookAnglesResult applyLookInput(
        float currentYaw,
        float currentPitch,
        float lookX,
        float lookY,
        float sensitivity = 0.003F,
        bool invertX = false,
        bool invertY = false,
        float pitchLimitRadians = 1.3962634F) noexcept {
        const float deltaX = lookX * (invertX ? -1.0F : 1.0F) * sensitivity;
        const float deltaY = lookY * (invertY ? -1.0F : 1.0F) * sensitivity;

        float newYaw = currentYaw - deltaX;
        constexpr float kTwoPi = 6.2831853F;
        while (newYaw >= kTwoPi) newYaw -= kTwoPi;
        while (newYaw < 0.0F) newYaw += kTwoPi;

        const float newPitch = std::clamp(currentPitch - deltaY, -pitchLimitRadians, pitchLimitRadians);
        return {newYaw, newPitch};
    }
};

} // namespace nimbo::gameplay::fps
