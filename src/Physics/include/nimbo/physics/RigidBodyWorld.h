#pragma once

#include "nimbo/physics/Physics.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

namespace nimbo::physics {

/// Métricas de ocupação do mundo físico.
struct PhysicsMetrics {
    std::size_t activeBodies{0};
    std::size_t dynamicBodies{0};
};

/// Contrato de mundo de corpos rígidos independente do backend físico.
/// Jogos dependem apenas desta interface; a implementação concreta (Jolt)
/// é escolhida pela fábrica `createDefaultRigidBodyWorld()`.
class IRigidBodyWorld : public IPhysicsWorld {
public:
    /// Identificador opaco de um corpo rígido no backend.
    using BodyHandle = std::uint32_t;

    /// Cria caixa axial e retorna seu handle; pode ser estática ou dinâmica.
    virtual bool createBox(
        BodyHandle& handle,
        Vector3 position,
        Vector3 halfExtent,
        bool dynamic = true,
        float restitution = 0.0F,
        float friction = 0.5F) = 0;
    /// Cria caixa com rotação explícita, útil para obstáculos orientados.
    virtual bool createOrientedBox(
        BodyHandle& handle,
        Vector3 position,
        Vector3 halfExtent,
        Quaternion rotation,
        bool dynamic = false,
        float restitution = 0.0F,
        float friction = 0.5F) = 0;
    /// Remove o corpo e invalida seu handle.
    virtual void destroyBody(BodyHandle handle) = 0;
    /// Define velocidade linear de um corpo dinâmico.
    virtual void setLinearVelocity(BodyHandle handle, Vector3 velocity) = 0;
    /// Retorna a posição atual do corpo.
    virtual Vector3 bodyPosition(BodyHandle handle) const = 0;
    /// Retorna a velocidade linear atual do corpo.
    virtual Vector3 bodyLinearVelocity(BodyHandle handle) const = 0;
    /// Retorna métricas de corpos ativos e dinâmicos.
    virtual PhysicsMetrics metrics() const = 0;
};

/// Cria o mundo físico padrão da engine (atualmente Jolt Physics).
std::unique_ptr<IRigidBodyWorld> createDefaultRigidBodyWorld();
/// Registra uma fábrica alternativa de mundo físico.
void setDefaultPhysicsFactory(std::function<std::unique_ptr<IRigidBodyWorld>()> factory);

} // namespace nimbo::physics
