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
void testJumpEngine() {
    using namespace nimbo::gameplay;

    expect(jumpStrengthName(JumpStrength::Weak) == "WEAK", "Weak name must match");
    expect(jumpStrengthName(JumpStrength::Medium) == "MEDIUM", "Medium name must match");
    expect(jumpStrengthName(JumpStrength::Strong) == "STRONG", "Strong name must match");

    expect(nextJumpStrength(JumpStrength::Weak) == JumpStrength::Medium, "Weak -> Medium");
    expect(nextJumpStrength(JumpStrength::Medium) == JumpStrength::Strong, "Medium -> Strong");
    expect(nextJumpStrength(JumpStrength::Strong) == JumpStrength::Weak, "Strong -> Weak");

    const auto& weak = jumpProfile(JumpStrength::Weak);
    const auto& med = jumpProfile(JumpStrength::Medium);
    const auto& strong = jumpProfile(JumpStrength::Strong);
    expect(weak.initialVelocity < med.initialVelocity, "Weak velocity < Medium velocity");
    expect(med.initialVelocity < strong.initialVelocity, "Medium velocity < Strong velocity");

    JumpController controller;
    expect(controller.strength() == JumpStrength::Medium, "default strength must be Medium");
    expect(controller.jumpVelocity() == med.initialVelocity, "default velocity must match Medium");

    controller.cycleStrength();
    expect(controller.strength() == JumpStrength::Strong, "cycled strength must be Strong");
    expect(controller.jumpVelocity() == strong.initialVelocity, "velocity must match Strong");

    controller.cycleStrength();
    expect(controller.strength() == JumpStrength::Weak, "cycled strength must be Weak");
    expect(controller.jumpVelocity() == weak.initialVelocity, "velocity must match Weak");

    controller.setStrength(JumpStrength::Strong);
    expect(controller.strength() == JumpStrength::Strong, "setStrength must update strength");

    expect(controller.restore(JumpStrength::Weak), "restore valid strength must succeed");
    expect(controller.strength() == JumpStrength::Weak, "restored strength must be Weak");
    expect(!controller.restore(static_cast<JumpStrength>(42)), "restore invalid strength must fail");

    controller.reset();
    expect(controller.strength() == JumpStrength::Medium, "reset must restore Medium strength");
}

void testFlightEngine() {
    using namespace nimbo::gameplay;

    FlightProfile profile{4.0F, 2.0F, 1.0F, 5.0F};
    FlightController controller(profile);

    expect(!controller.active(), "flight must start inactive");
    expect(controller.energy() == 4.0F, "energy must equal maximumEnergySeconds");
    expect(controller.energyRatio() == 1.0F, "energyRatio must be 1.0");

    // Toggle on
    expect(controller.toggle(), "toggle must activate flight");
    expect(controller.active(), "controller must be active");

    // Consumo de energia
    controller.update(1.0F, false);
    expect(std::abs(controller.energy() - 3.0F) < 0.001F, "energy must decrease by deltaSeconds");

    // Velocidade vertical
    expect(controller.verticalVelocity(true, false) == 5.0F, "ascend velocity must be 5.0");
    expect(controller.verticalVelocity(false, true) == -5.0F, "descend velocity must be -5.0");
    expect(controller.verticalVelocity(false, false) == 0.0F, "neutral velocity must be 0.0");

    // Esgotamento
    controller.update(3.0F, false);
    expect(!controller.active(), "flight must deactivate when energy is depleted");
    expect(controller.energy() == 0.0F, "energy must be zero");

    // Tentativa de ativação sem energia suficiente
    expect(!controller.toggle(), "toggle without minimum activation energy must fail");

    // Recarga no chão
    controller.update(1.0F, true);
    expect(controller.energy() == 2.0F, "rechargeRate 2.0 must add 2.0 energy in 1.0s");

    // Teste de Zonas de Voo (FlightZone)
    std::vector<FlightZone> zones{
        {{{0.0F, 0.0F, 0.0F}, {10.0F, 10.0F, 10.0F}}, false} // No-fly zone
    };
    expect(!controller.canFlyAt({5.0F, 5.0F, 5.0F}, zones), "position inside no-fly zone must be denied");
    expect(controller.canFlyAt({15.0F, 5.0F, 5.0F}, zones), "position outside no-fly zone must be permitted");

    // Toggle respeitando permissão
    expect(!controller.toggle(false), "toggle in unpermitted zone must fail");
    expect(controller.toggle(true), "toggle in permitted zone must succeed");

    // Update em zona proibida desativa voo
    controller.update(0.1F, false, false);
    expect(!controller.active(), "entering unpermitted zone must deactivate flight");

    // Restore & Reset
    expect(controller.restore(false, 3.5F), "restore must succeed with valid energy");
    expect(controller.energy() == 3.5F, "energy must match restored value");
    expect(!controller.restore(true, 0.0F), "cannot restore active flight with 0 energy");

    controller.reset();
    expect(!controller.active() && controller.energy() == 4.0F, "reset must restore default profile energy");
}

