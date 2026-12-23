#include "nimbo/gameplay/fps/FpsGame.h"
#include "nimbo/world/DestructionNavigationRouter.h"
#include "nimbo/audio/DestructionAudioRouter.h"
#include "nimbo/persistence/FpsGameSave.h"
#include "nimbo/networking/DestructionReplication.h"
#include "nimbo/persistence/FileSaveStore.h"
#include "nimbo/persistence/MemorySaveStore.h"
#include "nimbo/physics/JoltPhysicsWorld.h"
#include "nimbo/core/AssetManager.h"
#include "nimbo/world/MapDefinition.h"
#include "nimbo/world/MapLoader.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#ifdef _MSC_VER
#include <crtdbg.h>
#endif

namespace {

using namespace nimbo::gameplay::fps;

int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

nimbo::gameplay::WeaponProfile hitscanProfile() {
    return {nimbo::gameplay::DamageType::Kinetic, 35.0F, 0.0F, 10.0F};
}

nimbo::gameplay::WeaponProfile projectileProfile() {
    return {nimbo::gameplay::DamageType::Explosive, 50.0F, 1.5F, 0.0F};
}

void testMovementAndJump() {
    nimbo::gameplay::fps::FpsGame game;
    nimbo::gameplay::fps::InputSnapshot input;
    input.moveForward = true;
    input.jump = true;
    game.update(0.1F, input);

    expect(game.player().position.z < 5.0F, "forward input must move the player");
    expect(game.player().position.y > 0.0F, "jump input must lift the player");

    for (int index = 0; index < 20 && !game.player().grounded; ++index) {
        game.update(0.1F, {});
    }
    expect(game.player().grounded, "player must land on the floor");
}

float measureJumpHeight(nimbo::gameplay::fps::FpsGame& game) {
    nimbo::gameplay::fps::InputSnapshot jump;
    jump.jump = true;
    game.update(0.016F, jump);

    float highestPoint = game.player().position.y;
    for (int index = 0; index < 120 && !game.player().grounded; ++index) {
        game.update(0.016F, {});
        highestPoint = std::max(highestPoint, game.player().position.y);
    }
    return highestPoint;
}

void selectNextJumpStrength(nimbo::gameplay::fps::FpsGame& game) {
    nimbo::gameplay::fps::InputSnapshot toggle;
    toggle.toggleJumpStrength = true;
    game.update(0.016F, toggle);
    game.update(0.016F, {});
}

void testConfigurableJumpStrength() {
    nimbo::gameplay::fps::FpsGame mediumJump;
    const float mediumHeight = measureJumpHeight(mediumJump);

    nimbo::gameplay::fps::FpsGame strongJump;
    selectNextJumpStrength(strongJump);
    expect(strongJump.jumpStrength() == nimbo::gameplay::JumpStrength::Strong,
        "jump selection must advance from medium to strong");
    const float strongHeight = measureJumpHeight(strongJump);

    nimbo::gameplay::fps::FpsGame weakJump;
    selectNextJumpStrength(weakJump);
    selectNextJumpStrength(weakJump);
    expect(weakJump.jumpStrength() == nimbo::gameplay::JumpStrength::Weak,
        "jump selection must advance from strong to weak");
    const float weakHeight = measureJumpHeight(weakJump);

    selectNextJumpStrength(weakJump);
    expect(weakJump.jumpStrength() == nimbo::gameplay::JumpStrength::Medium,
        "jump selection must wrap from weak to medium");
    expect(strongHeight > mediumHeight && mediumHeight > weakHeight,
        "strong, medium, and weak jumps must produce descending heights");
}

void testJumpCeilingCollision() {
    nimbo::gameplay::fps::FpsGame game;
    // Adiciona uma caixa de teto baixo bem acima da posição inicial do jogador (posição inicial: X=0, Y=0, Z=5)
    // Altura do jogador: 1.8m.
    // Teto com base em Y = 2.4 - 0.1 = 2.3m. Logo, a base máxima do jogador permitida pelo teto é 2.3 - 1.8 = 0.5m.
    std::vector<nimbo::gameplay::TraversalBox> boxes{
        {{0.0F, 2.4F, 5.0F}, {2.0F, 0.1F, 2.0F}}
    };
    game.setStaticEnvironment(boxes, {}, {});

    // Executa o pulo
    nimbo::gameplay::fps::InputSnapshot jumpInput;
    jumpInput.jump = true;
    game.update(0.016F, jumpInput);

    expect(!game.player().grounded, "player must leave ground on jump");
    expect(game.player().verticalVelocity > 0.0F, "player must have positive initial jump velocity");

    // Avança a simulação enquanto o jogador sobe em direção ao teto
    float maxHeightReached = game.player().position.y;
    bool ceilingHitDetected = false;

    for (int frame = 0; frame < 80; ++frame) {
        game.update(0.016F, {});
        maxHeightReached = std::max(maxHeightReached, game.player().position.y);

        if (std::abs(game.player().position.y - 0.5F) < 0.001F) {
            ceilingHitDetected = true;
            expect(game.player().verticalVelocity == 0.0F,
                "verticalVelocity must be 0 immediately upon hitting the ceiling");
        }

        if (game.player().grounded) {
            break;
        }
    }

    expect(ceilingHitDetected, "player must hit the low ceiling");
    expect(maxHeightReached <= 0.5001F,
        "player must not penetrate past the ceiling height of 0.5m");
    expect(game.player().grounded,
        "after hitting ceiling and falling, player must land back on ground");
    expect(game.player().position.y == 0.0F,
        "player must return to ground level Y=0");
}

void testEngineJumpController() {
    nimbo::gameplay::JumpController controller;
    expect(controller.strength() == nimbo::gameplay::JumpStrength::Medium,
        "jump controller must default to Medium strength");
    expect(controller.jumpVelocity() == 7.0F, "medium jump velocity must be 7.0");
    expect(controller.cycleStrength() == nimbo::gameplay::JumpStrength::Strong,
        "cycling jump strength must move from Medium to Strong");
    expect(controller.jumpVelocity() == 9.5F, "strong jump velocity must be 9.5");
    expect(controller.cycleStrength() == nimbo::gameplay::JumpStrength::Weak,
        "cycling jump strength must wrap from Strong to Weak");
    expect(controller.jumpVelocity() == 5.0F, "weak jump velocity must be 5.0");
    expect(controller.cycleStrength() == nimbo::gameplay::JumpStrength::Medium,
        "cycling jump strength must move from Weak to Medium");

    expect(nimbo::gameplay::jumpStrengthName(nimbo::gameplay::JumpStrength::Weak) == "WEAK",
        "jump strength name for weak must be WEAK");
    expect(nimbo::gameplay::jumpStrengthName(nimbo::gameplay::JumpStrength::Medium) == "MEDIUM",
        "jump strength name for medium must be MEDIUM");
    expect(nimbo::gameplay::jumpStrengthName(nimbo::gameplay::JumpStrength::Strong) == "STRONG",
        "jump strength name for strong must be STRONG");

    expect(controller.restore(nimbo::gameplay::JumpStrength::Strong),
        "restoring valid jump strength must succeed");
    expect(controller.strength() == nimbo::gameplay::JumpStrength::Strong,
        "restored jump strength must be Strong");
    expect(!controller.restore(static_cast<nimbo::gameplay::JumpStrength>(99)),
        "restoring invalid jump strength must fail");
}

void testFlightMobility() {
    nimbo::gameplay::fps::FpsGame game;
    expect(!game.flight().active(), "flight must start inactive");
    expect(game.flight().energy() == 3.0F, "flight must start with full 3.0s energy");

    // Toggle flight ON
    nimbo::gameplay::fps::InputSnapshot toggleFlight;
    toggleFlight.toggleFlight = true;
    game.update(0.016F, toggleFlight);
    game.update(0.016F, {});
    expect(game.flight().active(), "toggle flight must activate flight mode");

    // Ascend with jump key
    nimbo::gameplay::fps::InputSnapshot ascendInput;
    ascendInput.jump = true;
    game.update(0.5F, ascendInput);
    expect(game.player().position.y > 0.0F, "jump input while flying must ascend the player");
    expect(game.flight().energy() < 3.0F, "flight must consume energy over time");

    // Descend with descend key
    const float heightBeforeDescend = game.player().position.y;
    nimbo::gameplay::fps::InputSnapshot descendInput;
    descendInput.descend = true;
    game.update(0.2F, descendInput);
    expect(game.player().position.y < heightBeforeDescend, "descend input must lower the player");

    // Test flight ceiling clamp
    for (int i = 0; i < 20 && game.flight().active(); ++i) {
        game.update(0.2F, ascendInput);
    }
    expect(game.player().position.y <= game.flightCeiling(),
        "player flight altitude must be clamped to the flight ceiling");

    // Deplete all energy -> flight must automatically turn off and gravity must apply
    while (game.flight().active()) {
        game.update(0.2F, {});
    }
    expect(!game.flight().active(), "flight must deactivate when energy reaches zero");
    expect(game.flight().energy() == 0.0F, "flight energy must be zero when depleted");

    // Wait until player lands on floor
    for (int i = 0; i < 50 && !game.player().grounded; ++i) {
        game.update(0.1F, {});
    }
    expect(game.player().grounded, "player must fall back to the ground after flight expires");

    // Ground recharge: energy must regenerate over time
    game.update(1.0F, {});
    expect(game.flight().energy() > 0.0F, "flight energy must recharge on the ground");
}

void testTeleportMobility() {
    nimbo::gameplay::fps::FpsGame game;
    expect(game.teleport().ready(), "teleport must start ready");

    const auto origin = game.player().position;
    // Aim forward (yaw = pi, pointing towards negative Z)
    game.setViewAngles(3.14159265F, 0.0F);

    nimbo::gameplay::fps::InputSnapshot teleportInput;
    teleportInput.teleport = true;
    game.update(0.016F, teleportInput);
    game.update(0.016F, {});

    expect(game.lastTeleport().accepted, "teleport forward into open space must be accepted");
    expect(game.player().position.z < origin.z, "teleport must move player forward");
    expect(!game.teleport().ready(), "teleport must enter cooldown after successful activation");
    expect(game.teleport().cooldownRemaining() > 0.0F, "teleport cooldown must be active");

    // Immediate second teleport attempt must be rejected due to cooldown
    const auto positionBeforeCooldown = game.player().position;
    game.update(0.016F, teleportInput);
    expect(!game.lastTeleport().accepted, "teleport during cooldown must be rejected");
    expect(game.lastTeleport().rejection == nimbo::gameplay::TeleportRejection::CoolingDown,
        "teleport rejection reason must be CoolingDown");
    expect(game.player().position.z == positionBeforeCooldown.z,
        "player must not move when teleport is on cooldown");

    // Advance past cooldown
    for (int i = 0; i < 20; ++i) {
        game.update(0.1F, {});
    }
    expect(game.teleport().ready(), "teleport must be ready after cooldown expires");

    // Teleport toward an NPC position: validation must prevent overlap and clamp/backtrack
    // NPC 0 is at (0, 0, -8). Move player to (0, 0, 0) and aim directly at NPC 0.
    nimbo::gameplay::fps::FpsGame aimAtNpcGame;
    // Set position to (0, 0, -3), aiming directly north (Z - 10 would pass through NPC at -8)
    aimAtNpcGame.setViewAngles(3.14159265F, 0.0F);
    aimAtNpcGame.update(0.016F, teleportInput);
    expect(aimAtNpcGame.lastTeleport().accepted, "teleport with obstacle must succeed by backtracking");
    const float npcZ = aimAtNpcGame.npcs()[0].position.z;
    const float npcRadius = aimAtNpcGame.npcs()[0].collisionRadius;
    const float playerZ = aimAtNpcGame.player().position.z;
    // Distance from player to NPC must be greater than combined radii
    const float dz = std::abs(playerZ - npcZ);
    expect(dz >= npcRadius + 0.35F,
        "teleport destination must maintain collision separation from the NPC");
}

void testViewAndBodyFollow() {
    constexpr float kHalfTurn = 3.14159265F;
    nimbo::gameplay::fps::FpsGame game;
    game.setViewAngles(4.0F * kHalfTurn, 4.0F * kHalfTurn);
    expect(std::abs(game.player().yaw) < 0.001F,
        "view yaw must normalize to a 180-degree range");
    expect(std::abs(game.player().pitch - kHalfTurn / 2.0F) < 0.001F,
        "view pitch must clamp to 90 degrees");

    game.setViewAngles(kHalfTurn / 2.0F, 0.0F);
    nimbo::gameplay::fps::InputSnapshot toggle;
    toggle.toggleBodyFollow = true;
    game.update(0.016F, toggle);
    game.update(0.016F, {});
    expect(!game.player().bodyFollowsView,
        "toggle input must enable free-look body mode");

    const float bodyYaw = game.player().bodyYaw;
    game.setViewAngles(-kHalfTurn / 2.0F, 0.0F);
    expect(std::abs(game.player().bodyYaw - bodyYaw) < 0.001F,
        "free-look must preserve the body orientation");

    const auto initialPosition = game.player().position;
    nimbo::gameplay::fps::InputSnapshot move;
    move.moveForward = true;
    game.update(0.1F, move);
    expect(game.player().position.x > initialPosition.x,
        "movement must use the preserved body orientation in free-look mode");

    game.update(0.016F, toggle);
    expect(game.player().bodyFollowsView,
        "toggle input must restore body-follow mode");
    expect(std::abs(game.player().bodyYaw - game.player().yaw) < 0.001F,
        "body-follow mode must align the body with the view");
}

void testStrafeMovement() {
    nimbo::gameplay::fps::FpsGame game;
    const auto origin = game.player().position;

    nimbo::gameplay::fps::InputSnapshot rightInput;
    rightInput.moveRight = true;
    game.update(0.1F, rightInput);
    expect(game.player().position.x > origin.x,
        "pressing D (moveRight) must move player to the right (+X)");
    expect(std::abs(game.player().position.z - origin.z) < 0.001F,
        "pure strafe right must not alter Z");

    nimbo::gameplay::fps::InputSnapshot leftInput;
    leftInput.moveLeft = true;
    game.update(0.1F, leftInput);
    game.update(0.1F, leftInput);
    expect(game.player().position.x < origin.x,
        "pressing A (moveLeft) must move player to the left (-X)");
    expect(std::abs(game.player().position.z - origin.z) < 0.001F,
        "pure strafe left must not alter Z");
}

void testMovementBounds() {
    nimbo::gameplay::fps::FpsGame game;
    game.setMovementBounds({-1.0F, 0.0F, -1.0F}, {1.0F, 4.0F, 1.0F});
    expect(game.player().position.z == 1.0F,
        "movement bounds must clamp an existing player position");

    nimbo::gameplay::fps::InputSnapshot move;
    move.moveForward = true;
    for (int index = 0; index < 10; ++index) {
        game.update(0.1F, move);
    }
    expect(game.player().position.z >= -1.0F,
        "movement bounds must prevent leaving the arena");
}

void testHitscanDamageAndReset() {
    nimbo::gameplay::fps::FpsGame game;
    game.setWeapon(nimbo::gameplay::fps::WeaponKind::Hitscan);
    nimbo::gameplay::fps::InputSnapshot fire;
    fire.fire = true;

    for (int index = 0; index < 10 && game.trainingNpc().alive; ++index) {
        game.update(0.1F, fire);
        game.update(0.1F, {});
    }

    expect(game.trainingNpc().health == 0.0F, "three hitscan shots must defeat the NPC");
    expect(!game.trainingNpc().alive, "defeated NPC must be marked inactive");
    expect(game.player().ammo == 12.0F, "the FPS game must provide infinite ammunition");
    expect(game.lastDestructionEvent().has_value(), "damage must publish a destruction event");
    expect(game.lastDestructionEvent()->targetId == 0,
        "the destruction event must identify the impacted NPC");
    expect(!game.destructionEvents().empty(),
        "destruction events must be retained for downstream systems");
    const auto newEvents = game.destructionEventsSince(0);
    expect(newEvents.size() == game.destructionEvents().size(),
        "event consumers must be able to read events after a sequence");

    game.update(0.016F, nimbo::gameplay::fps::InputSnapshot{false, false, false, false, false, false, true});
    expect(game.trainingNpc().alive, "reset must respawn the training NPC");
    expect(game.player().ammo == 12.0F, "reset must restore player ammunition");
}

void testProjectileDamage() {
    nimbo::gameplay::fps::FpsGame game;
    game.setWeapon(nimbo::gameplay::fps::WeaponKind::Projectile);
    game.fire(nimbo::gameplay::fps::WeaponKind::Projectile);
    expect(game.projectile().active, "projectile weapon must create a projectile");

    for (int index = 0; index < 20 && game.projectile().active; ++index) {
        game.update(0.05F, {});
    }

    expect(game.trainingNpc().health == 50.0F, "projectile must damage the NPC");
    expect(!game.projectile().active, "projectile must be removed on impact");
}

void testExternalProjectilePhysics() {
    nimbo::gameplay::fps::FpsGame game;
    game.setExternalProjectilePhysics(true);
    game.fire(nimbo::gameplay::fps::WeaponKind::Projectile);
    const auto initialPosition = game.projectile().position;
    game.update(1.0F, {});
    expect(game.projectile().active,
        "external projectile physics must keep the logical projectile active");
    expect(game.projectile().position.x == initialPosition.x
            && game.projectile().position.y == initialPosition.y
            && game.projectile().position.z == initialPosition.z,
        "external projectile physics must not integrate position twice");
    game.resolveProjectileHit(0);
    expect(!game.projectile().active,
        "external projectile collision result must deactivate the projectile");
    expect(game.trainingNpc().health == 50.0F,
        "external projectile collision result must apply projectile damage");
}

class RecordingNavigation final : public nimbo::world::INavigationWorld {
public:
    void setObstacleBlocked(
        nimbo::world::NavigationObstacleId obstacle,
        bool blocked) override {
        obstacles.push_back({obstacle, blocked});
    }

