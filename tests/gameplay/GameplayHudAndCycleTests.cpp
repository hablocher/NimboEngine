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
#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

namespace {
using namespace nimbo::gameplay::fps;
using namespace nimbo::test_support;
void testPhysicsDebrisPersistenceEngine() {
    using namespace nimbo::persistence;

    MemorySaveStore store;
    DummyPhysicsWorld physWorld;

    std::array<nimbo::physics::IRigidBodyWorld::BodyHandle, 3> handles{1, 2, 3};
    std::array<bool, 3> active{true, false, true};

    std::array<std::span<const nimbo::physics::IRigidBodyWorld::BodyHandle>, 1> groups{handles};
    std::array<std::span<const bool>, 1> activeGroups{active};

    const bool saved = PhysicsDebrisPersistence::save(
        store,
        PhysicsDebrisPersistence::kDefaultSlot,
        physWorld,
        groups,
        activeGroups);
    expect(saved, "PhysicsDebrisPersistence::save should succeed");
    expect(store.exists(PhysicsDebrisPersistence::kDefaultSlot), "store should contain saved physics slot");

    std::vector<std::vector<SavedDebrisBodyRecord>> loadedRecords;
    const bool loaded = PhysicsDebrisPersistence::loadRecords(
        store,
        PhysicsDebrisPersistence::kDefaultSlot,
        1,
        10,
        loadedRecords);
    expect(loaded, "PhysicsDebrisPersistence::loadRecords should succeed");
    expect(loadedRecords.size() == 1, "loaded records must contain 1 group");
    expect(loadedRecords[0].size() == 2, "group must have exactly 2 active debris records");

    std::array<nimbo::physics::IRigidBodyWorld::BodyHandle, 3> reloadedHandles{};
    std::array<bool, 3> reloadedActive{};
    const bool spawned = PhysicsDebrisPersistence::spawnLoadedBodies(
        physWorld,
        loadedRecords[0],
        0.2F,
        0.5F,
        {0.1F, 0.1F, 0.1F},
        reloadedHandles,
        reloadedActive);
    expect(spawned, "spawnLoadedBodies should succeed");
    expect(reloadedActive[0], "reloaded body 0 should be active");
    expect(!reloadedActive[1], "reloaded body 1 should be inactive");
    expect(reloadedActive[2], "reloaded body 2 should be active");
}

void testAdditionalFpsEngineComponents() {
    using namespace nimbo::gameplay;

    // 1. FpsWeaponMotion::updateWithPosition
    FpsWeaponMotion weaponMotion;
    weaponMotion.updateWithPosition(0.016F, {0.0F, 0.0F, 0.0F}, true);
    expect(weaponMotion.bobbingTime() == 0.0F, "stationary weapon motion should have zero bobbing");
    weaponMotion.updateWithPosition(0.016F, {0.1F, 0.0F, 0.0F}, true);
    expect(weaponMotion.bobbingTime() > 0.0F, "moving weapon motion should advance bobbing");

    // 2. TimedNodeTracer & TimedNodeEffect
    DummyNode tracerNode;
    TimedNodeTracer nodeTracer;
    expect(!nodeTracer.active(), "tracer should start inactive");
    nodeTracer.trigger(tracerNode, {0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 10.0F}, 0.12F, 0.05F);
    expect(nodeTracer.active(), "tracer should be active after trigger");
    expect(tracerNode.visible_, "node should be visible after trigger");
    nodeTracer.update(0.15F, &tracerNode);
    expect(!nodeTracer.active(), "tracer should expire after elapsed duration");
    expect(!tracerNode.visible_, "node should be hidden after expiration");

    DummyNode effectNode;
    TimedNodeEffect nodeEffect;
    nodeEffect.trigger(effectNode, 0.10F);
    expect(nodeEffect.active(), "effect should be active after trigger");
    expect(effectNode.visible_, "effect node should be visible");
    nodeEffect.update(0.12F, &effectNode);
    expect(!nodeEffect.active(), "effect should expire after elapsed time");
    expect(!effectNode.visible_, "effect node should be hidden");

    // 3. ImpactFxController
    ImpactFxController impactFx;
    DummyNode impactNode;
    std::array<ImpactFxSlot, 1> slots{ImpactFxSlot{&impactNode, nullptr}};
    expect(!impactFx.active(), "impact fx should start inactive");
    impactFx.trigger(0, {1.0F, 2.0F, 3.0F}, slots, 0.10F);
    expect(impactFx.active(), "impact fx should be active");
    expect(impactNode.visible_, "impact node should be visible");
    expect(impactNode.pos_.x == 1.0F && impactNode.pos_.y == 2.0F && impactNode.pos_.z == 3.0F, "impact node position should match");
    impactFx.update(0.12F, slots);
    expect(!impactFx.active(), "impact fx should expire");
    expect(!impactNode.visible_, "impact node should be hidden");

    // 4. FpsTelemetry::format
    FpsTelemetryData teleData{};
    teleData.mode = "LADDER";
    teleData.altitude = 4.25F;
    teleData.health = 85.0F;
    const std::string hudText = FpsTelemetry::format(teleData);
    expect(hudText.find("Mode: LADDER") != std::string::npos, "telemetry text must contain mode");
    expect(hudText.find("Alt(Y): 4.25m") != std::string::npos, "telemetry text must contain altitude");
    expect(hudText.find("Health: 85") != std::string::npos, "telemetry text must contain health");

    // 5. DebrisManager::countActiveDebris
    std::array<std::array<bool, 3>, 2> debrisActive{
        std::array<bool, 3>{true, false, true},
        std::array<bool, 3>{false, true, false}
    };
    const std::size_t count = DebrisManager::countActiveDebris(debrisActive);
    expect(count == 3, "countActiveDebris should count exactly 3 active elements");
}


void testFpsSaveCoordinatorEngine() {
    using namespace nimbo::persistence;

    MemorySaveStore store;
    DummyPhysicsWorld physWorld;

    struct MockSessionNpc {
        nimbo::gameplay::MaterialKind material{nimbo::gameplay::MaterialKind::Concrete};
    };

    struct MockSessionState {
        int score{42};
        bool alive{true};
        nimbo::gameplay::DestructionState destructionState_{nimbo::gameplay::DestructionState::Destroyed};
        std::array<MockSessionNpc, 1> npcs_{MockSessionNpc{nimbo::gameplay::MaterialKind::Concrete}};

        const std::array<MockSessionNpc, 1>& npcs() const noexcept { return npcs_; }
        nimbo::gameplay::DestructionState targetDestructionState(std::size_t) const noexcept { return destructionState_; }
    } sessionState;

    struct MockSessionSavePolicy {
        static bool save(const MockSessionState& state, ISaveStore& s, const std::string& slot) {
            return s.save(slot, state.alive ? "ALIVE" : "DEAD");
        }
        static bool load(MockSessionState& state, const ISaveStore& s, const std::string& slot) {
            std::string val;
            if (!s.load(slot, val)) return false;
            state.alive = (val == "ALIVE");
            return true;
        }
    };

    std::array<std::array<nimbo::physics::IRigidBodyWorld::BodyHandle, 2>, 1> handles{{{1, 2}}};
    std::array<std::array<bool, 2>, 1> active{{{true, true}}};

    // Salvar sessão
    const bool saved = FpsSaveCoordinator::saveSession<MockSessionState, MockSessionSavePolicy>(
        sessionState,
        store,
        "slot_test",
        &physWorld,
        handles,
        active);
    expect(saved, "FpsSaveCoordinator::saveSession should succeed");
    expect(store.exists("slot_test"), "gameplay slot should exist");
    expect(store.exists(PhysicsDebrisPersistence::kDefaultSlot), "debris physics slot should exist");

    // Alterar estado e carregar
    sessionState.alive = false;
    std::array<std::array<nimbo::physics::IRigidBodyWorld::BodyHandle, 2>, 1> reloadHandles{{{0, 0}}};
    std::array<std::array<bool, 2>, 1> reloadActive{{{false, false}}};
    std::array<bool, 1> reloadInitialized{true};

    const bool loaded = FpsSaveCoordinator::loadSession<MockSessionState, MockSessionSavePolicy>(
        sessionState,
        store,
        "slot_test",
        &physWorld,
        reloadHandles,
        reloadActive,
        reloadInitialized);
    expect(loaded, "FpsSaveCoordinator::loadSession should succeed");
    expect(sessionState.alive, "sessionState.alive should be restored to true");
    expect(reloadInitialized[0], "reloadInitialized should be true because target was destroyed and debris restored");
}


void testFpsInputBridgeAndPresenters() {
    using namespace nimbo::gameplay;

    // 1. Teste FpsInputBridge
    FpsInputBridge inputBridge;
    DummyHud hud;

    // Mouse não capturado: primeiro clique deve capturar o mouse
    hud.setHelpVisible(true);
    hud.setMouseCaptured(false);
    nimbo::renderer::MouseButtonEvent click{nimbo::renderer::MouseButton::Left};
    expect(inputBridge.handleMousePressed(click, &hud), "handleMousePressed should handle initial click");
    expect(hud.isMouseCaptured(), "initial click must capture mouse");
    expect(!hud.isHelpVisible(), "initial click must hide help screen");

    // Injeção de tecla de locomoção
    nimbo::renderer::KeyEvent keyW{'w', false, false, false, false};
    inputBridge.handleKeyPressed(keyW, &hud);
    const auto actions = inputBridge.processFrame(0.0F, 0.0F, &hud);
    expect(actions.locomotion.moveForward, "W key should produce moveForward locomotion action");
    inputBridge.handleKeyReleased(keyW);
    inputBridge.endFrame();

    // 2. Teste FpsHudPresenter
    FpsHudState hudState;
    hudState.modeDescription = "ANDANDO";
    hudState.playerHealth = 100.0F;
    hudState.playerElevationY = 2.5F;
    hudState.activeWeaponName = "RAIO CINETICO";
    FpsHudPresenter::update(hud, hudState);
    expect(!hud.statusText_.empty(), "FpsHudPresenter must write status text to IHud");

    // 3. Teste FpsWeaponPresenter
    DummyFullScene scene;
    DummySceneNodeWithChildren camNode;
    FpsWeaponPresenter weaponPresenter;
    weaponPresenter.init(scene, camNode);
    weaponPresenter.addLookDelta(1.0F, -0.5F);
    weaponPresenter.update(0.016F, {0.0F, 0.0F, 0.0F}, true, WeaponKind::Hitscan);
    weaponPresenter.triggerShot(WeaponKind::Hitscan, {0.0F, 1.0F, 0.0F}, {0.0F, 1.0F, -10.0F});
    weaponPresenter.triggerTeleport({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 5.0F});

    // 4. Teste FpsProjectilePresenter
    FpsProjectilePresenter projPresenter;
    projPresenter.init(scene);
    DummyPhysicsWorld physWorld;
    const bool synced = projPresenter.sync(physWorld, true, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, -10.0F});
    expect(synced, "syncing projectile body in physical bounds should succeed");
    projPresenter.updateScene(physWorld, true);