void testTeleportEngine() {
    using namespace nimbo::gameplay;

    TeleportProfile profile{12.0F, 1.0F, 0.5F, 1.0F};
    TeleportController controller(profile);

    expect(controller.ready(), "teleport must start ready");
    expect(controller.cooldownRemaining() == 0.0F, "cooldown must be zero");

    TraversalBounds bounds{{-20.0F, 0.0F, -20.0F}, {20.0F, 10.0F, 20.0F}};

    // Teletransporte livre para frente
    TeleportRequest request;
    request.origin = {0.0F, 0.0F, 0.0F};
    request.direction = {0.0F, 0.0F, 1.0F};
    request.bounds = bounds;
    request.bodyRadius = 0.4F;
    request.bodyHeight = 1.8F;

    TeleportResult result = controller.tryTeleport(request);
    expect(result.accepted, "teleport in open space must succeed");
    expect(result.distance == 12.0F, "distance must reach maximumRange");
    expect(result.destination.z == 12.0F, "destination must be at z=12");
    expect(!controller.ready(), "controller must enter cooldown");
    expect(controller.cooldownRemaining() == 1.0F, "cooldown remaining must equal cooldownSeconds");

    // Tentativa em cooldown
    TeleportResult cdResult = controller.tryTeleport(request);
    expect(!cdResult.accepted, "teleport during cooldown must be rejected");
    expect(cdResult.rejection == TeleportRejection::CoolingDown, "rejection must be CoolingDown");

    // Avanço do cooldown
    controller.update(1.0F);
    expect(controller.ready(), "controller must be ready after 1.0s update");

    // Clamping por limites (bounds)
    request.origin = {18.0F, 0.0F, 0.0F};
    request.direction = {1.0F, 0.0F, 0.0F}; // sairia da arena (x > 20)
    TeleportResult boundsResult = controller.tryTeleport(request);
    expect(boundsResult.accepted, "teleport toward boundary must be accepted at boundary edge");
    expect(boundsResult.destination.x <= 20.0F, "destination must not exceed maximum boundary");

    controller.update(1.0F);

    // Evitar sobreposição com obstáculo (recuo / backtracking)
    std::vector<TraversalCylinder> obstacles{
        {{0.0F, 0.0F, 6.0F}, 1.0F, 2.0F} // Obstáculo em z=6 com raio 1.0
    };
    request.origin = {0.0F, 0.0F, 0.0F};
    request.direction = {0.0F, 0.0F, 1.0F};
    request.obstacles = obstacles;

    TeleportResult obsResult = controller.tryTeleport(request);
    expect(obsResult.accepted, "teleport with obstacle along path must succeed by backtracking");
    // Destino deve parar antes do obstáculo (z < 6.0 - (1.0 + 0.4))
    expect(obsResult.destination.z < 5.0F, "teleport must backtrack and not overlap obstacle cylinder");

    controller.update(1.0F);

    // Obstáculo colado impedindo destino acima do minimumRange
    std::vector<TraversalCylinder> blockObstacles{
        {{0.0F, 0.0F, 0.5F}, 10.0F, 5.0F}
    };
    request.obstacles = blockObstacles;
    TeleportResult blockedResult = controller.tryTeleport(request);
    expect(!blockedResult.accepted, "teleport fully blocked must be rejected");
    expect(blockedResult.rejection == TeleportRejection::NoValidDestination,
        "rejection reason must be NoValidDestination");

    // Rejection name
    expect(teleportRejectionName(TeleportRejection::None) == "NONE", "NONE name");
    expect(teleportRejectionName(TeleportRejection::CoolingDown) == "COOLDOWN", "COOLDOWN name");
    expect(teleportRejectionName(TeleportRejection::NoValidDestination) == "BLOCKED", "BLOCKED name");
    expect(teleportRejectionName(TeleportRejection::InvalidRequest) == "INVALID", "INVALID name");

    // Restore & Reset
    expect(controller.restore(0.5F), "restore cooldown must succeed");
    expect(controller.cooldownRemaining() == 0.5F, "cooldown must match restored value");
    expect(!controller.restore(5.0F), "restore exceeding profile cooldown must fail");

    controller.reset();
    expect(controller.ready(), "reset must clear cooldown");
}

