/**
 * @file
 * @brief Travessia cinemática, rampas, escadas e colisão planar.
 * @see https://en.wikipedia.org/wiki/Kinematics
 */
#include "nimbo/gameplay/Traversal.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace nimbo::gameplay {
namespace {

constexpr float kBoundsTolerance = 0.0001F;
constexpr float kMinimumDirectionLength = 0.0001F;

bool finite(TraversalVector value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

TraversalVector pointAlong(TraversalVector origin, TraversalVector direction, float distance) {
    return {
        origin.x + direction.x * distance,
        origin.y + direction.y * distance,
        origin.z + direction.z * distance};
}

bool validProfile(const TeleportProfile& profile) {
    return std::isfinite(profile.maximumRange) && std::isfinite(profile.minimumRange)
        && std::isfinite(profile.stepDistance) && std::isfinite(profile.cooldownSeconds)
        && profile.stepDistance > 0.0F && profile.minimumRange >= 0.0F
        && profile.maximumRange >= profile.minimumRange && profile.cooldownSeconds >= 0.0F;
}

constexpr std::array<JumpProfile, 3> kJumpProfiles{{
    {JumpStrength::Weak, 5.0F},
    {JumpStrength::Medium, 7.0F},
    {JumpStrength::Strong, 9.5F}}};

} // namespace

const JumpProfile& jumpProfile(JumpStrength strength) {
    const auto index = static_cast<std::size_t>(strength);
    if (index >= kJumpProfiles.size()) {
        return kJumpProfiles[static_cast<std::size_t>(JumpStrength::Medium)];
    }
    return kJumpProfiles[index];
}

std::string_view jumpStrengthName(JumpStrength strength) {
    switch (strength) {
    case JumpStrength::Weak:
        return "WEAK";
    case JumpStrength::Medium:
        return "MEDIUM";
    case JumpStrength::Strong:
        return "STRONG";
    }
    return "MEDIUM";
}

JumpStrength nextJumpStrength(JumpStrength current) {
    const auto nextIndex = (static_cast<std::size_t>(current) + 1U) % kJumpProfiles.size();
    return static_cast<JumpStrength>(nextIndex);
}

JumpController::JumpController(JumpStrength initialStrength)
    : strength_(initialStrength) {
}

JumpStrength JumpController::cycleStrength() {
    strength_ = nextJumpStrength(strength_);
    return strength_;
}

void JumpController::setStrength(JumpStrength strength) {
    if (static_cast<std::size_t>(strength) < kJumpProfiles.size()) {
        strength_ = strength;
    }
}

JumpStrength JumpController::strength() const {
    return strength_;
}

float JumpController::jumpVelocity() const {
    return jumpProfile(strength_).initialVelocity;
}

bool JumpController::restore(JumpStrength strength) {
    if (static_cast<std::size_t>(strength) >= kJumpProfiles.size()) {
        return false;
    }
    strength_ = strength;
    return true;
}

void JumpController::reset() {
    strength_ = JumpStrength::Medium;
}

bool cylindersOverlap(const TraversalCylinder& first, const TraversalCylinder& second) {
    const float deltaX = first.base.x - second.base.x;
    const float deltaZ = first.base.z - second.base.z;
    const float radii = first.radius + second.radius;
    if (deltaX * deltaX + deltaZ * deltaZ >= radii * radii) {
        return false;
    }
    const float firstTop = first.base.y + first.height;
    const float secondTop = second.base.y + second.height;
    return first.base.y < secondTop && second.base.y < firstTop;
}

bool insideBounds(TraversalVector point, const TraversalBounds& bounds) {
    return point.x >= bounds.minimum.x - kBoundsTolerance
        && point.x <= bounds.maximum.x + kBoundsTolerance
        && point.y >= bounds.minimum.y - kBoundsTolerance
        && point.y <= bounds.maximum.y + kBoundsTolerance
        && point.z >= bounds.minimum.z - kBoundsTolerance
        && point.z <= bounds.maximum.z + kBoundsTolerance;
}

FlightController::FlightController(FlightProfile profile)
    : profile_(profile)
    , energy_(profile.maximumEnergySeconds) {
}

bool FlightController::canFlyAt(
    TraversalVector position, std::span<const FlightZone> zones) const {
    if (zones.empty()) {
        return true;
    }
    // Zonas de exclusão direta: se estiver dentro de uma zona proibida, voo é negado.
    for (const FlightZone& zone : zones) {
        if (!zone.allowed && insideBounds(position, zone.bounds)) {
            return false;
        }
    }
    // Se existirem zonas explicitamente autorizadas, exige estar dentro de ao menos uma.
    bool hasAllowedZones = false;
    bool insideAllowed = false;
    for (const FlightZone& zone : zones) {
        if (zone.allowed) {
            hasAllowedZones = true;
            if (insideBounds(position, zone.bounds)) {
                insideAllowed = true;
                break;
            }
        }
    }
    return !hasAllowedZones || insideAllowed;
}

bool FlightController::toggle(bool permitted) {
    if (active_) {
        active_ = false;
    } else if (permitted && energy_ >= profile_.minimumActivationEnergy && energy_ > 0.0F) {
        active_ = true;
    }
    return active_;
}

void FlightController::update(float deltaSeconds, bool grounded, bool permitted) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0F) {
        return;
    }
    if (active_) {
        if (!permitted) {
            active_ = false;
            return;
        }
        energy_ = std::max(0.0F, energy_ - deltaSeconds);
        if (energy_ <= 0.0F) {
            active_ = false;
        }
        return;
    }
    if (grounded) {
        energy_ = std::min(
            profile_.maximumEnergySeconds, energy_ + profile_.rechargeRate * deltaSeconds);
    }
}

