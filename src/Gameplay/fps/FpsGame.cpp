/**
 * @file
 * @brief Simulação FPS autoritativa: entrada, combate, alvos e persistência de estado.
 * @see https://gameprogrammingpatterns.com/game-loop.html
 */
#include "nimbo/gameplay/fps/FpsGame.h"
#include "nimbo/gameplay/fps/FpsCharacterController.h"
#include "nimbo/gameplay/fps/FpsProjectileController.h"

#include <algorithm>
#include <cmath>

namespace nimbo::gameplay::fps {
namespace {

constexpr float kDefaultGravity = 18.0F;
constexpr float kDefaultMoveSpeed = 6.0F;
constexpr float kHalfTurnRadians = 3.14159265F;
constexpr float kPitchLimitRadians = kHalfTurnRadians / 2.0F;
constexpr std::size_t kNpcCount = 4;
constexpr float kPlayerRadius = 0.4F;
constexpr float kPlayerHeight = 1.8F;
constexpr float kNpcHeight = 2.0F;
constexpr FlightProfile kDefaultFlightProfile{3.0F, 1.0F, 0.5F, 4.0F};
constexpr TeleportProfile kDefaultTeleportProfile{10.0F, 1.0F, 0.25F, 1.5F};

TraversalVector toTraversal(physics::Vector3 value) {
    return {value.x, value.y, value.z};
}

} // namespace

FpsGame::FpsGame() {
    reset();
}

FpsGame::FpsGame(const FpsGameConfig& config)
    : config_(config),
      flight_(config.flightProfile),
      teleport_(config.teleportProfile) {
    reset();
}

void FpsGame::update(float deltaSeconds, const InputSnapshot& input) {
    if (input.reset) {
        reset();
        return;
    }

    if (input.pause && !previousPause_) {
        paused_ = !paused_;
    }
    previousPause_ = input.pause;

    if (input.toggleBodyFollow && !previousToggleBodyFollow_) {
        player_.bodyFollowsView = !player_.bodyFollowsView;
        if (player_.bodyFollowsView) {
            player_.bodyYaw = player_.yaw;
        }
    }
    previousToggleBodyFollow_ = input.toggleBodyFollow;

    if (input.toggleJumpStrength && !previousToggleJumpStrength_) {
        player_.jumpStrength = nextJumpStrength(player_.jumpStrength);
    }
    previousToggleJumpStrength_ = input.toggleJumpStrength;

    if (paused_) {
        return;
    }

    const float frameTime = std::min(deltaSeconds, 0.1F);
    fireCooldown_ = std::max(0.0F, fireCooldown_ - frameTime);
    if (input.fire && !previousFire_ && fireCooldown_ <= 0.0F) {
        fire(weapon_);
    }
    previousFire_ = input.fire;

    const bool flightPermitted = flight_.canFlyAt(toTraversal(player_.position), flightZones_);
    if (input.toggleFlight && !previousToggleFlight_ && flight_.toggle(flightPermitted)) {
        player_.verticalVelocity = 0.0F;
    }
    previousToggleFlight_ = input.toggleFlight;

    teleport_.update(frameTime);
    if (input.teleport && !previousTeleport_) {
        requestTeleport();
    }
    previousTeleport_ = input.teleport;

    updateMovement(frameTime, input);
    updateProjectile(frameTime);
    for (std::size_t index = 0; index < kNpcCount; ++index) {
        targets_[index].update(frameTime);
        syncTarget(index);
    }
}

void FpsGame::fire(WeaponKind weapon) {
    ++shotSequence_;
    lastHitscanTarget_ = kNpcCount;
    weapon_ = weapon;
    fireCooldown_ = weapon == WeaponKind::Hitscan ? 0.2F : 0.5F;

    if (weapon == WeaponKind::Hitscan) {
        const std::size_t targetIndex = selectTarget();
        if (targetIndex < kNpcCount) {
            lastHitscanTarget_ = targetIndex;
            applyDamage(targetIndex, weaponProfileFor(weapon));
        }
        return;
    }

    const physics::Vector3 eyePos{player_.position.x, player_.position.y + 1.2F, player_.position.z};
    FpsProjectileController::calculateSpawnTransform(
        eyePos,
        player_.pitch,
        player_.yaw,
        0.4F,
        24.0F,
        projectile_.position,
        projectile_.velocity);
    projectile_.active = true;
}

void FpsGame::setWeapon(WeaponKind weapon) {
    weapon_ = weapon;
}

void FpsGame::setViewAngles(float yaw, float pitch) {
    player_.yaw = physics::normalizeYaw(yaw);
    const float pitchLimit = config_.pitchLimitRadians > 0.0F ? config_.pitchLimitRadians : kPitchLimitRadians;
    player_.pitch = std::clamp(pitch, -pitchLimit, pitchLimit);
    if (player_.bodyFollowsView) {
        player_.bodyYaw = player_.yaw;
    }
}

void FpsGame::setMovementBounds(physics::Vector3 minimum, physics::Vector3 maximum) {
    if (minimum.x > maximum.x || minimum.y > maximum.y || minimum.z > maximum.z) {
        return;
    }
    movementMinimum_ = minimum;
    movementMaximum_ = maximum;
    player_.position.x = std::clamp(player_.position.x, minimum.x, maximum.x);
    player_.position.z = std::clamp(player_.position.z, minimum.z, maximum.z);
}

void FpsGame::setExternalProjectilePhysics(bool enabled) {
    externalProjectilePhysics_ = enabled;
}

void FpsGame::resolveProjectileHit(std::size_t targetIndex) {
    if (!projectile_.active || targetIndex >= kNpcCount || !npcs_[targetIndex].alive) {
        return;
    }
    applyDamage(targetIndex, weaponProfileFor(WeaponKind::Projectile));
    projectile_.active = false;
}

void FpsGame::expireProjectile() {
    projectile_.active = false;
}

void FpsGame::reset() {
    player_ = {};
    player_.position = {0.0F, 0.0F, 5.0F};
    player_.yaw = 3.14159265F;
    player_.bodyYaw = player_.yaw;
    player_.maxStamina = config_.maxStamina > 0.0F ? config_.maxStamina : 100.0F;
    player_.stamina = player_.maxStamina;
    player_.sprinting = false;
    player_.staminaExhausted = false;

    if (!config_.targets.empty()) {
        for (std::size_t i = 0; i < kNpcCount; ++i) {
            if (i < config_.targets.size()) {
                npcs_[i] = config_.targets[i];
                targets_[i] = DestructibleObject(materialProfile(npcs_[i].material));
            }
        }
    } else {
        npcs_ = {};
        npcs_[0].position = {0.0F, 0.0F, -8.0F};
        npcs_[0].material = MaterialKind::Concrete;
        npcs_[0].collisionRadius = 0.75F;
        npcs_[1].position = {-4.0F, 0.0F, -12.0F};
        npcs_[1].material = MaterialKind::Wood;
        npcs_[1].collisionRadius = 0.65F;
        npcs_[2].position = {4.0F, 0.0F, -12.0F};
        npcs_[2].material = MaterialKind::Metal;
        npcs_[2].collisionRadius = 0.8F;
        npcs_[3].position = {0.0F, 0.0F, -17.0F};
        npcs_[3].material = MaterialKind::Glass;
        npcs_[3].collisionRadius = 0.55F;

        targets_[0] = DestructibleObject(materialProfile(MaterialKind::Concrete));
        targets_[1] = DestructibleObject(materialProfile(MaterialKind::Wood));
        targets_[2] = DestructibleObject(materialProfile(MaterialKind::Metal));
        targets_[3] = DestructibleObject(materialProfile(MaterialKind::Glass));
    }

    for (std::size_t index = 0; index < kNpcCount; ++index) {
        targets_[index].reset();
        npcs_[index].health = targets_[index].health();
        npcs_[index].alive = true;
    }

    projectile_ = {};
    weapon_ = WeaponKind::Hitscan;
    paused_ = false;
    previousFire_ = false;
    previousPause_ = false;
    previousToggleBodyFollow_ = false;
    previousToggleJumpStrength_ = false;
    previousToggleFlight_ = false;
    previousTeleport_ = false;
    flight_.reset();
    teleport_.reset();
    ladder_.detach();
    lastTeleport_ = {};
    flightZones_.clear();
    fireCooldown_ = 0.0F;
    shotSequence_ = 0;
    lastHitscanTarget_ = kNpcCount;
    destructionEventBuffer_.clear();
}

void FpsGame::setPlayerSpawn(physics::Vector3 position, float yaw) {
    player_.position = position;
    player_.yaw = physics::normalizeYaw(yaw);
    player_.bodyYaw = player_.yaw;
}

void FpsGame::setNpcSpawn(std::size_t index, physics::Vector3 position) {
    if (index < kNpcCount) {
        npcs_[index].position = position;
    }
}

void FpsGame::damagePlayer(float amount) {
    if (amount <= 0.0F) return;
    player_.health = std::max(0.0F, player_.health - amount);
}

bool FpsGame::isPlayerDead() const noexcept {
    return player_.health <= 0.0F;
}

const PlayerState& FpsGame::player() const noexcept {
    return player_;
}

const TrainingNpcState& FpsGame::trainingNpc() const noexcept {
    return npcs_[0];
}

const std::array<TrainingNpcState, 4>& FpsGame::npcs() const noexcept {
    return npcs_;
}

const ProjectileState& FpsGame::projectile() const noexcept {
    return projectile_;
}

WeaponKind FpsGame::weapon() const noexcept {
    return weapon_;
}

JumpStrength FpsGame::jumpStrength() const noexcept {
    return player_.jumpStrength;
}

bool FpsGame::paused() const noexcept {
    return paused_;
}

DestructionState FpsGame::targetDestructionState() const {
    return targets_[0].state();
}

std::uint32_t FpsGame::targetFragmentsCreated() const {
    return targets_[0].fragmentsCreated();
}

DestructionState FpsGame::targetDestructionState(std::size_t targetIndex) const {
    return targetIndex < kNpcCount ? targets_[targetIndex].state() : DestructionState::Intact;
}

std::uint32_t FpsGame::targetFragmentsCreated(std::size_t targetIndex) const {
    return targetIndex < kNpcCount ? targets_[targetIndex].fragmentsCreated() : 0;
}

float FpsGame::targetDebrisElapsedSeconds(std::size_t targetIndex) const {
    return targetIndex < kNpcCount ? targets_[targetIndex].debrisElapsedSeconds() : 0.0F;
}

const std::optional<DestructionEvent>& FpsGame::lastDestructionEvent() const noexcept {
    return destructionEventBuffer_.lastEvent();
}

const std::deque<DestructionEvent>& FpsGame::destructionEvents() const noexcept {
    return destructionEventBuffer_.events();
}

std::vector<DestructionEvent> FpsGame::destructionEventsSince(std::uint64_t sequence) const {
    return destructionEventBuffer_.eventsSince(sequence);
}

std::uint64_t FpsGame::shotSequence() const noexcept {
    return shotSequence_;
}

std::size_t FpsGame::lastHitscanTarget() const noexcept {
    return lastHitscanTarget_;
}

const FlightController& FpsGame::flight() const noexcept {
    return flight_;
}

const TeleportController& FpsGame::teleport() const noexcept {
    return teleport_;
}

const TeleportResult& FpsGame::lastTeleport() const noexcept {
    return lastTeleport_;
}

std::uint64_t FpsGame::teleportSequence() const noexcept {
    return teleportSequence_;
}

float FpsGame::flightCeiling() const {
    return movementMaximum_.y;
}

void FpsGame::addFlightZone(FlightZone zone) {
    flightZones_.push_back(zone);
}

void FpsGame::clearFlightZones() {
    flightZones_.clear();
}

std::span<const FlightZone> FpsGame::flightZones() const noexcept {
    return flightZones_;
}

bool FpsGame::isFlightAllowedAt(physics::Vector3 position) const {
    return flight_.canFlyAt(toTraversal(position), flightZones_);
}

void FpsGame::setStaticEnvironment(
    std::vector<TraversalBox> boxes,
    std::vector<TraversalRamp> ramps,
    std::vector<LadderZone> ladders) {
    worldBoxes_ = std::move(boxes);
    worldRamps_ = std::move(ramps);
    worldLadders_ = std::move(ladders);
}

const LadderController& FpsGame::ladder() const noexcept {
    return ladder_;
}

LadderController& FpsGame::ladder() noexcept {
    return ladder_;
}

const std::vector<TraversalBox>& FpsGame::worldBoxes() const noexcept {
    return worldBoxes_;
}

const std::vector<TraversalRamp>& FpsGame::worldRamps() const noexcept {
    return worldRamps_;
}

const std::vector<LadderZone>& FpsGame::worldLadders() const noexcept {
    return worldLadders_;
}

FpsGameSnapshot FpsGame::snapshot() const {
    FpsGameSnapshot snapshot;
    snapshot.player = player_;
    snapshot.weapon = weapon_;
    snapshot.paused = paused_;
    snapshot.traversal = {flight_.active(), flight_.energy(), teleport_.cooldownRemaining()};
    for (std::size_t index = 0; index < kNpcCount; ++index) {
        snapshot.targets[index] = {
            targets_[index].health(),
            targets_[index].state(),
            targets_[index].fragmentsCreated(),
            targets_[index].debrisTimeRemaining(),
            targets_[index].debrisElapsedSeconds()};
    }
    return snapshot;
}

bool FpsGame::restore(const FpsGameSnapshot& snapshot) {
    if (!std::isfinite(snapshot.player.position.x) || !std::isfinite(snapshot.player.position.y)
        || !std::isfinite(snapshot.player.position.z) || !std::isfinite(snapshot.player.yaw)
        || !std::isfinite(snapshot.player.pitch) || !std::isfinite(snapshot.player.bodyYaw)
        || !std::isfinite(snapshot.player.verticalVelocity)
        || !std::isfinite(snapshot.player.health) || !std::isfinite(snapshot.player.ammo)
        || snapshot.player.health < 0.0F || snapshot.player.health > 100.0F
        || snapshot.player.ammo < 0.0F
        || static_cast<std::size_t>(snapshot.player.jumpStrength) > static_cast<std::size_t>(JumpStrength::Strong)
        || (snapshot.weapon != WeaponKind::Hitscan
            && snapshot.weapon != WeaponKind::Projectile)) {
        return false;
    }

    FlightController restoredFlight = flight_;
    TeleportController restoredTeleport = teleport_;
    if (!restoredFlight.restore(
            snapshot.traversal.flightActive, snapshot.traversal.flightEnergy)
        || !restoredTeleport.restore(snapshot.traversal.teleportCooldown)) {
        return false;
    }

    const FpsGameSnapshot previous = this->snapshot();
    for (std::size_t index = 0; index < kNpcCount; ++index) {
        const auto& target = snapshot.targets[index];
        if (!targets_[index].restore(
                target.health,
                target.state,
                target.fragmentsCreated,
                target.debrisTimeRemaining,
                target.debrisElapsedSeconds)) {
            for (std::size_t rollbackIndex = 0; rollbackIndex < index; ++rollbackIndex) {
                const auto& previousTarget = previous.targets[rollbackIndex];
                targets_[rollbackIndex].restore(
                    previousTarget.health,
                    previousTarget.state,
                    previousTarget.fragmentsCreated,
                    previousTarget.debrisTimeRemaining,
                    previousTarget.debrisElapsedSeconds);
            }
            return false;
        }
    }

    player_ = snapshot.player;
    player_.yaw = physics::normalizeYaw(player_.yaw);
    const float pitchLimit = config_.pitchLimitRadians > 0.0F ? config_.pitchLimitRadians : kPitchLimitRadians;
    player_.pitch = std::clamp(player_.pitch, -pitchLimit, pitchLimit);
    player_.bodyYaw = physics::normalizeYaw(player_.bodyYaw);
    weapon_ = snapshot.weapon;
    paused_ = snapshot.paused;
    previousFire_ = false;
    previousPause_ = false;
    previousToggleBodyFollow_ = false;
    previousToggleJumpStrength_ = false;
    previousToggleFlight_ = false;
    previousTeleport_ = false;
    flight_ = restoredFlight;
    teleport_ = restoredTeleport;
    lastTeleport_ = {};
    fireCooldown_ = 0.0F;
    projectile_ = {};
    lastHitscanTarget_ = kNpcCount;
    destructionEventBuffer_.clear();
    for (std::size_t index = 0; index < kNpcCount; ++index) {
        syncTarget(index);
    }
    return true;
}

void FpsGame::updateMovement(float deltaSeconds, const InputSnapshot& input) {
    const float maxStam = config_.maxStamina > 0.0F ? config_.maxStamina : 100.0F;
    const float drainRate = config_.staminaDrainPerSecond > 0.0F ? config_.staminaDrainPerSecond : 25.0F;
    const float rechargeRate = config_.staminaRechargePerSecond > 0.0F ? config_.staminaRechargePerSecond : 18.0F;
    const float sprintMult = config_.sprintSpeedMultiplier > 1.0F ? config_.sprintSpeedMultiplier : 1.65F;

    player_.maxStamina = maxStam;

    const bool hasMoveInput = input.moveForward || input.moveBackward || input.moveLeft || input.moveRight;
    const bool canAttemptSprint = input.sprint && hasMoveInput && !input.crouch && !ladder_.onLadder() && !flight_.active();

    if (!input.sprint && player_.stamina > 0.0F) {
        player_.staminaExhausted = false;
    }

    if (canAttemptSprint && !player_.staminaExhausted && player_.stamina > 0.0F) {
        player_.sprinting = true;
        player_.stamina = std::max(0.0F, player_.stamina - drainRate * deltaSeconds);
        if (player_.stamina <= 0.0F) {
            player_.stamina = 0.0F;
            player_.sprinting = false;
            player_.staminaExhausted = true;
        }
    } else {
        player_.sprinting = false;
        // Recarrega estamina a uma taxa definida pelo jogo enquanto anda ou não está correndo
        if (player_.stamina < maxStam) {
            player_.stamina = std::min(maxStam, player_.stamina + rechargeRate * deltaSeconds);
            if (player_.stamina >= maxStam) {
                player_.staminaExhausted = false;
            }
        }
    }

    const FpsLocomotionInput locoInput{
        input.moveForward,
        input.moveBackward,
        input.moveLeft,
        input.moveRight,
        input.jump,
        input.descend,
        player_.sprinting,
        input.crouch
    };

    const float gravityVal = config_.gravity > 0.0F ? config_.gravity : kDefaultGravity;
    const float moveSpeedVal = config_.moveSpeed > 0.0F ? config_.moveSpeed : kDefaultMoveSpeed;
    const float pRadius = config_.playerRadius > 0.0F ? config_.playerRadius : kPlayerRadius;
    const float pHeight = config_.playerHeight > 0.0F ? config_.playerHeight : kPlayerHeight;

    const FpsMovementEnvironment env{
        movementMinimum_,
        movementMaximum_,
        worldBoxes_,
        worldRamps_,
        worldLadders_,
        flightZones_,
        0.40F,
        pRadius,
        pHeight,
        gravityVal,
        moveSpeedVal,
        sprintMult
    };

    FpsCharacterController::updateMovement(
        deltaSeconds,
        locoInput,
        env,
        ladder_,
        flight_,
        player_.position,
        player_.verticalVelocity,
        player_.grounded,
        player_.crouching,
        player_.yaw,
        player_.bodyYaw,
        player_.jumpStrength);
}

void FpsGame::requestTeleport() {
    std::array<TraversalCylinder, kNpcCount> obstacles{};
    std::size_t obstacleCount = 0;
    const float nHeight = config_.npcHeight > 0.0F ? config_.npcHeight : kNpcHeight;
    for (const TrainingNpcState& npc : npcs_) {
        if (npc.alive) {
            obstacles[obstacleCount++] =
                {toTraversal(npc.position), npc.collisionRadius, nHeight};
        }
    }

    const float pRadius = config_.playerRadius > 0.0F ? config_.playerRadius : kPlayerRadius;
    const float pHeight = config_.playerHeight > 0.0F ? config_.playerHeight : kPlayerHeight;

    const FpsCharacterController::TeleportParams params{
        player_.position,
        player_.yaw,
        player_.pitch,
        flight_.active(),
        movementMinimum_,
        movementMaximum_,
        flightCeiling(),
        pRadius,
        pHeight,
        std::span<const TraversalCylinder>(obstacles.data(), obstacleCount)
    };

    lastTeleport_ = FpsCharacterController::executeTeleport(
        teleport_,
        params,
        player_.position,
        player_.verticalVelocity,
        player_.grounded);

    if (lastTeleport_.accepted) {
        ++teleportSequence_;
    }
}

void FpsGame::updateProjectile(float deltaSeconds) {
    if (!projectile_.active || externalProjectilePhysics_) {
        return;
    }

    projectile_.position = projectile_.position + projectile_.velocity * deltaSeconds;
    const float nHeight = config_.npcHeight > 0.0F ? config_.npcHeight : kNpcHeight;
    std::array<TargetCylinder, kNpcCount> targets{};
    for (std::size_t index = 0; index < kNpcCount; ++index) {
        targets[index] = {npcs_[index].position, npcs_[index].collisionRadius, nHeight, npcs_[index].alive};
    }

    const std::size_t hitIndex = FpsProjectileController::checkCylinderHit(projectile_.position, targets, 0.2F);
    if (hitIndex < kNpcCount) {
        applyDamage(hitIndex, weaponProfileFor(WeaponKind::Projectile));
        projectile_.active = false;
        return;
    }

    if (projectile_.position.distanceSquared(player_.position) > 2500.0F) {
        projectile_.active = false;
    }
}

void FpsGame::applyDamage(std::size_t targetIndex, const WeaponProfile& weapon) {
    if (targetIndex >= kNpcCount || !npcs_[targetIndex].alive) {
        return;
    }
    const DamageResult result = targets_[targetIndex].applyDamage(weapon);
    if (result.accepted) {
        DestructionEvent event{
            ++destructionEventSequence_,
            static_cast<std::uint32_t>(targetIndex),
            npcs_[targetIndex].material,
            weapon.damageType,
            result.previousState,
            result.state,
            result.fragmentsCreated,
            targets_[targetIndex].material().impactSound,
            targets_[targetIndex].material().destructionSound,
            targets_[targetIndex].material().impactEffect,
            targets_[targetIndex].material().destructionEffect};
        destructionEventBuffer_.push(event);
    }
    syncTarget(targetIndex);
}

std::size_t FpsGame::selectTarget() const {
    const float nHeight = config_.npcHeight > 0.0F ? config_.npcHeight : kNpcHeight;
    std::array<TargetCylinder, kNpcCount> targets{};
    for (std::size_t index = 0; index < kNpcCount; ++index) {
        targets[index] = {npcs_[index].position, npcs_[index].collisionRadius, nHeight, npcs_[index].alive};
    }
    return FpsProjectileController::selectHitscanCylinder(player_.position, player_.yaw, targets);
}

void FpsGame::syncTarget(std::size_t targetIndex) {
    npcs_[targetIndex].health = targets_[targetIndex].health();
    npcs_[targetIndex].alive =
        targets_[targetIndex].state() != DestructionState::Destroyed
        && targets_[targetIndex].state() != DestructionState::Debris;
}

} // namespace nimbo::gameplay::fps
