#include "GameplayTestMocks.h"
#include "nimbo/gameplay/Destruction.h"
#include "nimbo/gameplay/Traversal.h"
#include "nimbo/gameplay/TracerManager.h"
#include "nimbo/gameplay/Ballistics.h"
#include "nimbo/gameplay/BotDefense.h"
#include "nimbo/gameplay/HealthComponent.h"
#include "nimbo/gameplay/DebrisManager.h"
#include "nimbo/gameplay/DayNightCycle.h"
#include "nimbo/gameplay/GameplayEventBuffer.h"
#include "nimbo/gameplay/ImpactFxController.h"
#include "nimbo/gameplay/fps/FpsWeaponMotion.h"
#include "nimbo/gameplay/fps/FpsCharacterController.h"
#include "nimbo/gameplay/fps/FpsCameraController.h"
#include "nimbo/gameplay/fps/FpsProjectileController.h"
#include "nimbo/gameplay/fps/FpsTelemetry.h"
#include "nimbo/gameplay/fps/FpsInputBridge.h"
#include "nimbo/gameplay/fps/FpsWeaponPresenter.h"
#include "nimbo/gameplay/fps/FpsProjectilePresenter.h"
#include "nimbo/gameplay/fps/FpsHudPresenter.h"
#include "nimbo/gameplay/fps/FpsTargetPresenter.h"
#include "nimbo/persistence/PhysicsDebrisPersistence.h"
#include "nimbo/persistence/FpsSaveCoordinator.h"
#include "nimbo/persistence/MemorySaveStore.h"
#include "nimbo/persistence/NeuralBrainSave.h"

#include <cmath>
#include <iostream>
#include <vector>