float FlightController::verticalVelocity(bool ascend, bool descend) const {
    if (!active_) {
        return 0.0F;
    }
    return (static_cast<float>(ascend) - static_cast<float>(descend)) * profile_.verticalSpeed;
}

bool FlightController::active() const {
    return active_;
}

float FlightController::energy() const {
    return energy_;
}

float FlightController::energyRatio() const {
    return profile_.maximumEnergySeconds > 0.0F ? energy_ / profile_.maximumEnergySeconds : 0.0F;
}

const FlightProfile& FlightController::profile() const {
    return profile_;
}

bool FlightController::restore(bool active, float energy) {
    if (!std::isfinite(energy) || energy < 0.0F || energy > profile_.maximumEnergySeconds
        || (active && energy <= 0.0F)) {
        return false;
    }
    active_ = active;
    energy_ = energy;
    return true;
}

void FlightController::reset() {
    active_ = false;
    energy_ = profile_.maximumEnergySeconds;
}

TeleportController::TeleportController(TeleportProfile profile)
    : profile_(profile) {
}

TeleportResult TeleportController::plan(const TeleportRequest& request) const {
    TeleportResult result;
    result.destination = request.origin;
    const float length = std::sqrt(
        request.direction.x * request.direction.x + request.direction.y * request.direction.y
        + request.direction.z * request.direction.z);
    if (!validProfile(profile_) || !finite(request.origin) || !finite(request.direction)
        || !std::isfinite(length) || length < kMinimumDirectionLength
        || !std::isfinite(request.bodyRadius) || !std::isfinite(request.bodyHeight)
        || request.bodyRadius < 0.0F || request.bodyHeight < 0.0F) {
        result.rejection = TeleportRejection::InvalidRequest;
        return result;
    }
    const TraversalVector direction{
        request.direction.x / length, request.direction.y / length, request.direction.z / length};

    // Avança passo a passo até encontrar obstáculo, limite de arena ou alcance máximo.
    const auto sampleCount =
        static_cast<int>(std::ceil(profile_.maximumRange / profile_.stepDistance));
    float reachable = 0.0F;
    for (int sample = 1; sample <= sampleCount; ++sample) {
        const float distance =
            std::min(static_cast<float>(sample) * profile_.stepDistance, profile_.maximumRange);
        const TraversalVector candidate = pointAlong(request.origin, direction, distance);
        if (!insideBounds(candidate, request.bounds) || !isValidDestination(candidate, request)) {
            break;
        }
        reachable = distance;
    }

    if (reachable >= profile_.minimumRange - kBoundsTolerance && reachable > 0.0F) {
        result.accepted = true;
        result.destination = pointAlong(request.origin, direction, reachable);
        result.distance = reachable;
        return result;
    }

    result.rejection = TeleportRejection::NoValidDestination;
    return result;
}