void testLadderEngine() {
    using namespace nimbo::gameplay;

    LadderController ladder(4.0F);
    expect(!ladder.onLadder(), "ladder must start inactive");
    expect(ladder.climbSpeed() == 4.0F, "climb speed must match");

    LadderZone zone{
        {0.0F, 0.0F, -5.0F}, // bottomCenter
        8.0F, // height
        1.2F, // width
        0.6F, // depth
        {0.0F, 0.0F, 1.0F} // outwardNormal
    };
    std::vector<LadderZone> ladders{zone};

    // Tentativa longe da escada
    expect(!ladder.tryAttach({0.0F, 2.0F, 0.0F}, {0.0F, 0.0F, -1.0F}, ladders),
        "attach far from ladder must fail");

    // Tentativa no volume mas olhando para longe da escada
    expect(!ladder.tryAttach({0.0F, 2.0F, -4.8F}, {0.0F, 0.0F, 1.0F}, ladders),
        "attach looking away from ladder must fail");

    // Tentativa correta: dentro do volume e olhando para a escada
    expect(ladder.tryAttach({0.0F, 2.0F, -4.8F}, {0.0F, 0.0F, -1.0F}, ladders),
        "attach in volume looking at ladder must succeed");
    expect(ladder.onLadder(), "must be on ladder after attachment");
    expect(ladder.activeLadder() != nullptr, "activeLadder must not be null");

    // Subida
    const float climbUpDelta = ladder.updateClimb(0.5F, true, false);
    expect(climbUpDelta == 2.0F, "climbing up for 0.5s at 4.0m/s must yield 2.0m");

    // Descida
    const float climbDownDelta = ladder.updateClimb(0.25F, false, true);
    expect(climbDownDelta == -1.0F, "climbing down for 0.25s must yield -1.0m");

    // Detecção de topo e base
    expect(!ladder.reachedTop({0.0F, 2.0F, -4.8F}), "Y=2m is not top of 8m ladder");
    expect(ladder.reachedTop({0.0F, 7.9F, -4.8F}), "Y=7.9m must reach top of 8m ladder");
    expect(ladder.reachedBottom({0.0F, 0.1F, -4.8F}), "Y=0.1m must reach bottom of ladder");

    ladder.detach();
    expect(!ladder.onLadder(), "detach must clear ladder status");
}

