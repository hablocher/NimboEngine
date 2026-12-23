/** @file
 * @brief Orquestração de detritos e orçamento visual de fragmentos. */
#include "nimbo/gameplay/DebrisManager.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace nimbo::gameplay {

physics::Vector3 DebrisManager::fragmentOffset(std::size_t index) noexcept {
    constexpr std::array<physics::Vector3, 8> initialOffsets{
        physics::Vector3{-0.7F, 0.5F, -0.5F},
        physics::Vector3{0.6F, 0.8F, -0.3F},
        physics::Vector3{-0.4F, 1.2F, 0.4F},
        physics::Vector3{0.5F, 1.4F, 0.5F},
        physics::Vector3{-0.8F, 1.7F, 0.2F},
        physics::Vector3{0.8F, 1.9F, -0.6F},
        physics::Vector3{-0.2F, 2.1F, -0.7F},
        physics::Vector3{0.2F, 0.3F, 0.7F}};

    if (index < initialOffsets.size()) {
        return initialOffsets[index];
    }
    const float normalized = static_cast<float>(index - initialOffsets.size());
    return physics::Vector3{
        -0.9F + std::fmod(normalized * 0.47F, 1.8F),
        0.4F + std::fmod(normalized * 0.31F, 1.8F),
        -0.8F + std::fmod(normalized * 0.63F, 1.6F)};
}

physics::Vector3 DebrisManager::fragmentVelocity(std::size_t index) noexcept {
    constexpr std::array<physics::Vector3, 8> initialVelocities{
        physics::Vector3{-0.7F, 3.2F, -0.3F},
        physics::Vector3{0.5F, 3.8F, -0.2F},
        physics::Vector3{-0.3F, 4.2F, 0.4F},
        physics::Vector3{0.6F, 3.5F, 0.5F},
        physics::Vector3{-0.8F, 4.6F, 0.2F},
        physics::Vector3{0.7F, 4.0F, -0.6F},
        physics::Vector3{-0.2F, 4.4F, -0.7F},
        physics::Vector3{0.2F, 2.8F, 0.7F}};

    if (index < initialVelocities.size()) {
        return initialVelocities[index];
    }
    const float normalized = static_cast<float>(index - initialVelocities.size());
    return physics::Vector3{
        -0.9F + std::fmod(normalized * 0.61F, 1.8F),
        2.8F + std::fmod(normalized * 0.37F, 2.0F),
        -0.7F + std::fmod(normalized * 0.53F, 1.4F)};
}

void DebrisManager::spawnDebrisBodies(
    physics::IRigidBodyWorld& world,
    const physics::Vector3& origin,
    MaterialKind material,
    std::uint32_t count,
    std::span<physics::IRigidBodyWorld::BodyHandle> outBodies,
    std::span<bool> outActive) {
    const auto available = std::min({static_cast<std::size_t>(count), outBodies.size(), outActive.size()});
    const float restitution = materialProfile(material).fragmentRestitution;

    for (std::size_t i = 0; i < available; ++i) {
        const auto offset = fragmentOffset(i);
        const auto velocity = fragmentVelocity(i);
        auto& handle = outBodies[i];

        if (world.createBox(
                handle,
                {origin.x + offset.x, offset.y, origin.z + offset.z},
                {0.12F, 0.12F, 0.12F},
                true,
                restitution,
                0.65F)) {
            world.setLinearVelocity(handle, {velocity.x, velocity.y, velocity.z});
            outActive[i] = true;
        }
    }
}

void DebrisManager::clearDebrisBodies(
    physics::IRigidBodyWorld& world,
    std::span<physics::IRigidBodyWorld::BodyHandle> bodies,
    std::span<bool> active) {
    const auto count = std::min(bodies.size(), active.size());
    for (std::size_t i = 0; i < count; ++i) {
        if (active[i]) {
            world.destroyBody(bodies[i]);
            bodies[i] = 0;
            active[i] = false;
        }
    }
}

void DebrisManager::updateDebrisVisuals(
    const physics::IRigidBodyWorld& world,
    const physics::Vector3& origin,
    std::span<const physics::IRigidBodyWorld::BodyHandle> bodies,
    std::span<const bool> active,
    std::span<renderer::ISceneNode*> nodes,
    std::size_t& inOutVisibleCount,
    std::size_t maxBudget,
    bool showDebris,
    std::uint32_t fragmentCount) {
    const auto count = std::min({bodies.size(), active.size(), nodes.size()});

    for (std::size_t i = 0; i < count; ++i) {
        auto* node = nodes[i];
        if (!node) continue;

        const bool withinBudget = inOutVisibleCount < maxBudget;
        const bool visible = showDebris && i < fragmentCount && withinBudget && active[i];
        node->setVisible(visible);

        if (visible) {
            ++inOutVisibleCount;
            const auto bodyPos = world.bodyPosition(bodies[i]);
            node->setPosition(
                bodyPos.x,
                origin.y + 0.2F + bodyPos.y,
                bodyPos.z);
        }
    }
}

} // namespace nimbo::gameplay