TeleportResult TeleportController::tryTeleport(const TeleportRequest& request) {
    if (!ready()) {
        TeleportResult result;
        result.destination = request.origin;
        result.rejection = TeleportRejection::CoolingDown;
        return result;
    }
    const TeleportResult result = plan(request);
    if (result.accepted) {
        cooldownRemaining_ = profile_.cooldownSeconds;
    }
    return result;
}

bool TeleportController::isValidDestination(
    TraversalVector point, const TeleportRequest& request) const {
    if (!finite(point) || !insideBounds(point, request.bounds)) {
        return false;
    }
    const TraversalCylinder body{point, request.bodyRadius, request.bodyHeight};
    return std::none_of(
        request.obstacles.begin(), request.obstacles.end(),
        [&body](const TraversalCylinder& obstacle) { return cylindersOverlap(body, obstacle); });
}

void TeleportController::update(float deltaSeconds) {
    if (std::isfinite(deltaSeconds) && deltaSeconds > 0.0F) {
        cooldownRemaining_ = std::max(0.0F, cooldownRemaining_ - deltaSeconds);
    }
}

bool TeleportController::ready() const {
    return cooldownRemaining_ <= 0.0F;
}

float TeleportController::cooldownRemaining() const {
    return cooldownRemaining_;
}

const TeleportProfile& TeleportController::profile() const {
    return profile_;
}

bool TeleportController::restore(float cooldownRemaining) {
    if (!std::isfinite(cooldownRemaining) || cooldownRemaining < 0.0F
        || cooldownRemaining > profile_.cooldownSeconds) {
        return false;
    }
    cooldownRemaining_ = cooldownRemaining;
    return true;
}

void TeleportController::reset() {
    cooldownRemaining_ = 0.0F;
}

std::string_view teleportRejectionName(TeleportRejection rejection) {
    switch (rejection) {
    case TeleportRejection::None:
        return "NONE";
    case TeleportRejection::CoolingDown:
        return "COOLDOWN";
    case TeleportRejection::InvalidRequest:
        return "INVALID";
    case TeleportRejection::NoValidDestination:
        return "BLOCKED";
    }
    return "NONE";
}

LadderController::LadderController(float climbSpeed)
    : climbSpeed_(std::max(0.1F, climbSpeed)) {
}

bool LadderController::tryAttach(
    TraversalVector playerPosition,
    TraversalVector lookDirection,
    std::span<const LadderZone> ladders) {
    for (const auto& ladder : ladders) {
        const float dx = playerPosition.x - ladder.bottomCenter.x;
        const float dz = playerPosition.z - ladder.bottomCenter.z;
        const float normalDist = dx * ladder.outwardNormal.x + dz * ladder.outwardNormal.z;
        const float lateralDist = dx * (-ladder.outwardNormal.z) + dz * ladder.outwardNormal.x;
        const bool heightOk = playerPosition.y >= ladder.bottomCenter.y - 0.2F
            && playerPosition.y <= ladder.bottomCenter.y + ladder.height + 0.4F;
        const bool lateralOk = std::abs(lateralDist) <= (ladder.width * 0.5F + 0.50F);
        const bool normalOk = normalDist >= -0.25F && normalDist <= (ladder.depth + 0.75F);

        if (heightOk && lateralOk && normalOk) {
            // Verifica se o jogador não está completamente de costas para a escada
            const float lookFacing = lookDirection.x * (-ladder.outwardNormal.x)
                + lookDirection.z * (-ladder.outwardNormal.z);
            if (lookFacing > -0.5F) {
                onLadder_ = true;
                activeLadder_ = ladder;
                return true;
            }
        }
    }
    return false;
}