void testKinematicTraversal() {
    using namespace nimbo::gameplay;

    TraversalBounds bounds{{-20.0F, 0.0F, -20.0F}, {20.0F, 15.0F, 20.0F}};

    // 1. Parede vertical alta (altura = 3.0m, sem step-up, com wall slide)
    std::vector<TraversalBox> obstacles{
        {{0.0F, 1.5F, -5.0F}, {3.0F, 1.5F, 0.2F}} // Parede em Z=-5 com espessura 0.4m, de X=-3 até X=3
    };

    // 2. Rampa suave de 25 graus (comprimento 8m, subida 3m)
    std::vector<TraversalRamp> ramps{
        {{5.0F, 0.0F, 0.0F}, 3.0F, 8.0F, 3.0F, {0.0F, 0.0F, -1.0F}}
    };

    KinematicEnvironment env;
    env.bounds = bounds;
    env.obstacles = obstacles;
    env.ramps = ramps;
    env.maxStepHeight = 0.40F;
    env.playerRadius = 0.40F;
    env.playerHeight = 1.80F;

    // Teste de movimento livre no chão plano
    KinematicStepResult freeMove = resolveKinematicMovement(
        {0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F}, env);
    expect(freeMove.newPosition.z == -1.0F, "free move must succeed");
    expect(freeMove.grounded, "player on floor must be grounded");
    expect(!freeMove.hitWall, "free move must not hit wall");

    // Teste de colisão frontal e deslizamento (Wall Slide)
    KinematicStepResult wallHit = resolveKinematicMovement(
        {0.0F, 0.0F, -4.0F}, {1.0F, 0.0F, -1.0F}, env);
    expect(wallHit.hitWall, "moving into wall must flag hitWall");
    expect(wallHit.newPosition.z > -4.5F, "player must not penetrate wall in Z");
    expect(wallHit.newPosition.x > 0.5F, "player must slide along wall in X");

    // Teste de Step-Up (degrau de 0.25m)
    std::vector<TraversalBox> stepObstacles{
        {{0.0F, 0.125F, -2.0F}, {2.0F, 0.125F, 0.5F}} // Degrau de altura 0.25m (halfExtent.y = 0.125)
    };
    KinematicEnvironment stepEnv = env;
    stepEnv.obstacles = stepObstacles;

    KinematicStepResult stepResult = resolveKinematicMovement(
        {0.0F, 0.0F, -1.4F}, {0.0F, 0.0F, -0.4F}, stepEnv);
    expect(stepResult.steppedUp, "obstacle <= maxStepHeight must trigger stepUp");
    expect(stepResult.newPosition.y >= 0.25F, "player must be elevated to step height");

    // Teste de aderência à rampa (Slope Adherence)
    float rampGroundMid = findGroundHeight({5.0F, 0.0F, -4.0F}, 0.0F, env);
    expect(std::abs(rampGroundMid - 1.5F) < 0.05F, "mid-ramp ground height must be 1.5m");

    KinematicStepResult slopeMove = resolveKinematicMovement(
        {5.0F, 1.0F, -3.0F}, {0.0F, 0.0F, -1.0F}, env);
    expect(slopeMove.onSlope, "moving on ramp must flag onSlope");
    expect(slopeMove.newPosition.y > 1.0F, "moving up ramp must increase player elevation");
    expect(slopeMove.grounded, "player on ramp must remain grounded");

    // Teste de detecção de teto (findCeilingHeight)
    // 1. Teto global da arena (bounds.maximum.y = 15.0m, playerHeight = 1.8m -> ceilingY = 13.2m)
    const float globalCeiling = findCeilingHeight({0.0F, 0.0F, 0.0F}, 0.0F, env);
    expect(std::abs(globalCeiling - 13.2F) < 0.01F, "global ceiling must equal bounds.max.y - playerHeight");

    // 2. Obstáculo/passarela suspensa (bottomY = 2.4 - 0.1 = 2.3m -> ceilingY = 2.3 - 1.8 = 0.5m)
    std::vector<TraversalBox> ceilingObstacles{
        {{0.0F, 2.4F, 0.0F}, {2.0F, 0.1F, 2.0F}}
    };
    KinematicEnvironment ceilingEnv = env;
    ceilingEnv.obstacles = ceilingObstacles;

    const float obstacleCeiling = findCeilingHeight({0.0F, 0.0F, 0.0F}, 0.0F, ceilingEnv);
    expect(std::abs(obstacleCeiling - 0.5F) < 0.01F, "obstacle ceiling must equal box bottom - playerHeight");

    // 3. Fora da projeção XZ do obstáculo superior, volta ao teto global
    const float outsideCeiling = findCeilingHeight({10.0F, 0.0F, 10.0F}, 0.0F, ceilingEnv);
    expect(std::abs(outsideCeiling - 13.2F) < 0.01F, "outside obstacle ceiling must equal global ceiling");
}