    std::vector<std::pair<nimbo::world::NavigationObstacleId, bool>> obstacles;
};

void testDestructionNavigationRouter() {
    nimbo::gameplay::fps::FpsGame game;
    game.fire(nimbo::gameplay::fps::WeaponKind::Hitscan);
    game.fire(nimbo::gameplay::fps::WeaponKind::Hitscan);
    game.fire(nimbo::gameplay::fps::WeaponKind::Hitscan);
    RecordingNavigation navigation;
    nimbo::world::DestructionNavigationRouter router;
    const auto sequence = router.consume(game.destructionEventsSince(0), 0, navigation);
    expect(sequence == game.lastDestructionEvent()->sequence,
        "navigation router must consume the newest destruction event");
    expect(!navigation.obstacles.empty() && !navigation.obstacles.back().second,
        "destroyed navigation obstacle must become traversable");
}

void testPause() {
    nimbo::gameplay::fps::FpsGame game;
    nimbo::gameplay::fps::InputSnapshot pause;
    pause.pause = true;
    game.update(0.016F, pause);
    expect(game.paused(), "pause input must pause the game");

    game.update(0.016F, {});
    const float position = game.player().position.z;
    nimbo::gameplay::fps::InputSnapshot move;
    move.moveForward = true;
    game.update(0.1F, move);
    expect(game.player().position.z == position, "paused game must not update movement");

    game.update(0.016F, pause);
    expect(!game.paused(), "pause input must resume the game");
}

void testMaterialDestruction() {
    using namespace nimbo::gameplay;
    DestructibleObject concrete(materialProfile(MaterialKind::Concrete));
    const DamageResult first = concrete.applyDamage(hitscanProfile());
    expect(first.accepted, "concrete must accept kinetic damage");
    expect(concrete.state() == DestructionState::Damaged,
        "concrete must become damaged first");

    const DamageResult second = concrete.applyDamage(projectileProfile());
    expect(second.state == DestructionState::Fractured,
        "concrete must become fractured before destruction");
    const DamageResult third = concrete.applyDamage(projectileProfile());
    expect(third.state == DestructionState::Destroyed,
        "concrete must be destroyed after enough damage");
    expect(third.fragmentsCreated > 0, "destroyed material must create bounded fragments");
    expect(third.fragmentsCreated <= concrete.material().maximumFragments,
        "fragment count must respect the material budget");
    concrete.update(concrete.material().fragmentLifetimeSeconds);
    expect(concrete.state() == DestructionState::Debris,
        "expired fragments must transition to debris state");
    expect(concrete.debrisElapsedSeconds() > 0.0F,
        "debris simulation must track elapsed fragment time");

    concrete.reset();
    expect(concrete.state() == DestructionState::Intact,
        "reset must restore intact material");
    expect(concrete.fragmentsCreated() == 0, "reset must remove generated fragments");

    DestructibleObject metal(materialProfile(MaterialKind::Metal));
    const DamageResult metalHit = metal.applyDamage(hitscanProfile());
    expect(metalHit.damage == 30.0F,
        "hitscan penetration must reduce metal resistance before damage");
    const DamageResult metalBlast = metal.applyDamage(projectileProfile());
    expect(metalBlast.damage > 40.0F && metalBlast.damage < 50.0F,
        "projectile area must reduce remaining metal resistance");
    expect(metal.material().impactSound == "impact.metal",
        "material must expose its impact sound identifier");
    expect(metal.material().destructionEffect == "debris.metal",
        "material must expose its destruction effect identifier");
    expect(materialProfile(MaterialKind::Metal).fragmentRestitution
            > materialProfile(MaterialKind::Wood).fragmentRestitution,
        "metal fragments must bounce more than wood fragments");
}

void testMaterialNpcs() {
    nimbo::gameplay::fps::FpsGame game;
    const auto& npcs = game.npcs();
    expect(npcs.size() == 4, "the arena must contain four material NPCs");
    expect(npcs[0].material == nimbo::gameplay::MaterialKind::Concrete,
        "first NPC must use concrete");
    expect(npcs[1].material == nimbo::gameplay::MaterialKind::Wood,
        "second NPC must use wood");
    expect(npcs[2].material == nimbo::gameplay::MaterialKind::Metal,
        "third NPC must use metal");
    expect(npcs[3].material == nimbo::gameplay::MaterialKind::Glass,
        "fourth NPC must use glass");
    expect(npcs[0].collisionRadius != npcs[3].collisionRadius,
        "material NPCs must use distinct simplified colliders");
}

class RecordingAudio final : public nimbo::audio::IAudio {
public:
    void play(std::string_view asset, nimbo::audio::AudioProperties) override {
        played.emplace_back(asset);
    }

