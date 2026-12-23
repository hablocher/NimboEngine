/** @file
 * @brief Máquina de estados e perfis de destruição por material. */
#include "nimbo/gameplay/Destruction.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace nimbo::gameplay {
namespace {

constexpr std::size_t indexOf(DamageType type) {
    return static_cast<std::size_t>(type);
}

DestructionState stateForHealth(const MaterialProfile& profile, float health) {
    if (health <= 0.0F) {
        return DestructionState::Destroyed;
    }
    const float ratio = health / profile.maximumHealth;
    if (ratio <= profile.fracturedThreshold) {
        return DestructionState::Fractured;
    }
    if (ratio <= profile.damagedThreshold) {
        return DestructionState::Damaged;
    }
    return DestructionState::Intact;
}

} // namespace

MaterialProfile materialProfile(MaterialKind material) {
    MaterialProfile profile;
    profile.kind = material;
    switch (material) {
    case MaterialKind::Concrete:
        profile.maximumHealth = 100.0F;
        profile.resistance = {0.0F, 0.0F, 10.0F};
        profile.maximumFragments = 8;
        profile.fragmentLifetimeSeconds = 4.0F;
        profile.fragmentScale = 0.22F;
        profile.fragmentRestitution = 0.08F;
        profile.impactSound = "impact.concrete";
        profile.destructionSound = "destruction.concrete";
        profile.impactEffect = "impact.dust";
        profile.destructionEffect = "debris.concrete";
        break;
    case MaterialKind::Wood:
        profile.maximumHealth = 70.0F;
        profile.resistance = {2.0F, 0.0F, 12.0F};
        profile.maximumFragments = 12;
        profile.fragmentLifetimeSeconds = 3.0F;
        profile.fragmentScale = 0.22F;
        profile.fragmentRestitution = 0.25F;
        profile.impactSound = "impact.wood";
        profile.destructionSound = "destruction.wood";
        profile.impactEffect = "impact.splinters";
        profile.destructionEffect = "debris.wood";
        break;
    case MaterialKind::Metal:
        profile.maximumHealth = 140.0F;
        profile.resistance = {15.0F, 10.0F, 5.0F};
        profile.maximumFragments = 6;
        profile.fragmentLifetimeSeconds = 5.0F;
        profile.fragmentScale = 0.3F;
        profile.fragmentRestitution = 0.55F;
        profile.impactSound = "impact.metal";
        profile.destructionSound = "destruction.metal";
        profile.impactEffect = "impact.sparks";
        profile.destructionEffect = "debris.metal";
        break;
    case MaterialKind::Glass:
        profile.maximumHealth = 35.0F;
        profile.resistance = {0.0F, 0.0F, 0.0F};
        profile.maximumFragments = 20;
        profile.fragmentLifetimeSeconds = 2.0F;
        profile.fragmentScale = 0.12F;
        profile.fragmentRestitution = 0.38F;
        profile.impactSound = "impact.glass";
        profile.destructionSound = "destruction.glass";
        profile.impactEffect = "impact.shards";
        profile.destructionEffect = "debris.glass";
        break;
    }
    return profile;
}

DestructibleObject::DestructibleObject(MaterialProfile profile)
    : profile_(std::move(profile))
    , health_(profile_.maximumHealth) {
}

DamageResult DestructibleObject::applyDamage(const WeaponProfile& weapon) {
    DamageResult result;
    result.previousState = state_;
    result.state = state_;
    if (state_ == DestructionState::Destroyed || state_ == DestructionState::Debris) {
        return result;
    }

    const float baseResistance = profile_.resistance[indexOf(weapon.damageType)];
    const float resistanceAfterPenetration =
        std::max(0.0F, baseResistance - weapon.penetration);
    const float resistanceAfterArea =
        resistanceAfterPenetration / std::max(1.0F, 1.0F + weapon.area);
    const float damage = std::max(0.0F, weapon.energy - resistanceAfterArea);
    if (damage <= 0.0F) {
        return result;
    }

    result.accepted = true;
    result.damage = damage;
    health_ = std::max(0.0F, health_ - damage);
    state_ = stateForHealth(profile_, health_);
    result.state = state_;

    if (state_ == DestructionState::Destroyed) {
        fragmentsCreated_ = std::min(
            profile_.maximumFragments,
            static_cast<std::uint32_t>(std::ceil(weapon.energy / 10.0F)));
        debrisTimeRemaining_ = profile_.fragmentLifetimeSeconds;
        debrisElapsedSeconds_ = 0.0F;
        result.fragmentsCreated = fragmentsCreated_;
    }
    return result;
}

void DestructibleObject::update(float deltaSeconds) {
    if (state_ != DestructionState::Destroyed) {
        return;
    }
    debrisTimeRemaining_ = std::max(0.0F, debrisTimeRemaining_ - std::max(0.0F, deltaSeconds));
    debrisElapsedSeconds_ += std::max(0.0F, deltaSeconds);
    if (debrisTimeRemaining_ <= 0.0F) {
        state_ = DestructionState::Debris;
    }
}

void DestructibleObject::reset() {
    health_ = profile_.maximumHealth;
    state_ = DestructionState::Intact;
    fragmentsCreated_ = 0;
    debrisTimeRemaining_ = 0.0F;
    debrisElapsedSeconds_ = 0.0F;
}

bool DestructibleObject::restore(
    float health,
    DestructionState state,
    std::uint32_t fragmentsCreated,
    float debrisTimeRemaining,
    float debrisElapsedSeconds) {
    if (!std::isfinite(health) || !std::isfinite(debrisTimeRemaining)
        || !std::isfinite(debrisElapsedSeconds) || health < 0.0F
        || health > profile_.maximumHealth || fragmentsCreated > profile_.maximumFragments
        || debrisTimeRemaining < 0.0F || debrisElapsedSeconds < 0.0F) {
        return false;
    }
    if (state == DestructionState::Intact && fragmentsCreated != 0) {
        return false;
    }
    if (state != DestructionState::Destroyed && state != DestructionState::Debris
        && debrisElapsedSeconds != 0.0F) {
        return false;
    }

    health_ = health;
    state_ = state;
    fragmentsCreated_ = fragmentsCreated;
    debrisTimeRemaining_ = debrisTimeRemaining;
    debrisElapsedSeconds_ = debrisElapsedSeconds;
    return true;
}

const MaterialProfile& DestructibleObject::material() const {
    return profile_;
}

float DestructibleObject::health() const {
    return health_;
}

DestructionState DestructibleObject::state() const {
    return state_;
}

std::uint32_t DestructibleObject::fragmentsCreated() const {
    return fragmentsCreated_;
}

float DestructibleObject::debrisTimeRemaining() const {
    return debrisTimeRemaining_;
}

float DestructibleObject::debrisElapsedSeconds() const {
    return debrisElapsedSeconds_;
}

} // namespace nimbo::gameplay