void testFpsCharacterController() {
    using namespace nimbo::gameplay;

    FpsCharacterController controller;
    expect(controller.state().grounded, "controller must start grounded");
    expect(controller.state().yaw == 0.0F, "controller must start with 0 yaw");
    expect(controller.state().pitch == 0.0F, "controller must start with 0 pitch");

    // Teste de clamp de Pitch
    controller.setViewAngles(0.0F, 3.0F); // Mais que 1.5 radianos (~86 deg)
    expect(controller.state().pitch <= 1.50F, "pitch must be clamped to maxPitch");

    controller.setViewAngles(0.0F, -3.0F);
    expect(controller.state().pitch >= -1.50F, "pitch must be clamped to minPitch");

    // Teste de Eye Position
    controller.setPosition({1.0F, 2.0F, 3.0F});
    const auto eyePos = controller.eyePosition();
    expect(eyePos.x == 1.0F, "eyePos.x must match base position.x");
    expect(eyePos.y > 2.0F, "eyePos.y must be elevated above feet by eyeHeight");
    expect(eyePos.z == 3.0F, "eyePos.z must match base position.z");

    // Teste de Forward Vector
    controller.setViewAngles(0.0F, 0.0F);
    const auto fwd = controller.forwardVector();
    expect(std::abs(fwd.z - (-1.0F)) < 0.001F, "forward vector at yaw=0 must point in -Z");

    // Teste de Deslocamento Planar
    FpsLocomotionInput input;
    input.forward = true;
    const auto disp = controller.calculatePlanarDisplacement(0.1F, input);
    expect(disp.z < 0.0F, "moving forward at yaw=0 must yield negative Z displacement");
    expect(disp.x == 0.0F, "moving forward at yaw=0 must have zero X displacement");

    // Teste de Rotação Suave do Corpo (Body Follow)
    controller.state().yaw = 1.0F; // Cabeça vira 1 radiano
    controller.state().bodyYaw = 0.0F;
    controller.updateBodyOrientation(0.1F);
    expect(controller.state().bodyYaw > 0.0F, "bodyYaw must interpolate toward view yaw");
}


void testFpsCameraController() {
    DummyNode camNode;
    DummyCamera cam(&camNode);

    nimbo::gameplay::fps::FpsCameraController::update(
        cam,
        nimbo::physics::Vector3{10.0F, 2.0F, -5.0F},
        1.6F,
        0.25F,
        1.57F);

    expect(camNode.pos_.x == 10.0F, "camera pos X must match player X");
    expect(std::abs(camNode.pos_.y - 3.6F) < 0.001F, "camera pos Y must be player Y + eyeHeight");
    expect(camNode.pos_.z == -5.0F, "camera pos Z must match player Z");
    expect(std::abs(camNode.pitch_ - 0.25F) < 0.001F, "camera pitch must match input pitch");
    expect(std::abs(camNode.yaw_ - (1.57F - 3.14159265F)) < 0.001F, "camera yaw must match input yaw with backward offset");

    const auto lookResult = nimbo::gameplay::fps::FpsCameraController::applyLookInput(
        3.14F,
        0.0F,
        50.0F,
        -20.0F,
        0.002F,
        false,
        false);
    expect(lookResult.yaw < 3.14F, "yaw should decrease with positive lookX");
    expect(lookResult.pitch > 0.0F, "pitch should increase with negative lookY");
}


