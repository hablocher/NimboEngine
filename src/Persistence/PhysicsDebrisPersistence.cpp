/** @file
 * @brief Serialização e restauração de corpos de detritos físicos. */
#include "nimbo/persistence/PhysicsDebrisPersistence.h"

#include <cmath>
#include <sstream>
#include <string>

namespace nimbo::persistence {

bool PhysicsDebrisPersistence::save(
    ISaveStore& saveStore,
    std::string_view slotKey,
    const physics::IRigidBodyWorld& physicsWorld,
    std::span<const std::span<const physics::IRigidBodyWorld::BodyHandle>> groups,
    std::span<const std::span<const bool>> activeGroups) {
    const std::size_t groupCount = std::min(groups.size(), activeGroups.size());
    std::ostringstream output;
    output << "NIMBO_JOLT_DEBRIS 1\n";

    for (std::size_t g = 0; g < groupCount; ++g) {
        const auto handles = groups[g];
        const auto active = activeGroups[g];
        const std::size_t fragmentCapacity = std::min(handles.size(), active.size());

        std::size_t activeCount = 0;
        for (std::size_t i = 0; i < fragmentCapacity; ++i) {
            if (active[i]) {
                ++activeCount;
            }
        }
        output << activeCount << '\n';

        for (std::size_t i = 0; i < fragmentCapacity; ++i) {
            if (!active[i]) {
                continue;
            }
            const auto pos = physicsWorld.bodyPosition(handles[i]);
            const auto vel = physicsWorld.bodyLinearVelocity(handles[i]);
            output << i << ' '
                   << pos.x << ' ' << pos.y << ' ' << pos.z << ' '
                   << vel.x << ' ' << vel.y << ' ' << vel.z << '\n';
        }
    }

    return saveStore.save(slotKey, output.str());
}

bool PhysicsDebrisPersistence::loadRecords(
    const ISaveStore& saveStore,
    std::string_view slotKey,
    std::size_t expectedGroupCount,
    std::size_t maxFragmentsPerGroup,
    std::vector<std::vector<SavedDebrisBodyRecord>>& outGroups) {
    outGroups.clear();
    outGroups.resize(expectedGroupCount);

    if (!saveStore.exists(slotKey)) {
        return true;
    }

    std::string data;
    if (!saveStore.load(slotKey, data)) {
        return false;
    }

    std::istringstream input(data);
    std::string header;
    int version = 0;
    if (!(input >> header >> version) || header != "NIMBO_JOLT_DEBRIS" || version != 1) {
        return false;
    }

    for (std::size_t g = 0; g < expectedGroupCount; ++g) {
        std::size_t count = 0;
        if (!(input >> count) || count > maxFragmentsPerGroup) {
            return false;
        }

        std::vector<bool> seen(maxFragmentsPerGroup, false);
        for (std::size_t i = 0; i < count; ++i) {
            SavedDebrisBodyRecord rec;
            if (!(input >> rec.index
                  >> rec.position.x >> rec.position.y >> rec.position.z
                  >> rec.velocity.x >> rec.velocity.y >> rec.velocity.z)
                || rec.index >= maxFragmentsPerGroup || seen[rec.index]
                || !std::isfinite(rec.position.x) || !std::isfinite(rec.position.y)
                || !std::isfinite(rec.position.z) || !std::isfinite(rec.velocity.x)
                || !std::isfinite(rec.velocity.y) || !std::isfinite(rec.velocity.z)) {
                return false;
            }
            seen[rec.index] = true;
            outGroups[g].push_back(rec);
        }
    }

    std::string trailing;
    if (input >> trailing) {
        return false;
    }

    return true;
}

bool PhysicsDebrisPersistence::spawnLoadedBodies(
    physics::IRigidBodyWorld& physicsWorld,
    const std::vector<SavedDebrisBodyRecord>& records,
    float restitution,
    float friction,
    physics::Vector3 halfExtent,
    std::span<physics::IRigidBodyWorld::BodyHandle> outHandles,
    std::span<bool> outActive) {
    for (const auto& rec : records) {
        if (rec.index >= outHandles.size() || rec.index >= outActive.size()) {
            return false;
        }
        auto& handle = outHandles[rec.index];
        if (!physicsWorld.createBox(
                handle,
                rec.position,
                halfExtent,
                true,
                restitution,
                friction)) {
            return false;
        }
        physicsWorld.setLinearVelocity(handle, rec.velocity);
        outActive[rec.index] = true;
    }
    return true;
}

} // namespace nimbo::persistence