float LadderController::updateClimb(float deltaSeconds, bool moveUp, bool moveDown) {
    if (!onLadder_ || !std::isfinite(deltaSeconds) || deltaSeconds <= 0.0F) {
        return 0.0F;
    }
    const float inputDirection = static_cast<float>(moveUp) - static_cast<float>(moveDown);
    return inputDirection * climbSpeed_ * deltaSeconds;
}

void LadderController::detach() {
    onLadder_ = false;
    activeLadder_ = {};
}

bool LadderController::reachedTop(TraversalVector playerPosition) const {
    if (!onLadder_) {
        return false;
    }
    return playerPosition.y >= activeLadder_.bottomCenter.y + activeLadder_.height - 0.15F;
}

bool LadderController::reachedBottom(TraversalVector playerPosition) const {
    if (!onLadder_) {
        return false;
    }
    return playerPosition.y <= activeLadder_.bottomCenter.y + 0.15F;
}

bool LadderController::onLadder() const {
    return onLadder_;
}

float LadderController::climbSpeed() const {
    return climbSpeed_;
}

const LadderZone* LadderController::activeLadder() const {
    return onLadder_ ? &activeLadder_ : nullptr;
}

bool LadderController::restore(bool onLadder) {
    onLadder_ = onLadder;
    return true;
}

void LadderController::reset() {
    onLadder_ = false;
    activeLadder_ = {};
}