    TargetCylinder targetItem;
    targetItem.position = {0.0F, 1.0F, -5.0F};
    targetItem.radius = 0.8F;
    targetItem.halfHeight = 1.5F;
    targetItem.alive = true;
    std::array<TargetCylinder, 1> targets{targetItem};
    projPresenter.checkHits(physWorld, true, targets);
}


void testMenuDamageAndFlashSystem() {
    using namespace nimbo::gameplay::fps;

    // 1. Testa FpsHudPresenter com telemetria detalhada de dano e barra gráfica
    DummyHud hud;
    FpsHudState state;
    state.modeDescription = "ANDANDO";
    state.playerHealth = 65.0F;
    state.playerMaxHealth = 100.0F;
    state.playerStamina = 45.0F;
    state.playerMaxStamina = 100.0F;
    state.playerSprinting = true;
    state.lastDamageTaken = 35.0F;
    state.lastDamageSource = "Fumo de Brasa Sagrada";
    state.totalDamageTaken = 35.0F;

    FpsHudPresenter::update(hud, state);
    expect(hud.statusText_.find("Health: 65/100") != std::string::npos, "status text must format HP with ratio");
    expect(hud.statusText_.find("Stamina: 45/100 (CORRENDO [SHIFT])") != std::string::npos, "status text must format stamina indicator when sprinting");
    expect(hud.statusText_.find("(-35 DANO)") != std::string::npos, "status text must highlight last damage taken");
    expect(hud.statusText_.find("Dano Recente: -35 HP (Fumo de Brasa Sagrada)") != std::string::npos, "status text must identify damage source");
    expect(hud.statusText_.find("Total Sofrido: 35 HP") != std::string::npos, "status text must track cumulative damage");

    // 2. Testa ciclo do menu no HUD
    hud.setMenuContent("TITULO TESTE", "CONTEUDO MENU", true);
    expect(hud.menuTitle_ == "TITULO TESTE", "hud menu title must match");
    expect(hud.menuCanResume_, "hud menu should indicate resume option enabled");

    hud.setMenuVisible(true);
    expect(hud.isMenuVisible(), "hud menu should be visible");

    hud.menuChoice_ = 1;
    expect(hud.pollMenuChoice() == 1, "pollMenuChoice should return 1 (New Game)");
    expect(hud.pollMenuChoice() == 0, "pollMenuChoice should reset to 0 after read");
}