void testFpsExecuteTeleport() {
    using namespace nimbo::gameplay;

    TeleportProfile profile{10.0F, 1.0F, 0.5F, 1.0F};
    TeleportController controller(profile);

    nimbo::physics::Vector3 pos{0.0F, 0.0F, 0.0F};
    float vertVel{5.0F};
    bool grounded{false};

    const FpsCharacterController::TeleportParams params{
        pos,
        0.0F, // yaw apontando para Z
        0.0F,
        false, // no chão
        {-20.0F, 0.0F, -20.0F},
        {20.0F, 10.0F, 20.0F},
        10.0F,
        0.4F,
        1.8F,
        {}
    };

    const auto result = FpsCharacterController::executeTeleport(
        controller,
        params,
        pos,
        vertVel,
        grounded);

    expect(result.accepted, "executeTeleport should succeed");
    expect(pos.z == 10.0F, "position Z should be teleported to 10.0F");
    expect(vertVel == 0.0F, "vertical velocity should be zeroed after teleport");
    expect(grounded, "player should be grounded at boundary min Y");
}

void testIntegratedLocomotionMovement() {
    using namespace nimbo::gameplay;

    LadderController ladder;
    FlightController flight({3.0F, 1.0F, 0.5F, 4.0F});
    nimbo::physics::Vector3 pos{0.0F, 0.0F, 0.0F};
    float vertVel{0.0F};
    bool grounded{true};
    bool crouching{false};

    FpsMovementEnvironment env;
    env.boundsMin = {-10.0F, 0.0F, -10.0F};
    env.boundsMax = {10.0F, 5.0F, 10.0F};

    // 1. Movimento horizontal simples para frente
    FpsLocomotionInput walkForward;
    walkForward.forward = true;

    FpsCharacterController::updateMovement(
        0.1F,
        walkForward,
        env,
        ladder,
        flight,
        pos,
        vertVel,
        grounded,
        crouching,
        0.0F,
        0.0F,
        JumpStrength::Medium);

    expect(pos.z > 0.0F, "moving forward at yaw=0 should advance positive Z (sin(0)=0, cos(0)=1)");

    // 2. Salto normal
    FpsLocomotionInput jumpInput;
    jumpInput.jump = true;

    FpsCharacterController::updateMovement(
        0.016F,
        jumpInput,
        env,
        ladder,
        flight,
        pos,
        vertVel,
        grounded,
        crouching,
        0.0F,
        0.0F,
        JumpStrength::Medium);

    expect(!grounded, "jumping should lift player off the ground");
    expect(vertVel > 0.0F, "vertical velocity should be upward after jump");

    // 2b. Continuidade do salto ao longo de múltiplos frames com movimento para frente e boundsMin.y < 0
    env.boundsMin = {-10.0F, -0.2F, -10.0F}; // Simula TrenchBroom floor brush bottom
    std::vector<nimbo::gameplay::TraversalBox> floorObstacles{
        {{0.0F, -0.1F, 0.0F}, {20.0F, 0.1F, 20.0F}} // Topo da placa de piso em Y=0.0m
    };
    env.obstacles = floorObstacles;
    FpsLocomotionInput jumpAndMove;
    jumpAndMove.forward = true;
    jumpAndMove.jump = true; // Usuário segurando barra de espaço ou botão de pulo

    // Frame 2: jogador deve continuar subindo (não pode ser esmagado de volta pro chão)
    FpsCharacterController::updateMovement(
        0.016F,
        jumpAndMove,
        env,
        ladder,
        flight,
        pos,
        vertVel,
        grounded,
        crouching,
        0.0F,
        0.0F,
        JumpStrength::Medium);

    expect(!grounded, "player must remain airborne in frame 2 of jump");
    expect(pos.y > 0.05F, "player Y must continue increasing during jump ascent");
    expect(vertVel > 0.0F, "vertical velocity must remain positive in early ascent");

    // Simula evolução do arco balístico até o pouso
    float peakY = pos.y;
    for (int frame = 0; frame < 60; ++frame) {
        jumpAndMove.jump = false; // Soltou o botão de pulo
        FpsCharacterController::updateMovement(
            0.016F,
            jumpAndMove,
            env,
            ladder,
            flight,
            pos,
            vertVel,
            grounded,
            crouching,
            0.0F,
            0.0F,
            JumpStrength::Medium);
        peakY = std::max(peakY, pos.y);
        if (grounded) {
            break;
        }
    }
    expect(peakY > 0.5F, "jump apex must reach substantial height (>0.5m)");
    expect(grounded, "player must land back on ground after jump arc");
    expect(std::abs(pos.y - 0.0F) < 0.01F, "player must rest at ground height 0.0m upon landing");
    expect(vertVel == 0.0F, "vertical velocity must be 0 after landing");

    env.obstacles = {};
    env.boundsMin = {-10.0F, 0.0F, -10.0F};

    // 2c. Salto em cima de uma rampa inclinada
    std::vector<nimbo::gameplay::TraversalRamp> testRamps = {
        {{0.0F, 0.0F, 0.0F}, 4.0F, 10.0F, 4.0F, {0.0F, 0.0F, -1.0F}}
    };
    env.ramps = testRamps;
    pos = {0.0F, 1.6F, -4.0F}; // No meio da rampa (altura 1.6m)
    grounded = true;
    vertVel = 0.0F;

    FpsLocomotionInput rampJumpInput;
    rampJumpInput.jump = true;

    // Frame 1 do salto na rampa
    FpsCharacterController::updateMovement(
        0.016F,
        rampJumpInput,
        env,
        ladder,
        flight,
        pos,
        vertVel,
        grounded,
        crouching,
        0.0F,
        0.0F,
        JumpStrength::Medium);

    expect(!grounded, "jumping on ramp must lift player off the ramp");
    expect(vertVel > 0.0F, "vertical velocity must be upward when jumping on ramp");

    // Frame 2 do salto na rampa com deslocamento para frente
    rampJumpInput.forward = true;
    FpsCharacterController::updateMovement(
        0.016F,
        rampJumpInput,
        env,
        ladder,
        flight,
        pos,
        vertVel,
        grounded,
        crouching,
        0.0F,
        0.0F,
        JumpStrength::Medium);

    expect(!grounded, "player must remain airborne while jumping and moving over ramp");
    expect(pos.y > 1.65F, "player Y must rise above ramp surface");

    env.ramps = {};

    // 3. Batida de cabeça no teto (roof bump)
    pos.y = 4.95F; // Quase no teto (boundsMax.y = 5.0F)
    vertVel = 8.0F; // Subindo rápido
    grounded = false;

    FpsCharacterController::updateMovement(
        0.05F,
        {}, // sem input
        env,
        ladder,
        flight,
        pos,
        vertVel,
        grounded,
        crouching,
        0.0F,
        0.0F,
        JumpStrength::Medium);

    expect(vertVel == 0.0F, "hitting ceiling must immediately cancel upward velocity to 0");
    expect(pos.y <= 5.0F, "player Y must not penetrate ceiling");

    // 4. Teste de agachamento (crouch)
    FpsLocomotionInput crouchInput;
    crouchInput.crouch = true;
    grounded = true;
    vertVel = 0.0F;
    pos = {0.0F, 0.0F, 0.0F};

    FpsCharacterController::updateMovement(
        0.016F,
        crouchInput,
        env,
        ladder,
        flight,
        pos,
        vertVel,
        grounded,
        crouching,
        0.0F,
        0.0F,
        JumpStrength::Medium);

    expect(crouching, "crouch input should put player in crouching state");

    // 5. Teste de travessia por baixo de rampa elevada (sem teleportar para o topo)
    KinematicEnvironment rampEnv;
    rampEnv.bounds.minimum = {env.boundsMin.x, env.boundsMin.y, env.boundsMin.z};
    rampEnv.bounds.maximum = {env.boundsMax.x, env.boundsMax.y, env.boundsMax.z};
    rampEnv.playerHeight = 1.8F;
    std::vector<TraversalRamp> highRamps = {
        {{0.0F, 0.0F, 0.0F}, 4.0F, 10.0F, 4.0F, {0.0F, 0.0F, -1.0F}}
    };
    rampEnv.ramps = highRamps;
    // Posição no chão (Y = 0) na parte alta da rampa (Z = -9, onde a rampa está a Y = 3.6m)
    const float groundUnderHighRamp = findGroundHeight({0.0F, 0.0F, -9.0F}, 0.0F, rampEnv);
    expect(groundUnderHighRamp == env.boundsMin.y, "walking underneath high ramp must NOT snap to ramp top");

    const float ceilingUnderHighRamp = findCeilingHeight({0.0F, 0.0F, -9.0F}, 0.0F, rampEnv);
    expect(ceilingUnderHighRamp > 0.0F, "player standing under 3.6m ramp has positive clearance");

    // Posição onde a rampa está a Y = 1.4m: em pé (1.8m) a cabeça bate no teto, mas agachado (1.0m) tem passagem
    KinematicEnvironment crouchEnv = rampEnv;
    crouchEnv.playerHeight = 1.0F; // Altura agachada
    const float ceilingCrouched = findCeilingHeight({0.0F, 0.0F, -3.5F}, 0.0F, crouchEnv);
    expect(ceilingCrouched >= 0.0F, "crouching player fits under 1.4m ramp section");
}


