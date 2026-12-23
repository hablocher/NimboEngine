#pragma once

#include "nimbo/gameplay/Destruction.h"
#include "nimbo/physics/RigidBodyWorld.h"
#include "nimbo/renderer/ISceneNode.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace nimbo::gameplay {

/// Gerenciador agnóstico de fragmentos e detritos físicos resultantes de destruição de materiais.
class DebrisManager {
public:
    /// Calcula offset inicial relativo para o fragmento de índice dado.
    static physics::Vector3 fragmentOffset(std::size_t index) noexcept;

    /// Calcula vetor de velocidade inicial com dispersão radial para o fragmento.
    static physics::Vector3 fragmentVelocity(std::size_t index) noexcept;

    /// Instancia corpos rígidos físicos para os fragmentos no mundo de física.
    static void spawnDebrisBodies(
        physics::IRigidBodyWorld& world,
        const physics::Vector3& origin,
        MaterialKind material,
        std::uint32_t count,
        std::span<physics::IRigidBodyWorld::BodyHandle> outBodies,
        std::span<bool> outActive);

    /// Destrói os corpos rígidos físicos ativos no mundo de física.
    static void clearDebrisBodies(
        physics::IRigidBodyWorld& world,
        std::span<physics::IRigidBodyWorld::BodyHandle> bodies,
        std::span<bool> active);

    /// Sincroniza transformações dos corpos físicos para os nós de cena visuais, respeitando o limite de budget.
    static void updateDebrisVisuals(
        const physics::IRigidBodyWorld& world,
        const physics::Vector3& origin,
        std::span<const physics::IRigidBodyWorld::BodyHandle> bodies,
        std::span<const bool> active,
        std::span<renderer::ISceneNode*> nodes,
        std::size_t& inOutVisibleCount,
        std::size_t maxBudget,
        bool showDebris,
        std::uint32_t fragmentCount);

    /// Conta a quantidade de corpos físicos de detritos atualmente ativos em múltiplos grupos.
    template <std::size_t N, std::size_t M>
    static std::size_t countActiveDebris(const std::array<std::array<bool, M>, N>& activeGroups) noexcept {
        std::size_t total = 0;
        for (const auto& group : activeGroups) {
            for (bool active : group) {
                if (active) {
                    ++total;
                }
            }
        }
        return total;
    }

    /// Sincroniza o ciclo de vida completo de fragmentos físicos e visuais de um alvo:
    /// instancia corpos caso destruído, limpa quando restaurado e atualiza nós visuais com budget.
    static void syncTargetDebris(
        physics::IRigidBodyWorld& world,
        const physics::Vector3& origin,
        MaterialKind material,
        bool showDebris,
        std::uint32_t fragmentCount,
        bool& inOutInitialized,
        std::span<physics::IRigidBodyWorld::BodyHandle> bodies,
        std::span<bool> active,
        std::span<renderer::ISceneNode*> nodes,
        std::size_t& inOutVisibleCount,
        std::size_t maxBudget) {
        if (!showDebris) {
            clearDebrisBodies(world, bodies, active);
            inOutInitialized = false;
        } else if (!inOutInitialized) {
            clearDebrisBodies(world, bodies, active);
            spawnDebrisBodies(world, origin, material, fragmentCount, bodies, active);
            inOutInitialized = true;
        }
        updateDebrisVisuals(
            world,
            origin,
            bodies,
            active,
            nodes,
            inOutVisibleCount,
            maxBudget,
            showDebris,
            fragmentCount);
    }
};

} // namespace nimbo::gameplay