namespace {
using namespace nimbo::gameplay::fps;
using namespace nimbo::test_support;
void testDestructionEngine() {
    using namespace nimbo::gameplay;

    // Perfis de material
    const auto& concreteProfile = materialProfile(MaterialKind::Concrete);
    expect(concreteProfile.maximumHealth == 100.0F, "concrete health must be 100");
    expect(concreteProfile.kind == MaterialKind::Concrete, "material kind must match");
    expect(concreteProfile.maximumFragments > 0, "concrete must yield fragments");

    const auto& woodProfile = materialProfile(MaterialKind::Wood);
    expect(woodProfile.kind == MaterialKind::Wood, "wood kind must match");

    const auto& metalProfile = materialProfile(MaterialKind::Metal);
    expect(metalProfile.kind == MaterialKind::Metal, "metal kind must match");
    expect(metalProfile.fragmentRestitution > woodProfile.fragmentRestitution,
        "metal fragments must have higher restitution than wood");

    const auto& glassProfile = materialProfile(MaterialKind::Glass);
    expect(glassProfile.kind == MaterialKind::Glass, "glass kind must match");

    // DestructibleObject ciclo de dano e estados
    DestructibleObject obj(concreteProfile);
    expect(obj.state() == DestructionState::Intact, "initial state must be Intact");
    expect(obj.health() == 100.0F, "initial health must equal maximumHealth");

    WeaponProfile kineticWeapon{DamageType::Kinetic, 30.0F, 0.0F, 5.0F};
    DamageResult r1 = obj.applyDamage(kineticWeapon);
    expect(r1.accepted, "concrete should accept kinetic damage");
    expect(r1.state == DestructionState::Damaged, "state should transition to Damaged");
    expect(obj.state() == DestructionState::Damaged, "object state should match Damaged");

    WeaponProfile explosiveWeapon{DamageType::Explosive, 40.0F, 1.5F, 0.0F};
    DamageResult r2 = obj.applyDamage(explosiveWeapon);
    expect(r2.state == DestructionState::Fractured, "state should transition to Fractured");

    DamageResult r3 = obj.applyDamage(explosiveWeapon);
    expect(r3.state == DestructionState::Destroyed, "state should transition to Destroyed");
    expect(r3.fragmentsCreated > 0, "fragments must be created on destruction");
    expect(obj.health() == 0.0F, "health should be zero when destroyed");

    // Transição para Debris com tempo
    obj.update(concreteProfile.fragmentLifetimeSeconds + 0.1F);
    expect(obj.state() == DestructionState::Debris, "state should become Debris after lifetime");

    // Reset
    obj.reset();
    expect(obj.state() == DestructionState::Intact, "reset must restore Intact state");
    expect(obj.health() == 100.0F, "reset must restore health");
    expect(obj.fragmentsCreated() == 0, "reset must clear fragments");

    // Restore
    expect(obj.restore(50.0F, DestructionState::Damaged, 0, 0.0F, 0.0F),
        "valid restore must succeed");
    expect(obj.health() == 50.0F, "restored health must match");
    expect(obj.state() == DestructionState::Damaged, "restored state must match");
    expect(obj.restore(0.0F, DestructionState::Destroyed, 4, 2.0F, 1.0F),
        "valid restore of destroyed object must succeed");
    expect(!obj.restore(200.0F, DestructionState::Damaged, 0, 0.0F, 0.0F),
        "restore with health > maximumHealth must fail");
}


void testFpsWeaponMotion() {
    using namespace nimbo::gameplay;

    FpsWeaponMotion motion;
    expect(motion.swayX() == 0.0F, "initial swayX must be 0");
    expect(motion.swayY() == 0.0F, "initial swayY must be 0");
    expect(motion.recoil() == 0.0F, "initial recoil must be 0");

    // Teste de Sway inercial por movimento do mouse
    motion.addLookDelta(10.0F, 5.0F);
    expect(motion.swayX() < 0.0F, "horizontal mouse move must induce negative swayX");
    expect(motion.swayY() > 0.0F, "vertical mouse move must induce positive swayY");

    // Teste de Recoil
    motion.addRecoilImpulse(1.0F);
    expect(motion.recoil() == 1.0F, "recoil impulse must be 1.0");

    // Teste de cálculo de offsets
    const auto offset = motion.calculateLocalOffset();
    expect(offset.z > 0.0F, "recoil must push weapon backward in Z");

    const auto angles = motion.calculateOrientationAngles();
    expect(angles.x < 0.0F, "recoil must elevate weapon pitch");

    // Teste de atualização temporal e amortecimento
    motion.update(0.1F, 5.0F, true);
    expect(motion.recoil() < 1.0F, "recoil must decay over time");
    expect(motion.bobbingTime() > 0.0F, "movement while grounded must advance bobbing time");

    // Teste de repouso (reset)
    motion.reset();
    expect(motion.swayX() == 0.0F, "swayX must be 0 after reset");
    expect(motion.recoil() == 0.0F, "recoil must be 0 after reset");
}

void testTracerManager() {
    using namespace nimbo::gameplay;

    TracerManager tracers;
    expect(tracers.count() == 0, "initial tracer count must be 0");

    const auto id = tracers.spawnTracer(
        {0.0F, 1.0F, 0.0F},
        {0.0F, 1.0F, -10.0F},
        0.20F,
        0.05F);
    expect(id > 0, "spawnTracer must return valid non-zero id");
    expect(tracers.count() == 1, "active tracers must be 1");

    const auto& active = tracers.activeTracers().front();
    expect(std::abs(active.length() - 10.0F) < 0.001F, "tracer length must be 10m");
    expect(active.center().z == -5.0F, "tracer center z must be -5m");
    expect(active.direction().z == -1.0F, "tracer direction must be forward -Z");
    expect(active.lifeRatio() == 1.0F, "initial life ratio must be 1.0");

    // Atualização parcial
    tracers.update(0.10F);
    expect(tracers.count() == 1, "tracer must still be alive after 0.10s");
    expect(std::abs(tracers.activeTracers().front().lifeRatio() - 0.50F) < 0.05F, "life ratio must be ~0.5");

    // Expiração completa
    tracers.update(0.15F);
    expect(tracers.count() == 0, "tracer must expire after total lifetime");
}

void testBallisticsEngine() {
    using namespace nimbo::gameplay;
    namespace physics = nimbo::physics;

    // 1. Dispersão angular (Spread)
    const physics::Vector3 forward{0.0F, 0.0F, -1.0F};
    const auto noSpread = Ballistics::applySpread(forward, 0.0F, 0.5F, 0.5F);
    expect(noSpread.z == -1.0F, "zero spread must preserve forward vector");

    const auto withSpread = Ballistics::applySpread(forward, 0.10F, 1.0F, 0.0F);
    expect(withSpread.x != 0.0F, "spread with positive X sample must deviate in X");
    expect(withSpread.z < 0.0F, "dispersed vector must maintain forward direction");

    // 2. Projétil Balístico com gravidade
    BallisticProjectile proj;
    proj.position = {0.0F, 2.0F, 0.0F};
    proj.velocity = {0.0F, 0.0F, -20.0F};
    proj.gravity = -10.0F;
    proj.active = true;

    proj.update(0.5F);
    expect(proj.position.z == -10.0F, "projectile must travel 10m forward in 0.5s at 20m/s");
    expect(proj.velocity.y == -5.0F, "gravity of -10m/s2 for 0.5s must yield -5m/s velocity");
    expect(proj.position.y < 2.0F, "projectile must fall in Y");

    // 3. Atenuação de dano radial (Falloff)
    const float centerDamage = Ballistics::calculateRadialDamage(0.0F, 5.0F, 100.0F);
    expect(centerDamage == 100.0F, "zero distance must yield max damage");

    const float midDamage = Ballistics::calculateRadialDamage(2.5F, 5.0F, 100.0F);
    expect(std::abs(midDamage - 50.0F) < 0.1F, "mid-distance must yield 50% damage");

    const float outDamage = Ballistics::calculateRadialDamage(6.0F, 5.0F, 100.0F);
    expect(outDamage == 0.0F, "distance outside radius must yield 0 damage");
}

void testHealthComponent() {
    using namespace nimbo::gameplay;

    HealthComponent health({100.0F, 0.20F, false}); // 100 HP, 20% de armadura
    expect(health.isAlive(), "entity must start alive");
    expect(health.currentHealth() == 100.0F, "current health must be 100");

    bool tookDamage = false;
    float recordedDamage = 0.0F;
    health.setOnDamaged([&](float dmg, DamageType) {
        tookDamage = true;
        recordedDamage = dmg;
    });

    bool died = false;
    health.setOnDeath([&]() {
        died = true;
    });

    // 50 de dano com 20% armadura = 40 de dano real
    const float dealt = health.applyDamage(50.0F, DamageType::Kinetic);
    expect(dealt == 40.0F, "50 damage with 20% armor must deal 40 damage");
    expect(health.currentHealth() == 60.0F, "remaining health must be 60");
    expect(tookDamage, "onDamaged callback must fire");
    expect(recordedDamage == 40.0F, "recorded damage must match");
    expect(!died, "entity must not die yet");

    // Cura
    const float healed = health.heal(20.0F);
    expect(healed == 20.0F, "must heal 20 HP");
    expect(health.currentHealth() == 80.0F, "health after heal must be 80");

    // Dano letal
    health.applyDamage(100.0F, DamageType::Explosive);
    expect(health.isDead(), "excessive damage must kill entity");
    expect(died, "onDeath callback must fire upon death");

    // Reset
    health.reset();
    expect(health.isAlive(), "reset must restore entity to full health");
    expect(health.currentHealth() == 100.0F, "reset must restore 100 HP");
}


void testWeaponAndTracerHelpers() {
    DummyNode weaponNode;
    nimbo::gameplay::fps::FpsWeaponMotion weaponMotion;
    weaponMotion.applyToNode(weaponNode, nimbo::physics::Vector3{0.0F, 1.5F, 0.0F});
    expect(weaponNode.pos_.y > 1.0F, "weapon pos Y should reflect eye height and offset");

    DummyNode tracerNode;
    nimbo::gameplay::TracerManager::applyToNode(
        tracerNode,
        nimbo::physics::Vector3{0.0F, 1.0F, 0.0F},
        nimbo::physics::Vector3{10.0F, 1.0F, 0.0F},
        0.05F);
    expect(tracerNode.visible_, "tracer must be visible after applyToNode");
    expect(tracerNode.pos_.x == 5.0F, "tracer midpoint X should be 5.0");
    expect(tracerNode.scale_.x == 0.05F, "tracer thickness should be applied");
}

void testDebrisManagerEngine() {
    DummyPhysicsWorld physWorld;
    std::array<nimbo::physics::IRigidBodyWorld::BodyHandle, 6> bodies{};
    std::array<bool, 6> active{};
    std::array<DummyNode, 6> dummyNodes;
    std::array<nimbo::renderer::ISceneNode*, 6> nodes{};
    for (std::size_t i = 0; i < 6; ++i) {
        nodes[i] = &dummyNodes[i];
    }

    nimbo::gameplay::DebrisManager::spawnDebrisBodies(
        physWorld,
        nimbo::physics::Vector3{0.0F, 0.0F, 0.0F},
        nimbo::gameplay::MaterialKind::Concrete,
        6,
        bodies,
        active);

    for (std::size_t i = 0; i < 6; ++i) {
        expect(bodies[i] != 0, "debris body handle must be valid");
        expect(active[i], "debris body must be marked active");
    }

    std::size_t visibleCount = 0;
    nimbo::gameplay::DebrisManager::updateDebrisVisuals(
        physWorld,
        nimbo::physics::Vector3{0.0F, 0.0F, 0.0F},
        bodies,
        active,
        nodes,
        visibleCount,
        24,
        true,
        6);
    expect(visibleCount == 6, "all 6 debris items must be accounted in visible budget");
    for (auto& n : dummyNodes) {
        expect(n.visible_, "debris node must be visible within budget");
    }

    nimbo::gameplay::DebrisManager::clearDebrisBodies(physWorld, bodies, active);
    for (std::size_t i = 0; i < 6; ++i) {
        expect(bodies[i] == 0, "debris body handle should be cleared to 0");
        expect(!active[i], "debris body active flag should be false");
    }
}



void testFpsProjectileControllerEngine() {
    using namespace nimbo::gameplay;

    // 1. Cálculo de Spawn
    nimbo::physics::Vector3 spawnPos{};
    nimbo::physics::Vector3 spawnVel{};
    FpsProjectileController::calculateSpawnTransform(
        {0.0F, 1.5F, 0.0F},
        0.0F, // pitch reto
        0.0F, // yaw apontando para Z
        0.5F,
        20.0F,
        spawnPos,
        spawnVel);

    expect(std::abs(spawnPos.x) < 0.001F, "spawn pos X must be 0");
    expect(std::abs(spawnPos.y - 1.5F) < 0.001F, "spawn pos Y must match eye height");
    expect(std::abs(spawnPos.z - 0.5F) < 0.001F, "spawn pos Z must be forward by 0.5m");
    expect(std::abs(spawnVel.z - 20.0F) < 0.001F, "spawn vel Z must be 20.0m/s");

    // 2. Colisão Cilíndrica
    std::array<TargetCylinder, 2> targets{
        TargetCylinder{{0.0F, 1.0F, 10.0F}, 0.8F, 1.8F, true},
        TargetCylinder{{10.0F, 1.0F, 10.0F}, 0.8F, 1.8F, false} // morto
    };

    const std::size_t hit1 = FpsProjectileController::checkCylinderHit({0.1F, 1.2F, 10.0F}, targets);
    expect(hit1 == 0, "projectile must hit target 0");

    const std::size_t hitDead = FpsProjectileController::checkCylinderHit({10.1F, 1.2F, 10.0F}, targets);
    expect(hitDead == targets.size(), "projectile must ignore dead target");

    const std::size_t hitMiss = FpsProjectileController::checkCylinderHit({0.0F, 5.0F, 10.0F}, targets);
    expect(hitMiss == targets.size(), "projectile out of height range must miss");

    // 3. Sincronização de Corpo Físico
    DummyPhysicsWorld physWorld;
    DummyNode projNode;
    nimbo::physics::IRigidBodyWorld::BodyHandle handle{0};
    bool active{false};

    const bool ok = FpsProjectileController::syncPhysicalBody(
        physWorld,
        true,
        {0.0F, 1.0F, 0.0F},
        {0.0F, 0.0F, 10.0F},
        handle,
        active,
        &projNode);
    expect(ok, "syncPhysicalBody should succeed");
    expect(active, "projectile body should become active");
    expect(handle != 0, "projectile body handle should be non-zero");

    const bool expired = FpsProjectileController::syncPhysicalBody(
        physWorld,
        true,
        {0.0F, -0.1F, 0.0F},
        {0.0F, 0.0F, 10.0F},
        handle,
        active,
        &projNode,
        0.05F,
        20.0F);
    (void)expired;

    // Desativação
    FpsProjectileController::syncPhysicalBody(
        physWorld,
        false,
        {},
        {},
        handle,
        active,
        &projNode);
    expect(!active, "projectile body should be inactive after disabling");

    // 4. Seleção Hitscan
    const std::size_t hitscanHit = FpsProjectileController::selectHitscanCylinder(
        {0.0F, 0.0F, 0.0F},
        0.0F, // apontando para Z positivo
        targets);
    expect(hitscanHit == 0, "hitscan should select target 0 directly in front");

    // 5. Cálculo de Raycast End
    const auto rayEnd = FpsProjectileController::calculateRaycastEnd(
        physWorld,
        {0.0F, 1.5F, 0.0F},
        0.0F,
        0.0F,
        25.0F);
    expect(std::abs(rayEnd.z - 25.0F) < 0.01F, "raycast end Z should reach maxDistance without obstacle");
}


void testGameplayEventBufferEngine() {
    using namespace nimbo::gameplay;

    struct TestEvent {
        std::uint64_t sequence{0};
        int id{0};
        float value{0.0F};
    };

    GameplayEventBuffer<TestEvent, 4> buffer;
    expect(buffer.empty(), "buffer should start empty");
    expect(buffer.size() == 0, "size should be 0");
    expect(buffer.capacity() == 4, "capacity should be 4");
    expect(!buffer.lastEvent().has_value(), "lastEvent on empty buffer should be empty");

    buffer.push(TestEvent{1, 1, 10.0F});
    expect(!buffer.empty(), "buffer should not be empty after push");
    expect(buffer.size() == 1, "buffer size should be 1");
    expect(buffer.lastEvent().has_value() && buffer.lastEvent()->id == 1, "lastEvent should have id 1");

    buffer.push(TestEvent{2, 2, 20.0F});
    buffer.push(TestEvent{3, 3, 30.0F});
    buffer.push(TestEvent{4, 4, 40.0F});
    expect(buffer.full(), "buffer should be full at capacity 4");
    expect(buffer.size() == 4, "buffer size should be 4");

    auto recent = buffer.eventsSince(2);
    expect(recent.size() == 2, "eventsSince(2) should return 2 events");
    expect(recent[0].id == 3 && recent[1].id == 4, "eventsSince should return events 3 and 4");

    // Overflow / circular retention
    buffer.push(TestEvent{5, 5, 50.0F});
    expect(buffer.size() == 4, "buffer size stays capped at 4");
    expect(buffer.lastEvent()->id == 5, "lastEvent should now be 5");

    auto sinceOld = buffer.eventsSince(0);
    expect(sinceOld.size() == 4, "eventsSince(0) after overflow should return available window of 4");
    expect(sinceOld[0].id == 2 && sinceOld[3].id == 5, "events should be [2, 3, 4, 5]");

    buffer.clear();
    expect(buffer.empty(), "buffer should be empty after clear");
    expect(buffer.size() == 0, "size should be 0 after clear");
}

void testDebrisManagerSyncTargetDebrisEngine() {
    using namespace nimbo::gameplay;

    DummyPhysicsWorld physWorld;
    std::array<nimbo::physics::IRigidBodyWorld::BodyHandle, 3> bodies{};
    std::array<bool, 3> active{};
    std::array<DummyNode, 3> dummyNodes;
    std::array<nimbo::renderer::ISceneNode*, 3> nodes{&dummyNodes[0], &dummyNodes[1], &dummyNodes[2]};
    bool initialized = false;
    std::size_t visibleCount = 0;
    nimbo::physics::Vector3 origin{0.0F, 1.0F, 0.0F};

    // 1. Alvo intacto (showDebris = false) -> nada spawnado
    DebrisManager::syncTargetDebris(
        physWorld,
        origin,
        MaterialKind::Concrete,
        false,
        3,
        initialized,
        bodies,
        active,
        nodes,
        visibleCount,
        24);
    expect(!initialized, "initialized should remain false when showDebris is false");
    expect(!active[0] && !active[1] && !active[2], "no debris should be active when not showing debris");

    // 2. Alvo destruído (showDebris = true) -> spawn de detritos
    visibleCount = 0;
    DebrisManager::syncTargetDebris(
        physWorld,
        origin,
        MaterialKind::Concrete,
        true,
        3,
        initialized,
        bodies,
        active,
        nodes,
        visibleCount,
        24);
    expect(initialized, "initialized should become true when debris are spawned");
    expect(active[0] && active[1] && active[2], "all debris should be active");
    expect(bodies[0] != 0 && bodies[1] != 0 && bodies[2] != 0, "body handles must be valid");
    expect(visibleCount == 3, "visibleCount should account for 3 debris");

    // 3. Alvo restaurado (showDebris = false) -> limpeza
    visibleCount = 0;
    DebrisManager::syncTargetDebris(
        physWorld,
        origin,
        MaterialKind::Concrete,
        false,
        3,
        initialized,
        bodies,
        active,
        nodes,
        visibleCount,
        24);
    expect(!initialized, "initialized should be reset to false");
    expect(!active[0] && !active[1] && !active[2], "all debris should be cleared");
}


void testFpsTargetPresenterEngine() {
    using namespace nimbo::gameplay;

    DummyFullScene scene;
    DummyPhysicsWorld physWorld;

    FpsTargetPresenter<2, 8> targetPresenter;

    std::array<FpsTargetConfig, 2> configs{
        FpsTargetConfig{"Target0", "Mat0", "DefeatedMat", {1,1,1,1}, {1,2,1}, 0.8F, 2.0F, MaterialKind::Concrete},
        FpsTargetConfig{"Target1", "Mat1", "DefeatedMat", {1,1,1,1}, {1,2,1}, 0.8F, 2.0F, MaterialKind::Wood}
    };
    std::array<nimbo::physics::Vector3, 2> initialPos{
        nimbo::physics::Vector3{0.0F, 0.0F, -5.0F},
        nimbo::physics::Vector3{5.0F, 0.0F, -5.0F}
    };

    targetPresenter.init(scene, &physWorld, configs, initialPos);
    expect(targetPresenter.countActiveDebris() == 0, "debris count must be 0 initially");

    std::array<FpsTargetStateView, 2> stateViews{
        FpsTargetStateView{initialPos[0], true, MaterialKind::Concrete, DestructionState::Intact, 0},
        FpsTargetStateView{initialPos[1], true, MaterialKind::Wood, DestructionState::Intact, 0}
    };

    targetPresenter.sync(&physWorld, stateViews, 16, std::nullopt, 0.016F);

    auto cylinders = targetPresenter.getCylinderTargets(&physWorld, stateViews);
    expect(cylinders.size() == 2, "must provide 2 target cylinders");
    expect(cylinders[0].alive, "target 0 must be alive in cylinder data");
    expect(cylinders[0].radius == 0.8F, "target 0 radius must match config");
}


void testBotDefenseProfile() {
    using namespace nimbo::gameplay;

    BotDefenseProfile profile;
    profile.enabled = true;
    profile.triggerChance = 0.35F;
    profile.cooldownTime = 2.0F;
    profile.defaultReaction = DefenseReactionKind::Dodge;
    profile.dodgeDistance = 3.0F;
    profile.abilityName = "Esquiva Teste";

    AttackContext ctx;
    ctx.attackerPosition = {0.0F, 0.0F, 0.0F};
    ctx.targetPosition = {0.0F, 0.0F, 10.0F};
    ctx.attackDirection = {0.0F, 0.0F, 1.0F};
    ctx.rawDamage = 50.0F;
    ctx.isHitscan = true;

    // 1. Testa roll acima da chance: não deve defender
    auto missResult = profile.tryDefend(ctx, 0.80F);
    expect(!missResult.defended, "roll above trigger chance must not trigger defense");
    expect(profile.currentCooldownTimer == 0.0F, "failed roll must not start cooldown");

    // 2. Testa roll dentro da chance: deve esquivar
    auto dodgeResult = profile.tryDefend(ctx, 0.20F);
    expect(dodgeResult.defended, "roll within trigger chance must trigger defense");
    expect(dodgeResult.reaction == DefenseReactionKind::Dodge, "reaction must be Dodge");
    expect(dodgeResult.damageMultiplier == 0.0F, "dodge must nullify damage");
    expect(std::abs(dodgeResult.dodgeOffset.x) > 2.0F, "dodge must generate lateral displacement");
    expect(profile.currentCooldownTimer == 2.0F, "cooldown must be set to 2.0s");

    // 3. Testa cooldown: segunda tentativa imediata deve falhar mesmo com roll favorável
    auto cdResult = profile.tryDefend(ctx, 0.10F);
    expect(!cdResult.defended, "cannot defend while cooldown timer is active");

    // 4. Atualiza o tempo e valida término do cooldown
    profile.update(1.0F);
    expect(profile.currentCooldownTimer == 1.0F, "cooldown must decrement with dt");
    profile.update(1.0F);
    expect(profile.currentCooldownTimer == 0.0F, "cooldown must reach 0");

    // 5. Testa reação de Bloqueio (Block)
    profile.defaultReaction = DefenseReactionKind::Block;
    profile.blockDamageMultiplier = 0.25F;
    profile.abilityName = "Bloqueio Teste";

    auto blockResult = profile.tryDefend(ctx, 0.15F);
    expect(blockResult.defended, "block defense must trigger");
    expect(blockResult.reaction == DefenseReactionKind::Block, "reaction must be Block");
    expect(blockResult.damageMultiplier == 0.25F, "block damage multiplier must be 0.25");
    expect(blockResult.dodgeOffset.lengthSquared() == 0.0F, "block must not offset position");
}


} // namespace

int main() {
    testDestructionEngine();
    testFpsWeaponMotion();
    testTracerManager();
    testBallisticsEngine();
    testHealthComponent();
    testWeaponAndTracerHelpers();
    testDebrisManagerEngine();
    testFpsProjectileControllerEngine();
    testGameplayEventBufferEngine();
    testDebrisManagerSyncTargetDebrisEngine();
    testFpsTargetPresenterEngine();
    testBotDefenseProfile();

    if (g_failures != 0) {
        std::cerr << "Failures: " << g_failures << '\n';
        return 1;
    }
    std::cout << "All gameplay combat and destruction tests passed\n";
    return 0;
}