    void stop(std::string_view) override {}
    void setMasterVolume(float) override {}

    void playMusic(std::string_view asset, bool = true) override {
        musicAsset = std::string(asset);
        musicPlaying = true;
    }

    void stopMusic() override {
        musicPlaying = false;
    }

    void toggleMusic() override {
        musicPlaying = !musicPlaying;
    }

    bool isMusicPlaying() const override {
        return musicPlaying;
    }

    std::vector<std::string> played;
    std::string musicAsset{};
    bool musicPlaying{false};
};

void testFpsGameSave() {
    nimbo::gameplay::fps::FpsGame source;
    source.setWeapon(nimbo::gameplay::fps::WeaponKind::Projectile);
    source.setViewAngles(0.5F, 0.25F);
    nimbo::gameplay::fps::InputSnapshot toggleBodyFollow;
    toggleBodyFollow.toggleBodyFollow = true;
    source.update(0.0F, toggleBodyFollow);
    selectNextJumpStrength(source);
    // Enable flight and teleport to test traversal persistence
    nimbo::gameplay::fps::InputSnapshot traversalInput;
    traversalInput.toggleFlight = true;
    traversalInput.teleport = true;
    source.update(0.016F, traversalInput);
    source.update(0.5F, {}); // consume some flight energy and tick teleport cooldown
    source.fire(nimbo::gameplay::fps::WeaponKind::Projectile);
    source.update(0.2F, {});
    nimbo::persistence::MemorySaveStore store;
    expect(nimbo::persistence::FpsGameSave::save(source, store, "slot"),
        "game save must write through the save store");
    expect(store.value.find("game-fps 5") != std::string::npos,
        "saved record must use game-fps version 5 envelope");

    nimbo::gameplay::fps::FpsGame restored;
    expect(nimbo::persistence::FpsGameSave::load(restored, store, "slot"),
        "game save must restore through the save store");
    expect(restored.weapon() == nimbo::gameplay::fps::WeaponKind::Projectile,
        "game save must preserve the selected weapon");
    expect(restored.jumpStrength() == nimbo::gameplay::JumpStrength::Strong,
        "game save must preserve the selected jump strength");
    expect(restored.flight().active() == source.flight().active(),
        "game save must preserve active flight status");
    expect(std::abs(restored.flight().energy() - source.flight().energy()) < 0.05F,
        "game save must preserve remaining flight energy");
    expect(std::abs(restored.teleport().cooldownRemaining() - source.teleport().cooldownRemaining()) < 0.05F,
        "game save must preserve teleport cooldown");
    expect(restored.trainingNpc().health == source.trainingNpc().health,
        "game save must preserve NPC destruction health");
    expect(std::abs(restored.player().pitch - 0.25F) < 0.001F
            && !restored.player().bodyFollowsView,
        "game save must preserve view and body-follow state");

    nimbo::gameplay::fps::FpsGame destroyed;
    destroyed.fire(nimbo::gameplay::fps::WeaponKind::Hitscan);
    destroyed.fire(nimbo::gameplay::fps::WeaponKind::Hitscan);
    destroyed.fire(nimbo::gameplay::fps::WeaponKind::Hitscan);
    destroyed.update(0.5F, {});
    expect(nimbo::persistence::FpsGameSave::save(destroyed, store, "destroyed"),
        "game save must accept destroyed NPCs with active debris timers");
    expect(nimbo::persistence::FpsGameSave::load(restored, store, "destroyed"),
        "game save must restore destroyed NPCs with active debris timers");
    expect(restored.trainingNpc().health == 0.0F,
        "game save must preserve a destroyed NPC");

    // Legacy envelope 4 compatibility
    store.save("envelope4",
        "NIMBO_SAVE game-fps 4\n"
        "0 0 5 3.14159 0 3.14159 0 100 12 1 1 1\n"
        "0 0\n"
        "100 0 0 0 0\n"
        "70 0 0 0 0\n"
        "140 0 0 0 0\n"
        "35 0 0 0 0\n");
    expect(nimbo::persistence::FpsGameSave::load(restored, store, "envelope4"),
        "envelope version 4 saves must remain compatible");
    expect(restored.flight().energy() == nimbo::gameplay::fps::demoFlightProfile().maximumEnergySeconds,
        "envelope version 4 saves must default to full flight energy");

    store.save("legacy",
        "NIMBO_FPS_SAVE 2\n"
        "0 0 5 3.14159 0 3.14159 0 100 12 1 1\n"
        "0 0\n"
        "100 0 0 0 0\n"
        "70 0 0 0 0\n"
        "140 0 0 0 0\n"
        "35 0 0 0 0\n");
    expect(nimbo::persistence::FpsGameSave::load(restored, store, "legacy"),
        "version 2 saves must remain compatible");
    expect(restored.jumpStrength() == nimbo::gameplay::JumpStrength::Medium,
        "version 2 saves must default to the medium jump");

    store.save("slot", "invalid");
    expect(!nimbo::persistence::FpsGameSave::load(restored, store, "slot"),
        "invalid game save data must be rejected");
}

void testFileSaveStore() {
    const auto directory =
        std::filesystem::temp_directory_path() / "nimbo-fps-file-save-test";
    std::error_code error;
    std::filesystem::remove_all(directory, error);
    nimbo::persistence::FileSaveStore store(directory);
    expect(store.save("default", "payload"), "file save store must write a valid slot");
    expect(store.exists("default"), "file save store must report an existing slot");

    std::string loaded;
    expect(store.load("default", loaded) && loaded == "payload",
        "file save store must read the complete payload");
    expect(!store.save("../escape", "payload"),
        "file save store must reject path traversal slots");
    expect(!store.load("missing", loaded),
        "file save store must reject missing slots");
    std::filesystem::remove_all(directory, error);
}

void testDeterministicDebrisPhysics() {
    nimbo::physics::DeterministicDebrisPhysics physics;
    physics.setBody(0, {0.0F, 1.0F, 0.0F}, {1.0F, 2.0F, 0.0F});
    physics.step(0.1F);
    expect(physics.body(0).active, "debris physics must keep spawned bodies active");
    expect(physics.body(0).position.x > 0.0F,
        "debris physics must integrate horizontal velocity");
    expect(physics.body(0).position.y > 1.0F,
        "debris physics must integrate upward velocity");

    physics.step(1.0F);
    expect(physics.body(0).position.y >= 0.0F,
        "debris physics must clamp bodies to the floor");
    physics.clear();
    expect(!physics.body(0).active, "debris physics clear must remove all bodies");

    physics.setBody(0, {0.0F, 0.01F, 0.0F}, {0.0F, -2.0F, 0.0F}, 0.5F);
    physics.step(0.1F);
    expect(physics.body(0).velocity.y > 0.0F,
        "debris physics must apply restitution when bodies hit the floor");
}

void testJoltPhysicsWorld() {
    nimbo::physics::JoltPhysicsWorld physics;
    nimbo::physics::JoltPhysicsWorld::BodyHandle floor{};
    nimbo::physics::JoltPhysicsWorld::BodyHandle box{};
    expect(
        physics.createBox(floor, {0.0F, -0.5F, 0.0F}, {5.0F, 0.5F, 5.0F}, false),
        "Jolt must create a static floor");
    expect(
        physics.createBox(box, {0.0F, 2.0F, 0.0F}, {0.5F, 0.5F, 0.5F}),
        "Jolt must create a dynamic box");

    const float initialHeight = physics.bodyPosition(box).y;
    physics.step(0.5F);
    expect(physics.bodyPosition(box).y < initialHeight,
        "Jolt must integrate gravity for dynamic bodies");

    const auto hit = physics.raycast({0.0F, 5.0F, 0.0F}, {0.0F, -1.0F, 0.0F}, 10.0F);
    expect(hit.hit, "Jolt must return hits for raycasts");
    expect(hit.normal.y > 0.9F, "Jolt raycast on floor must return upward normal");

    nimbo::physics::JoltPhysicsWorld::BodyHandle ramp{};
    const float angle = 30.0F * 3.14159265F / 180.0F;
    const nimbo::physics::Quaternion rampRot{
        std::sin(angle * 0.5F), 0.0F, 0.0F, std::cos(angle * 0.5F)};
    expect(
        physics.createOrientedBox(ramp, {0.0F, 1.0F, 0.0F}, {2.0F, 0.2F, 4.0F}, rampRot, false),
        "Jolt must create oriented static box for ramps");

    physics.destroyBody(ramp);
    physics.destroyBody(box);
    physics.destroyBody(floor);
}

void testWorldMapDefinition() {
    using namespace nimbo::world;

    MapDefinition map;
    map.name = "TestLargeMap";
    map.bounds = {{-40.0F, 0.0F, -40.0F}, {40.0F, 20.0F, 40.0F}};

    expect(map.bounds.contains({0.0F, 5.0F, 0.0F}), "bounds must contain center point");
    expect(!map.bounds.contains({-50.0F, 0.0F, 0.0F}), "bounds must reject point outside minimum X");

    StaticRamp ramp{"MainRamp", {0.0F, 0.0F, 0.0F}, 4.0F, 8.0F, 4.0F, {0.0F, 0.0F, -1.0F}};
    expect(ramp.slopeAngleDegrees() > 25.0F && ramp.slopeAngleDegrees() < 28.0F,
        "ramp slope angle must match atan2(4, 8) in degrees");
    expect(ramp.surfaceLength() > 8.9F && ramp.surfaceLength() < 9.0F,
        "ramp surface length must equal sqrt(8^2 + 4^2)");

    StaircaseDefinition stairs{"TowerStairs", {0.0F, 0.0F, 0.0F}, 3.0F, 0.25F, 0.35F, 8, {0.0F, 0.0F, -1.0F}};
    auto steps = stairs.generateStepBoxes();
    expect(steps.size() == 8, "staircase must generate 8 step boxes");
    expect(steps.front().position.y < steps.back().position.y,
        "first step must be lower than last step");

    map.staircases.push_back(stairs);
    map.staticBoxes.push_back({"Floor", {0.0F, -0.5F, 0.0F}, {40.0F, 0.5F, 40.0F}});
    auto allBoxes = map.allCollisionBoxes();
    expect(allBoxes.size() == 9, "allCollisionBoxes must aggregate floor and steps");

    LadderDefinition ladder{"TowerLadder", {0.0F, 0.0F, -10.0F}, 8.0F, 1.2F, 0.6F, {0.0F, 0.0F, 1.0F}};
    expect(ladder.contains({0.0F, 2.0F, -9.8F}), "ladder must contain point in front of rungs");
    expect(!ladder.contains({0.0F, 10.0F, -9.8F}), "ladder must reject point above top");
    expect(!ladder.contains({2.0F, 2.0F, -9.8F}), "ladder must reject point outside width");
}

void testDestructionAudioRouter() {
    nimbo::gameplay::fps::FpsGame game;
    game.fire(nimbo::gameplay::fps::WeaponKind::Hitscan);
    RecordingAudio audio;
    nimbo::audio::DestructionAudioRouter router;
    const auto sequence = router.consume(game.destructionEventsSince(0), 0, audio);
    expect(sequence == game.lastDestructionEvent()->sequence,
        "audio router must advance to the newest destruction event");
    expect(audio.played.size() == 1, "audio router must play impact audio once");
    const std::size_t playedBefore = audio.played.size();
    router.consume(game.destructionEventsSince(sequence), sequence, audio);
    expect(audio.played.size() == playedBefore,
        "audio router must not replay consumed events");
}

void testDestructionReplication() {
    nimbo::gameplay::fps::FpsGame game;
    game.fire(nimbo::gameplay::fps::WeaponKind::Hitscan);
    const auto& event = *game.lastDestructionEvent();
    const auto packet = nimbo::networking::packetFromEvent(event);
    const std::string encoded = nimbo::networking::encode(packet);

    nimbo::networking::DestructionEventPacket decoded;
    expect(nimbo::networking::decode(encoded, decoded),
        "destruction event payload must decode");
    const auto replicated = nimbo::networking::eventFromPacket(decoded);
    expect(replicated.sequence == event.sequence,
        "replicated event must preserve its sequence");
    expect(replicated.material == event.material && replicated.state == event.state,
        "replicated event must preserve material and state");
    expect(replicated.impactSound == event.impactSound,
        "replicated event must restore material audio metadata");
    expect(!nimbo::networking::decode(encoded + " trailing", decoded),
        "destruction payload must reject trailing data");
}

void testFpsGameTraversalIntegration() {
    using namespace nimbo::gameplay;
    FpsGame game;

    std::vector<TraversalBox> boxes{
        {{0.0F, 1.5F, -5.0F}, {5.0F, 1.5F, 0.2F}}, // Parede alta
        {{0.0F, 0.125F, 2.0F}, {2.0F, 0.125F, 0.5F}} // Degrau de 0.25m
    };
    std::vector<TraversalRamp> ramps{
        {{8.0F, 0.0F, 4.0F}, 3.5F, 10.0F, 2.5F, {0.0F, 0.0F, -1.0F}}
    };
    std::vector<LadderZone> ladders{
        {{0.0F, 0.0F, -2.0F}, 6.0F, 1.4F, 0.8F, {0.0F, 0.0F, 1.0F}}
    };

    game.setStaticEnvironment(boxes, ramps, ladders);
    expect(game.worldBoxes().size() == 2, "world boxes must be stored");
    expect(game.worldRamps().size() == 1, "world ramps must be stored");
    expect(game.worldLadders().size() == 1, "world ladders must be stored");

    // 1. Teste de escada vertical na demo
    // Posiciona o jogador em frente à escada (Z = -1.8, normal aponta para Z+) olhando para ela (yaw para Z-)
    FpsGameSnapshot snap = game.snapshot();
    snap.player.position = {0.0F, 0.0F, -1.8F};
    snap.player.yaw = 3.14159265F; // Olhando para o norte (Z-)
    snap.player.bodyYaw = snap.player.yaw;
    game.restore(snap);

    InputSnapshot climbForwardInput;
    climbForwardInput.moveForward = true;
    game.update(0.1F, climbForwardInput);
    expect(game.ladder().onLadder(), "player facing ladder must attach when pressing forward");

    // Subir na escada
    const float yBefore = game.player().position.y;
    game.update(0.5F, climbForwardInput);
    expect(game.player().position.y > yBefore, "pressing forward on ladder must climb up in Y");

    // Pular para desanexar
    InputSnapshot jumpOffInput;
    jumpOffInput.jump = true;
    game.update(0.016F, jumpOffInput);
    expect(!game.ladder().onLadder(), "jumping while on ladder must detach player");

    // 2. Teste de step-up automático em degrau
    snap = game.snapshot();
    snap.player.position = {0.0F, 0.0F, 2.8F};
    snap.player.yaw = 3.14159265F;
    snap.player.bodyYaw = snap.player.yaw;
    snap.player.grounded = true;
    game.restore(snap);

    // Anda em direção ao degrau em Z=2.0
    for (int i = 0; i < 15; ++i) {
        game.update(0.05F, climbForwardInput);
    }
    expect(game.player().position.y >= 0.25F, "walking forward into 0.25m step must step-up");

    // 3. Teste explícito de movimentação WASD livre na arena
    game.reset();
    const auto p0 = game.player().position;
    InputSnapshot wInput; wInput.moveForward = true;
    game.update(0.1F, wInput);
    expect(game.player().position.z < p0.z, "W key must move player forward");

    InputSnapshot sInput; sInput.moveBackward = true;
    game.update(0.2F, sInput);
    expect(game.player().position.z > p0.z - 0.5F, "S key must move player backward");

    const float xBeforeD = game.player().position.x;
    InputSnapshot dInput; dInput.moveRight = true;
    game.update(0.1F, dInput);
    expect(game.player().position.x > xBeforeD, "D key must move player right");

    InputSnapshot aInput; aInput.moveLeft = true;
    game.update(0.1F, aInput);
    game.update(0.1F, aInput);
    expect(game.player().position.x < xBeforeD, "A key must move player left");
}

void testDemoTrainingArenaAsset() {
    auto& assetMgr = nimbo::core::AssetManager::defaultManager();
    const auto arenaFile = assetMgr.resolve("assets://maps/training_arena.map");
    if (std::filesystem::exists(arenaFile)) {
        const auto map = nimbo::world::MapLoader::loadFromFile(arenaFile);
        expect(map.name == "TrainingArena", "demo training arena map name must be TrainingArena");
        expect(!map.staticBoxes.empty(), "demo training arena must have static boxes");
        expect(!map.ramps.empty(), "demo training arena must have ramps");
        if (!map.ramps.empty()) {
            expect(map.ramps[0].height >= 2.0F, "ramp must have height >= 2.0m");
            expect(map.ramps[0].length >= 8.0F, "ramp must have length >= 8.0m");
            expect(map.ramps[0].direction.z < -0.9F, "ramp must ascend in -Z direction");
        }
        expect(!map.ladders.empty(), "demo training arena must have ladders");
        expect(map.entities.size() >= 4, "demo training arena must have at least 4 entities");

        bool foundPlayerSpawnInRoom = false;
        for (const auto& ent : map.entities) {
            if (ent.type == "player_spawn") {
                // In TrenchBroom the player was moved inside the room (X around -20, Z around -0.5)
                if (ent.position.x < -15.0F && ent.position.x > -29.0F) {
                    foundPlayerSpawnInRoom = true;
                }
            }
        }
        expect(foundPlayerSpawnInRoom, "player_spawn must be inside the room from TrenchBroom edit");
    }
}

} // namespace

int main() {
#ifdef _MSC_VER
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
    testMovementAndJump();
    testConfigurableJumpStrength();
    testJumpCeilingCollision();
    testEngineJumpController();
    testFlightMobility();
    testTeleportMobility();
    testViewAndBodyFollow();
    testStrafeMovement();
    testMovementBounds();
    testHitscanDamageAndReset();
    testProjectileDamage();
    testExternalProjectilePhysics();
    testDestructionNavigationRouter();
    testPause();
    testMaterialDestruction();
    testMaterialNpcs();
    testFpsGameSave();
    testFileSaveStore();
    testDeterministicDebrisPhysics();
    testJoltPhysicsWorld();
    testWorldMapDefinition();
    testFpsGameTraversalIntegration();
    testDestructionAudioRouter();
    testDestructionReplication();
    testDemoTrainingArenaAsset();

    if (failures != 0) {
        return 1;
    }

    std::cout << "Gameplay tests passed\n";
    return 0;
}
