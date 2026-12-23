#pragma once

#include "nimbo/physics/Physics.h"
#include "nimbo/renderer/ICamera.h"
#include "nimbo/renderer/ISceneNode.h"

#include <algorithm>
#include <cmath>

namespace nimbo::gameplay::fps {

/// Controlador de câmera em primeira pessoa acoplado ao ICamera da cena.
class FpsCameraController {
public:
    /// Resultado do cálculo de rotação de visão em primeira pessoa.
    struct LookAnglesResult {
        float yaw{0.0F};
        float pitch{0.0F};
    };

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

    /// Atualiza posição e orientação do nó da câmera em terceira pessoa, orbitando atrás do jogador.
    static void updateThirdPerson(
        renderer::ICamera& camera,
        const physics::Vector3& playerPosition,
        float eyeHeight,
        float pitch,
        float yaw,
        float distance = 4.2F,
        float heightOffset = 1.1F,
        const physics::Vector3* boundsMin = nullptr,
        const physics::Vector3* boundsMax = nullptr) noexcept {
        if (auto* node = camera.node()) {
            const float forwardX = std::sin(yaw);
            const float forwardZ = std::cos(yaw);
            float camX = playerPosition.x - forwardX * distance;
            float camZ = playerPosition.z - forwardZ * distance;
            float camY = playerPosition.y + eyeHeight + heightOffset - std::sin(pitch) * distance * 0.45F;

            if (boundsMin && boundsMax) {
                camX = std::clamp(camX, boundsMin->x + 0.5F, boundsMax->x - 0.5F);
                camZ = std::clamp(camZ, boundsMin->z + 0.5F, boundsMax->z - 0.5F);
                camY = std::clamp(camY, boundsMin->y + 0.6F, boundsMax->y - 0.5F);
            } else {
                camY = std::max(camY, playerPosition.y + 0.6F);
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