void testNeuralBrainSavePersistence() {
    using namespace nimbo::ai::neural;
    using namespace nimbo::persistence;

    MemorySaveStore store;
    PlayerBehaviorModel model;
    TacticalBanditPolicy policy(12345ULL);

    // Registra alguns dados no modelo
    PlayerTelemetryRecorder telemetry(32, 32);
    for (int i = 0; i < 20; ++i) {
        PlayerTelemetrySample s;
        s.timestamp = i * 0.1F;
        s.position = {0.0F, 0.0F, static_cast<float>(i)};
        s.velocity = {0.0F, 0.0F, 10.0F};
        telemetry.recordSample(s);
        model.update(0.1F, telemetry);
    }

    TacticalPolicyContext ctx;
    ctx.distanceToPlayer = 8.0F;
    policy.recordReward(TacticalActionKind::ExploitOpening, ctx, 1.0F);

    // Salva no MemorySaveStore
    const bool saved = NeuralBrainSave::save(model, policy, store);
    expect(saved, "NeuralBrainSave::save should succeed");
    expect(store.exists(NeuralBrainSave::kDefaultSlot), "neural_brain slot must exist");

    // Restaura em novas instâncias
    PlayerBehaviorModel loadedModel;
    TacticalBanditPolicy loadedPolicy;
    const bool loaded = NeuralBrainSave::load(loadedModel, loadedPolicy, store);
    expect(loaded, "NeuralBrainSave::load should succeed");
    expect(loadedModel.totalTrainSteps() == model.totalTrainSteps(), "train steps must match after restore");
    expect(loadedPolicy.totalDecisions() == policy.totalDecisions(), "total decisions must match after restore");
}