namespace {

bool boxIntersectsCylinder(
    const TraversalBox& box,
    TraversalVector point,
    float radius,
    float height) {
    const float minX = box.position.x - box.halfExtent.x;
    const float maxX = box.position.x + box.halfExtent.x;
    const float minY = box.position.y - box.halfExtent.y;
    const float maxY = box.position.y + box.halfExtent.y;
    const float minZ = box.position.z - box.halfExtent.z;
    const float maxZ = box.position.z + box.halfExtent.z;
    // Se a caixa termina na sola dos pes ou abaixo, ela e piso, nao obstaculo de colisao lateral
    if (maxY <= point.y + 0.02F) {
        return false;
    }
    // Se a caixa comeca no topo da cabeca ou acima, o jogador passa por baixo
    if (minY >= point.y + height - 0.02F) {
        return false;
    }

    const bool xOverlap = (point.x + radius) >= minX && (point.x - radius) <= maxX;
    const bool zOverlap = (point.z + radius) >= minZ && (point.z - radius) <= maxZ;

    return xOverlap && zOverlap;
}

bool isPointOnRamp(
    TraversalVector position,
    float currentY,
    const KinematicEnvironment& env) {
    for (const auto& ramp : env.ramps) {
        const float dx = position.x - ramp.baseCenter.x;
        const float dz = position.z - ramp.baseCenter.z;
        const float s = dx * ramp.direction.x + dz * ramp.direction.z;
        const float u = dx * (-ramp.direction.z) + dz * ramp.direction.x;

        if (s >= -0.1F && s <= ramp.length + 0.1F && std::abs(u) <= (ramp.width * 0.5F + 0.1F)) {
            const float clampedS = std::clamp(s, 0.0F, ramp.length);
            const float rampY = ramp.baseCenter.y + (clampedS / ramp.length) * ramp.height;
            const bool underRamp = (currentY + 1.6F < rampY);
            if (!underRamp) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

float findGroundHeight(
    TraversalVector position,
    float currentY,
    const KinematicEnvironment& env) {
    float groundY = env.bounds.minimum.y;

    // Consulta rampas (apenas atua como chão se o jogador estiver sobre a rampa ou acessando sua base)
    for (const auto& ramp : env.ramps) {
        const float dx = position.x - ramp.baseCenter.x;
        const float dz = position.z - ramp.baseCenter.z;
        const float s = dx * ramp.direction.x + dz * ramp.direction.z;
        const float u = dx * (-ramp.direction.z) + dz * ramp.direction.x;

        if (s >= -0.1F && s <= ramp.length + 0.1F && std::abs(u) <= (ramp.width * 0.5F + 0.1F)) {
            const float clampedS = std::clamp(s, 0.0F, ramp.length);
            const float rampY = ramp.baseCenter.y + (clampedS / ramp.length) * ramp.height;
            // Se o jogador estiver passando por baixo da rampa (rampa bem acima da cabeça),
            // ela não atua como chão, permitindo passar por baixo sem teleportar para o topo.
            const bool underRamp = (currentY + 1.6F < rampY);
            if (!underRamp) {
                groundY = std::max(groundY, rampY);
            }
        }
    }

    // Consulta topos de caixas de colisão
    for (const auto& box : env.obstacles) {
        const float topY = box.position.y + box.halfExtent.y;
        const float minX = box.position.x - box.halfExtent.x;
        const float maxX = box.position.x + box.halfExtent.x;
        const float minZ = box.position.z - box.halfExtent.z;
        const float maxZ = box.position.z + box.halfExtent.z;

        if (position.x >= minX - env.playerRadius * 0.5F
            && position.x <= maxX + env.playerRadius * 0.5F
            && position.z >= minZ - env.playerRadius * 0.5F
            && position.z <= maxZ + env.playerRadius * 0.5F) {
            if (currentY >= topY - 0.4F) {
                groundY = std::max(groundY, topY);
            }
        }
    }

    return groundY;
}

float findCeilingHeight(
    TraversalVector position,
    float currentY,
    const KinematicEnvironment& env) {
    // Teto global da arena/mundo
    float ceilingY = env.bounds.maximum.y - env.playerHeight;

    // Consulta partes inferiores (underside) de rampas (permite passar por baixo e bater a cabeça na subida)
    for (const auto& ramp : env.ramps) {
        const float dx = position.x - ramp.baseCenter.x;
        const float dz = position.z - ramp.baseCenter.z;
        const float s = dx * ramp.direction.x + dz * ramp.direction.z;
        const float u = dx * (-ramp.direction.z) + dz * ramp.direction.x;

        if (s >= -0.1F && s <= ramp.length + 0.1F && std::abs(u) <= (ramp.width * 0.5F + 0.1F)) {
            const float clampedS = std::clamp(s, 0.0F, ramp.length);
            const float rampY = ramp.baseCenter.y + (clampedS / ramp.length) * ramp.height;
            // A rampa só atua como teto inclinado se estiver elevada acima dos pés do jogador
            const float rampCeilingY = rampY - env.playerHeight;
            if (rampY > currentY + 0.2F && rampCeilingY >= currentY - 0.2F) {
                ceilingY = std::min(ceilingY, rampCeilingY);
            }
        }
    }

    // Consulta partes inferiores (underside) de caixas de colisão
    for (const auto& box : env.obstacles) {
        const float bottomY = box.position.y - box.halfExtent.y;
        const float minX = box.position.x - box.halfExtent.x;
        const float maxX = box.position.x + box.halfExtent.x;
        const float minZ = box.position.z - box.halfExtent.z;
        const float maxZ = box.position.z + box.halfExtent.z;

        // Se o cilindro do jogador sobrepõe a caixa no plano XZ
        if (position.x >= minX - env.playerRadius * 0.5F
            && position.x <= maxX + env.playerRadius * 0.5F
            && position.z >= minZ - env.playerRadius * 0.5F
            && position.z <= maxZ + env.playerRadius * 0.5F) {
            // A base da caixa precisa estar acima da sola dos pés atual do jogador
            // e acessível verticalmente (não uma parede lateral no chão)
            const float boxCeilingY = bottomY - env.playerHeight;
            if (bottomY > currentY + 0.1F && boxCeilingY >= currentY - 0.2F) {
                ceilingY = std::min(ceilingY, boxCeilingY);
            }
        }
    }

    return std::max(ceilingY, currentY);
}

KinematicStepResult resolveKinematicMovement(
    TraversalVector currentPosition,
    TraversalVector desiredMovement,
    const KinematicEnvironment& env) {
    KinematicStepResult result;
    result.newPosition = currentPosition;

    const TraversalVector target{
        currentPosition.x + desiredMovement.x,
        currentPosition.y + desiredMovement.y,
        currentPosition.z + desiredMovement.z
    };

    // Testa colisão direta contra os obstáculos
    const TraversalBox* blockingBox = nullptr;
    for (const auto& box : env.obstacles) {
        if (boxIntersectsCylinder(box, target, env.playerRadius, env.playerHeight)) {
            blockingBox = &box;
            break;
        }
    }

    if (blockingBox == nullptr) {
        result.newPosition = target;
    } else {
        result.hitWall = true;
        // Tentativa de Step-Up (degraus de escada)
        const float boxTop = blockingBox->position.y + blockingBox->halfExtent.y;
        const float stepDelta = boxTop - currentPosition.y;

        if (stepDelta > 0.01F && stepDelta <= env.maxStepHeight) {
            const TraversalVector stepTarget{target.x, boxTop, target.z};
            bool stepBlocked = false;
            for (const auto& box : env.obstacles) {
                if (&box != blockingBox && boxIntersectsCylinder(box, stepTarget, env.playerRadius, env.playerHeight)) {
                    stepBlocked = true;
                    break;
                }
            }
            if (!stepBlocked) {
                result.newPosition = stepTarget;
                result.steppedUp = true;
                result.grounded = true;
            }
        }

        // Se step-up não foi aceito, realiza deslizamento (wall slide)
        if (!result.steppedUp) {
            // Tenta mover apenas em X
            const TraversalVector slideX{target.x, currentPosition.y, currentPosition.z};
            bool slideXBlocked = false;
            for (const auto& box : env.obstacles) {
                if (boxIntersectsCylinder(box, slideX, env.playerRadius, env.playerHeight)) {
                    slideXBlocked = true;
                    break;
                }
            }
            if (!slideXBlocked) {
                result.newPosition.x = target.x;
            }

            // Tenta mover apenas em Z
            const TraversalVector slideZ{result.newPosition.x, currentPosition.y, target.z};
            bool slideZBlocked = false;
            for (const auto& box : env.obstacles) {
                if (boxIntersectsCylinder(box, slideZ, env.playerRadius, env.playerHeight)) {
                    slideZBlocked = true;
                    break;
                }
            }
            if (!slideZBlocked) {
                result.newPosition.z = target.z;
            }
        }
    }

    // Aderência ao chão / rampas
    const float groundY = findGroundHeight(result.newPosition, currentPosition.y, env);
    if (result.newPosition.y <= groundY + 0.15F) {
        result.newPosition.y = groundY;
        result.grounded = true;
        if (isPointOnRamp(result.newPosition, currentPosition.y, env)) {
            result.onSlope = true;
        }
    }

    // Clamping aos limites do mapa
    result.newPosition.x = std::clamp(
        result.newPosition.x,
        env.bounds.minimum.x + env.playerRadius,
        env.bounds.maximum.x - env.playerRadius);
    result.newPosition.z = std::clamp(
        result.newPosition.z,
        env.bounds.minimum.z + env.playerRadius,
        env.bounds.maximum.z - env.playerRadius);

    return result;
}

} // namespace nimbo::gameplay