void testPhysicsVector3MathAndYaw() {
    using namespace nimbo::physics;

    Vector3 a{1.0F, 2.0F, 3.0F};
    Vector3 b{4.0F, 6.0F, 8.0F};

    Vector3 sum = a + b;
    expect(sum.x == 5.0F && sum.y == 8.0F && sum.z == 11.0F, "Vector3 + should add components");

    Vector3 diff = b - a;
    expect(diff.x == 3.0F && diff.y == 4.0F && diff.z == 5.0F, "Vector3 - should subtract components");

    Vector3 scaled1 = a * 2.0F;
    expect(scaled1.x == 2.0F && scaled1.y == 4.0F && scaled1.z == 6.0F, "Vector3 * scalar should multiply components");

    Vector3 scaled2 = 2.0F * a;
    expect(scaled2.x == 2.0F && scaled2.y == 4.0F && scaled2.z == 6.0F, "scalar * Vector3 should multiply components");

    Vector3 v340{3.0F, 4.0F, 0.0F};
    expect(v340.lengthSquared() == 25.0F, "lengthSquared of (3,4,0) should be 25");
    expect(std::abs(v340.length() - 5.0F) < 1e-4F, "length of (3,4,0) should be 5");

    Vector3 origin{0.0F, 0.0F, 0.0F};
    expect(origin.distanceSquared(v340) == 25.0F, "distanceSquared should be 25");
    expect(std::abs(origin.distance(v340) - 5.0F) < 1e-4F, "distance should be 5");

    // normalizeYaw
    constexpr float kPi = 3.14159265F;
    expect(std::abs(normalizeYaw(0.0F)) < 1e-4F, "normalizeYaw(0) should be 0");
    expect(std::abs(normalizeYaw(kPi * 3.0F) - (-kPi)) < 1e-3F || std::abs(normalizeYaw(kPi * 3.0F) - kPi) < 1e-3F, "normalizeYaw(3pi) should wrap to +/- pi");
    expect(std::abs(normalizeYaw(-kPi * 3.0F) - (-kPi)) < 1e-3F || std::abs(normalizeYaw(-kPi * 3.0F) - kPi) < 1e-3F, "normalizeYaw(-3pi) should wrap to +/- pi");
    expect(std::abs(normalizeYaw(0.5F) - 0.5F) < 1e-4F, "normalizeYaw(0.5) should be 0.5");
}


} // namespace

int main() {
    testJumpEngine();
    testFlightEngine();
    testTeleportEngine();
    testLadderEngine();
    testKinematicTraversal();
    testFpsCharacterController();
    testFpsCameraController();
    testFpsExecuteTeleport();
    testIntegratedLocomotionMovement();
    testPhysicsVector3MathAndYaw();

    if (g_failures != 0) {
        std::cerr << "Failures: " << g_failures << '\n';
        return 1;
    }
    std::cout << "All gameplay locomotion tests passed\n";
    return 0;
}
