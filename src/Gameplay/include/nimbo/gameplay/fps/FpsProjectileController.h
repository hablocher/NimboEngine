#pragma once

#include "nimbo/physics/Physics.h"
#include "nimbo/physics/RigidBodyWorld.h"
#include "nimbo/renderer/ISceneNode.h"

#include <cstddef>
#include <span>

namespace nimbo::gameplay::fps {

/// Definição de alvo com colisor cilíndrico para teste de impacto de projéteis.
struct TargetCylinder {
    physics::Vector3 position{};
    float radius{0.75F};
    float halfHeight{1.8F};
    bool alive{true};
};

/// Controlador agnóstico de projéteis com física autoritativa e sincronização de cena.
class FpsProjectileController {
public:
    /// Calcula a posição e a velocidade inicial de saída de um projétil a partir do ponto de vista da câmera FPS.
    static void calculateSpawnTransform(
        const physics::Vector3& eyePosition,
        float pitch,
        float yaw,
        float forwardDistance,
        float speed,
        physics::Vector3& outPosition,
        physics::Vector3& outVelocity) noexcept;

    /// Sincroniza o ciclo de vida físico e visual do projétil: instanciação de corpo no mundo físico,
    /// acompanhamento de nó de cena e destruição/expiração em limites verticais.
    /// Retorna false se o projétil atingiu limites e deve ser expirado pelo jogo.
    static bool syncPhysicalBody(
        physics::IRigidBodyWorld& world,
        bool active,
        const physics::Vector3& initialPosition,
        const physics::Vector3& initialVelocity,
        physics::IRigidBodyWorld::BodyHandle& inOutHandle,
        bool& inOutBodyActive,
        renderer::ISceneNode* node,
        float minY = 0.05F,
        float maxY = 20.0F);

    /// Testa colisão do projétil contra uma lista de alvos com volume cilíndrico.
    /// Retorna o índice do primeiro alvo atingido, ou targets.size() se nenhum colidir.
    static std::size_t checkCylinderHit(
        const physics::Vector3& projectilePos,
        std::span<const TargetCylinder> targets,
        float projectileRadius = 0.20F) noexcept;

    /// Seleciona o alvo cilíndrico vivo mais próximo ao longo da linha de visada (yaw),
    /// dentro do cone/feixe de alcance lateral e à frente do atirador.
    /// Retorna o índice do alvo selecionado ou targets.size() se nenhum for interceptado.
    static std::size_t selectHitscanCylinder(
        const physics::Vector3& origin,
        float yaw,
        std::span<const TargetCylinder> targets,
        float maxDistance = 1000.0F) noexcept;

    /// Calcula o ponto final de um feixe de mira/traçante hitscan através de raycast no mundo físico.
    static physics::Vector3 calculateRaycastEnd(
        const physics::IRigidBodyWorld& world,
        const physics::Vector3& start,
        float pitch,
        float yaw,
        float maxDistance = 30.0F);
};

} // namespace nimbo::gameplay::fps
