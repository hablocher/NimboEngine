#pragma once

#include "nimbo/physics/RigidBodyWorld.h"

#include <memory>

namespace nimbo::physics {

/// Implementação Jolt de IRigidBodyWorld. Os headers do Jolt ficam ocultos via PIMPL.
///
/// ### Conceitos Físicos e Arquiteturais:
/// - **Dinâmica de Corpos Rígidos (Rigid Body Dynamics)**:
///   Simulação de corpos não-deformáveis sujeitos a gravidade, forças, torques, colisões de contato
///   e restrições através de resolvedores de impulsos sequenciais (Sequential Impulses).
///   Wikis:
///   - https://en.wikipedia.org/wiki/Rigid_body_dynamics
///   - Coeficiente de restituição (elasticidade do impacto): https://en.wikipedia.org/wiki/Coefficient_of_restitution
///   - Modelo de atrito de Coulomb: https://en.wikipedia.org/wiki/Friction
/// - **Padrão PIMPL (Pointer to Implementation)**:
///   Isola completamente os tipos do motor de física (Jolt) da API pública do projeto,
///   acelerando drasticamente o tempo de compilação e eliminando poluição de macros e namespaces.
///   Wiki: https://en.cppreference.com/w/cpp/language/pimpl
/// - **Jolt Physics**:
///   Engine de física multicore de ponta projetada para jogos modernos (usada em títulos AAA como Horizon Forbidden West).
///   Documentação oficial: https://jrouwe.github.io/JoltPhysics/
class JoltPhysicsWorld final : public IRigidBodyWorld {
public:
    using BodyHandle = IRigidBodyWorld::BodyHandle;

    JoltPhysicsWorld();
    ~JoltPhysicsWorld() override;

    JoltPhysicsWorld(const JoltPhysicsWorld&) = delete;
    JoltPhysicsWorld& operator=(const JoltPhysicsWorld&) = delete;

    void step(float deltaSeconds) override;
    RaycastHit raycast(Vector3 origin, Vector3 direction, float distance) const override;

    bool createBox(
        BodyHandle& handle,
        Vector3 position,
        Vector3 halfExtent,
        bool dynamic = true,
        float restitution = 0.0F,
        float friction = 0.5F) override;
    bool createOrientedBox(
        BodyHandle& handle,
        Vector3 position,
        Vector3 halfExtent,
        Quaternion rotation,
        bool dynamic = false,
        float restitution = 0.0F,
        float friction = 0.5F) override;
    void destroyBody(BodyHandle handle) override;
    void setLinearVelocity(BodyHandle handle, Vector3 velocity) override;
    Vector3 bodyPosition(BodyHandle handle) const override;
    Vector3 bodyLinearVelocity(BodyHandle handle) const override;
    PhysicsMetrics metrics() const override;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nimbo::physics
