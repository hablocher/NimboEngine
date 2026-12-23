#pragma once

#include "nimbo/persistence/Persistence.h"
#include "nimbo/physics/RigidBodyWorld.h"

#include <cstddef>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

namespace nimbo::persistence {

/// Registro atômico serializado de um fragmento ou corpo de detrito físico.
struct SavedDebrisBodyRecord {
    std::size_t index{0};
    physics::Vector3 position{};
    physics::Vector3 velocity{};
};

/// Persistência genérica de corpos rígidos de detritos físicos em arquivo.
class PhysicsDebrisPersistence {
public:
    static constexpr std::string_view kDefaultSlot = "default-physics";

    /// Serializa grupos de corpos rígidos de detritos com suas posições e velocidades lineares.
    static bool save(
        ISaveStore& saveStore,
        std::string_view slotKey,
        const physics::IRigidBodyWorld& physicsWorld,
        std::span<const std::span<const physics::IRigidBodyWorld::BodyHandle>> groups,
        std::span<const std::span<const bool>> activeGroups);

    /// Desserializa e valida a sanidade numérica dos registros de detritos gravados no store.
    static bool loadRecords(
        const ISaveStore& saveStore,
        std::string_view slotKey,
        std::size_t expectedGroupCount,
        std::size_t maxFragmentsPerGroup,
        std::vector<std::vector<SavedDebrisBodyRecord>>& outGroups);

    /// Reinstancia os corpos físicos no IRigidBodyWorld a partir dos registros desserializados.
    static bool spawnLoadedBodies(
        physics::IRigidBodyWorld& physicsWorld,
        const std::vector<SavedDebrisBodyRecord>& records,
        float restitution,
        float friction,
        physics::Vector3 halfExtent,
        std::span<physics::IRigidBodyWorld::BodyHandle> outHandles,
        std::span<bool> outActive);
};

} // namespace nimbo::persistence