void testDayNightCycleAndEnvironmentLighting() {
    using namespace nimbo::gameplay;

    // 1. Inicialização padrão
    DayNightConfig cfg;
    cfg.initialHour = 8.0F;
    cfg.dayDurationSeconds = 120.0F;
    cfg.timeScale = 1.0F;
    DayNightCycle cycle(cfg);

    expect(std::abs(cycle.hour() - 8.0F) < 0.001F, "DayNightCycle initial hour must be 8.0");
    expect(cycle.currentPhase() == DayPhase::Morning, "Hour 8.0 must be DayPhase::Morning");
    expect(cycle.formatClock() == "08:00", "formatClock for 8.0 must return 08:00");
    expect(dayPhaseToString(DayPhase::Dawn) == "MADRUGADA", "Dawn string must be MADRUGADA");
    expect(dayPhaseToString(DayPhase::Morning) == "MANHA", "Morning string must be MANHA");
    expect(dayPhaseToString(DayPhase::Day) == "DIA", "Day string must be DIA");
    expect(dayPhaseToString(DayPhase::Night) == "NOITE", "Night string must be NOITE");

    // 2. Transições de fase através das 4 etapas do dia
    cycle.setHour(2.5F);
    expect(cycle.currentPhase() == DayPhase::Dawn, "Hour 2.5 must be DayPhase::Dawn");
    cycle.setHour(9.0F);
    expect(cycle.currentPhase() == DayPhase::Morning, "Hour 9.0 must be DayPhase::Morning");
    cycle.setHour(14.0F);
    expect(cycle.currentPhase() == DayPhase::Day, "Hour 14.0 must be DayPhase::Day");
    cycle.setHour(21.0F);
    expect(cycle.currentPhase() == DayPhase::Night, "Hour 21.0 must be DayPhase::Night");

    // 3. Avanço contínuo de tempo com update (120s real = 24h virtual => 1s real = 0.2h virtual)
    cycle.setHour(8.0F);
    cycle.update(10.0F); // 10s * 0.2h/s = +2.0h -> 10.0h
    expect(std::abs(cycle.hour() - 10.0F) < 0.01F, "10s real update must advance 2.0 virtual hours");

    // 4. Wraparound de 24h
    cycle.advanceHours(16.0F); // 10.0 + 16.0 = 26.0 -> 2.0 (Madrugada)
    expect(std::abs(cycle.hour() - 2.0F) < 0.01F, "26.0 virtual hours must wrap around to 2.0");
    expect(cycle.currentPhase() == DayPhase::Dawn, "Wrapped hour 2.0 must be DayPhase::Dawn");

    // 5. Controle de velocidade e ciclagem
    cycle.setTimeScale(1.0F);
    cycle.cycleTimeScale();
    expect(cycle.timeScale() == 2.0F, "cycleTimeScale from 1.0 must become 2.0");
    cycle.cycleTimeScale();
    expect(cycle.timeScale() == 5.0F, "cycleTimeScale from 2.0 must become 5.0");
    cycle.cycleTimeScale();
    expect(cycle.timeScale() == 20.0F, "cycleTimeScale from 5.0 must become 20.0");
    cycle.setTimeScale(1.0F);
    cycle.adjustTimeScale(-1);
    expect(cycle.timeScale() == 0.5F, "Diminuir deve ir de 1x para 0.5x");
    cycle.adjustTimeScale(-1);
    expect(cycle.timeScale() == 0.25F, "Diminuir deve ir de 0.5x para 0.25x");
    cycle.adjustTimeScale(-1);
    expect(cycle.timeScale() == 0.25F, "Diminuir deve respeitar o mínimo de 0.25x");
    cycle.adjustTimeScale(1);
    expect(cycle.timeScale() == 0.5F, "Aumentar deve ir de 0.25x para 0.5x");
    cycle.adjustTimeScale(1);
    expect(cycle.timeScale() == 1.0F, "Aumentar deve ir de 0.5x para 1x");

    // 6. Pausa e retomada
    cycle.setPaused(true);
    const float pausedHour = cycle.hour();
    cycle.update(5.0F);
    expect(cycle.hour() == pausedHour, "Paused DayNightCycle must not advance time on update");
    cycle.setPaused(false);
    cycle.update(1.0F);
    expect(cycle.hour() != pausedHour, "Unpaused DayNightCycle must advance time on update");

    // 7. Avaliação de iluminação interpolada
    const auto& state = cycle.currentState();
    expect(state.ambientLight.r >= 0.0F && state.ambientLight.r <= 1.0F, "Ambient light R must be in [0, 1]");
    expect(state.ambientLight.g >= 0.0F && state.ambientLight.g <= 1.0F, "Ambient light G must be in [0, 1]");
    expect(state.ambientLight.b >= 0.0F && state.ambientLight.b <= 1.0F, "Ambient light B must be in [0, 1]");
    expect(state.sunColor.r >= 0.0F && state.sunColor.r <= 1.0F, "Sun color R must be in [0, 1]");
    const float sunDirLen = state.sunDirection.length();
    expect(std::abs(sunDirLen - 1.0F) < 0.05F, "Sun direction vector must be normalized");

    // 8. Mecânica celeste 3D e projeção realista de sombras do Sol e da Lua
    // Ao meio-dia (12:00): Sol a pino no céu (+Y), Lua abaixo do chão (-Y)
    cycle.setHour(12.0F);
    const auto& noonState = cycle.currentState();
    expect(noonState.sunPosition.y > 60.0F, "Noon sun must be high in zenith (+Y)");
    expect(noonState.moonPosition.y < -60.0F, "Noon moon must be below horizon (-Y)");
    expect(noonState.sunVisibility > 0.9F, "Noon sun must have full visibility");
    expect(noonState.moonVisibility == 0.0F, "Noon moon must be invisible");
    expect(!noonState.isMoonDominant, "Noon must be sun dominant");
    expect(noonState.sunDirection.y < -0.8F, "Noon light must cast downwards shadows");

    // À meia-noite (00:00): Lua a pino no céu (+Y), Sol abaixo do chão (-Y)
    cycle.setHour(0.0F);
    const auto& midnightState = cycle.currentState();
    expect(midnightState.moonPosition.y > 60.0F, "Midnight moon must be high in zenith (+Y)");
    expect(midnightState.sunPosition.y < -60.0F, "Midnight sun must be below horizon (-Y)");
    expect(midnightState.moonVisibility > 0.9F, "Midnight moon must have full visibility");
    expect(midnightState.sunVisibility == 0.0F, "Midnight sun must be invisible");
    expect(midnightState.isMoonDominant, "Midnight must be moon dominant");
    expect(midnightState.sunDirection.y < -0.8F, "Midnight light must cast downwards shadows from moonlight");

    // 9. Formatação de status para o HUD
    const std::string status = cycle.formatStatus();
    expect(!status.empty(), "formatStatus must return non-empty string");
    expect(status.find("[") != std::string::npos && status.find("]") != std::string::npos,
           "formatStatus must enclose day phase in brackets");
}


} // namespace

int main() {
#if defined(_MSC_VER) && defined(_DEBUG)
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
#endif
    testPhysicsDebrisPersistenceEngine();
    testAdditionalFpsEngineComponents();
    testFpsSaveCoordinatorEngine();
    testFpsInputBridgeAndPresenters();
    testMenuDamageAndFlashSystem();
    testNeuralBrainSavePersistence();
    testDayNightCycleAndEnvironmentLighting();

    if (g_failures != 0) {
        std::cerr << "Failures: " << g_failures << '\n';
        return 1;
    }
    std::cout << "All gameplay HUD, persistence and cycle tests passed\n";
    return 0;
}
