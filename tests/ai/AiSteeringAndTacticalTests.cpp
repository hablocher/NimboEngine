#include "nimbo/ai/AI.h"
#include "nimbo/ai/neural/NeuralNetwork.h"
#include "nimbo/ai/neural/ReplayBuffer.h"
#include "nimbo/ai/neural/FeatureNormalizer.h"
#include "nimbo/ai/neural/PlayerTelemetry.h"
#include "nimbo/ai/neural/PlayerBehaviorModel.h"
#include "nimbo/ai/neural/TacticalBanditPolicy.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <sstream>
#include <string>

namespace {
void testSteeringBehaviors() {
    std::cout << "[TESTE] SteeringBehaviors: Seek, Arrive, Flee e Flank..." << std::endl;
    const nimbo::physics::Vector3 currentPos{0.0F, 0.0F, 0.0F};
    const nimbo::physics::Vector3 targetPos{0.0F, 0.0F, 10.0F};

    // Seek
    const auto seekOut = nimbo::ai::SteeringBehaviors::seek(currentPos, targetPos, 5.0F);
    assert(seekOut.hasGoal);
    assert(seekOut.linearVelocity.z > 4.9F);
    assert(std::abs(seekOut.linearVelocity.x) < 0.01F);

    // Arrive dentro do raio de parada
    const auto arriveClose = nimbo::ai::SteeringBehaviors::arrive(currentPos, {0.0F, 0.0F, 0.2F}, 5.0F, 3.0F, 0.5F);
    assert(!arriveClose.hasGoal);
    assert(arriveClose.linearVelocity.lengthSquared() < 0.0001F);

    // Flee
    const auto fleeOut = nimbo::ai::SteeringBehaviors::flee(currentPos, targetPos, 5.0F);
    assert(fleeOut.hasGoal);
    assert(fleeOut.linearVelocity.z < -4.9F);

    // Flank
    const nimbo::physics::Vector3 playerFwd{0.0F, 0.0F, 1.0F};
    const auto flankLeft = nimbo::ai::SteeringBehaviors::flank(currentPos, targetPos, playerFwd, -1.0F, 4.0F, 5.0F);
    assert(flankLeft.hasGoal);
    assert(flankLeft.linearVelocity.x < 0.0F); // Deve se deslocar para a esquerda relativa
}

void testTacticalBotAi() {
    std::cout << "[TESTE] TacticalBotAi: comportamentos taticos agnosticos, perseguicao e recuo..." << std::endl;
    // Agente flanqueador
    nimbo::ai::TacticalBotConfig flankerConfig;
    flankerConfig.combatTactic = nimbo::ai::CombatTactic::Flank;
    flankerConfig.maxSpeed = 4.0F;
    flankerConfig.fovDegrees = 140.0F;

    nimbo::ai::TacticalBotAi flanker(flankerConfig, 12345ULL);
    assert(flanker.state() == nimbo::ai::AiState::Idle);

    const nimbo::physics::Vector3 botPos{0.0F, 0.0F, 0.0F};
    const nimbo::physics::Vector3 playerPos{0.0F, 0.0F, 8.0F};
    const nimbo::physics::Vector3 playerFwd{0.0F, 0.0F, -1.0F};

    // Agente avista o alvo à frente (+Z)
    const auto output = flanker.tick(botPos, 0.0F, playerPos, playerFwd, 0.016F);
    assert(flanker.state() == nimbo::ai::AiState::CombatEngage);
    assert(output.hasGoal);

    // Agente atirador à distância
    nimbo::ai::TacticalBotConfig rangedConfig;
    rangedConfig.combatTactic = nimbo::ai::CombatTactic::RangedKeepDistance;
    rangedConfig.aimingTactic = nimbo::ai::AimingTactic::PredictiveLead;
    rangedConfig.maxSpeed = 3.5F;
    rangedConfig.rangedPreferredMin = 5.0F;
    rangedConfig.rangedPreferredMax = 12.0F;
    nimbo::ai::TacticalBotAi rangedBot(rangedConfig, 9999ULL);

    // Se o alvo estiver muito próximo (3m), recua para manter distância
    const nimbo::physics::Vector3 closePlayer{0.0F, 0.0F, 3.0F};
    rangedBot.blackboard().alertLevel = nimbo::ai::AlertLevel::Engaged;
    const auto rangedOut = rangedBot.tick({0.0F, 0.0F, 0.0F}, 0.0F, closePlayer, {0.0F, 0.0F, 1.0F}, 0.016F);
    assert(rangedOut.hasGoal);
    assert(rangedOut.linearVelocity.z < 0.0F); // Recua na direção oposta ao jogador

    // Teste de derrota
    flanker.setHealthRatio(0.0F);
    assert(flanker.state() == nimbo::ai::AiState::Defeated);
    const auto defeatedOut = flanker.tick(botPos, 0.0F, playerPos, playerFwd, 0.016F);
    assert(!defeatedOut.hasGoal);
    assert(defeatedOut.linearVelocity.lengthSquared() < 0.0001F);

    // Teste de Esquiva de Combate (Combat Strafing) e Chamado de Matilha (CallForHelp)
    nimbo::ai::TacticalBotConfig tankCfg;
    tankCfg.combatTactic = nimbo::ai::CombatTactic::DirectPursuit;
    tankCfg.maxSpeed = 3.0F;
    nimbo::ai::TacticalBotAi tankBot(tankCfg, 4444ULL);

    nimbo::ai::TacticalBotConfig allyCfg;
    allyCfg.combatTactic = nimbo::ai::CombatTactic::Flank;
    allyCfg.maxSpeed = 4.0F;
    nimbo::ai::TacticalBotAi allyBot(allyCfg, 5555ULL);

    bool helpCalled = false;
    allyBot.onCallForHelp = [&](const nimbo::physics::Vector3& alertPos) {
        helpCalled = true;
        tankBot.receiveCallForHelp(alertPos);
    };

    // Engaja o aliado em combate
    allyBot.blackboard().alertLevel = nimbo::ai::AlertLevel::Engaged;
    const auto allyCombatOut = allyBot.tick(botPos, 0.0F, playerPos, playerFwd, 0.016F);
    assert(allyBot.state() == nimbo::ai::AiState::CombatEngage);
    assert(helpCalled); // Disparou o chamado de matilha para o aliado
    assert(tankBot.state() == nimbo::ai::AiState::Investigate); // Aliado atendeu e foi investigar

    // Valida componente lateral de esquiva de combate (combat strafe)
    assert(std::abs(allyCombatOut.linearVelocity.x) > 0.01F);

    // Teste de Limite de Detecção (<= 15m) e Coleira de Perseguição (30m) com Retorno à Base
    nimbo::ai::TacticalBotConfig leashBotCfg;
    leashBotCfg.combatTactic = nimbo::ai::CombatTactic::DirectPursuit;
    leashBotCfg.detectionRange = 12.0F; // Não passa de 15m
    leashBotCfg.maxLeashDistance = 30.0F; // Máximo 30m
    leashBotCfg.maxSpeed = 4.0F;
    nimbo::ai::TacticalBotAi leashBot(leashBotCfg, 8888ULL);

    const nimbo::physics::Vector3 botOrigin{0.0F, 0.0F, 0.0F};
    const nimbo::physics::Vector3 farPlayer{0.0F, 0.0F, 18.0F}; // 18m > 12m: fora do alcance de detecção

    // Jogador distante: bot permanece em Idle e não persegue
    leashBot.tick(botOrigin, 0.0F, farPlayer, {0.0F, 0.0F, -1.0F}, 0.016F, botOrigin);
    assert(leashBot.state() == nimbo::ai::AiState::Idle);

    // Jogador entra no raio de detecção (10m <= 12m): bot inicia combate
    const nimbo::physics::Vector3 nearbyPlayer{0.0F, 0.0F, 10.0F};
    leashBot.blackboard().alertLevel = nimbo::ai::AlertLevel::Engaged;
    leashBot.tick(botOrigin, 0.0F, nearbyPlayer, {0.0F, 0.0F, -1.0F}, 0.016F, botOrigin);
    assert(leashBot.state() == nimbo::ai::AiState::CombatEngage);
    assert(leashBot.canShoot(10.0F));

    // Jogador se afasta mais de 30 metros da origem do bot (35m > 30m):
    // Estando o bot em perseguição afastado da base (ex: a 10m da origem), ele desiste e retorna à base
    const nimbo::physics::Vector3 chasingBotPos{0.0F, 0.0F, 10.0F};
    const nimbo::physics::Vector3 escapedPlayer{0.0F, 0.0F, 35.0F};
    const auto returnSteering = leashBot.tick(chasingBotPos, 0.0F, escapedPlayer, {0.0F, 0.0F, -1.0F}, 0.016F, botOrigin);
    assert(leashBot.state() == nimbo::ai::AiState::ReturnToBase);
    assert(!leashBot.canShoot(25.0F)); // Não atira enquanto retorna à base
    assert(returnSteering.hasGoal);

    // Quando o bot alcança sua posição de origem (distância <= 1.5m), volta para Idle
    leashBot.tick({0.5F, 0.0F, 0.5F}, 0.0F, escapedPlayer, {0.0F, 0.0F, -1.0F}, 0.016F, botOrigin);
    assert(leashBot.state() == nimbo::ai::AiState::Idle);

    // Teste de Engajamento por Dano de Tiro:
    // Mesmo que o jogador esteja distante (24m > detectionRange de 12m),
    // ao ser atingido por um tiro, o NPC entra imediatamente em combate e vem atrás
    nimbo::ai::TacticalBotConfig sniperTargetCfg;
    sniperTargetCfg.combatTactic = nimbo::ai::CombatTactic::Flank;
    sniperTargetCfg.detectionRange = 12.0F;
    sniperTargetCfg.maxLeashDistance = 30.0F;
    sniperTargetCfg.maxSpeed = 4.0F;
    nimbo::ai::TacticalBotAi damagedBot(sniperTargetCfg, 9999ULL);

    const nimbo::physics::Vector3 sniperBotPos{0.0F, 0.0F, 0.0F};
    const nimbo::physics::Vector3 sniperPlayerPos{0.0F, 0.0F, 24.0F}; // 24m > 12m

    // Antes do tiro, está em Idle e não persegue
    damagedBot.tick(sniperBotPos, 0.0F, sniperPlayerPos, {0.0F, 0.0F, -1.0F}, 0.016F, sniperBotPos);
    assert(damagedBot.state() == nimbo::ai::AiState::Idle);

    // Jogador acerta um tiro no NPC
    damagedBot.onDamagedByPlayer(sniperPlayerPos);
    assert(damagedBot.state() == nimbo::ai::AiState::CombatEngage);

    // O bot persegue o jogador em direção à origem do disparo
    const auto damagedOut = damagedBot.tick(sniperBotPos, 0.0F, sniperPlayerPos, {0.0F, 0.0F, -1.0F}, 0.016F, sniperBotPos);
    assert(damagedBot.state() == nimbo::ai::AiState::CombatEngage);
    assert(damagedOut.hasGoal);
    assert(damagedOut.linearVelocity.z > 0.1F); // Avança em direção a +Z (onde o jogador está)
    assert(damagedBot.canShoot(24.0F));
}

void testReaperCombat() {
    std::cout << "[TESTE] ReaperCombat: mira preditiva, splash no solo, compensacao parabolica e heuristica..." << std::endl;
    const nimbo::physics::Vector3 shooterPos{0.0F, 1.5F, 0.0F};
    const nimbo::physics::Vector3 targetPos{0.0F, 1.5F, 20.0F};
    const nimbo::physics::Vector3 targetVel{8.0F, 0.0F, 0.0F}; // Alvo correndo para +X a 8m/s
    const float projSpeed = 20.0F; // 20m/s -> 1 segundo de voo

    // 1. Mira preditiva desobstruída
    const auto leadTarget = nimbo::ai::ReaperCombat::calculateLeadTarget(
        shooterPos, targetPos, targetVel, projSpeed, 2.5F);
    assert(leadTarget.x > 7.0F); // Antecipa ~8 metros para a direita
    assert(std::abs(leadTarget.z - 20.0F) < 0.01F);

    // 2. Mira preditiva com quina bloqueada (deve recuar pela metade)
    auto cornerBlocked = [](const nimbo::physics::Vector3&, const nimbo::physics::Vector3& to) {
        return to.x < 5.0F; // Bloqueia além de X = 5.0
    };
    const auto adjustedLead = nimbo::ai::ReaperCombat::calculateLeadTarget(
        shooterPos, targetPos, targetVel, projSpeed, 2.5F, cornerBlocked);
    assert(adjustedLead.x < leadTarget.x); // Corrigiu o avanço para não acertar a quina

    // 3. Mira Splash nos pés para dano em área
    const nimbo::physics::Vector3 elevatedShooter{0.0F, 5.0F, 0.0F};
    const auto splashAim = nimbo::ai::ReaperCombat::calculateSplashAim(elevatedShooter, targetPos, 0.9F);
    assert(splashAim.y < targetPos.y); // Deslocou mira para o solo

    // 4. Compensação parabólica em arco balístico
    const auto parabolicAim = nimbo::ai::ReaperCombat::calculateParabolicAim(shooterPos, targetPos, 9.8F, 20.0F);
    assert(parabolicAim.y > targetPos.y); // Elevou a mira para compensar a gravidade

    // 5. Heurística de postura de combate do Reaper
    const auto stanceHealthy = nimbo::ai::ReaperCombat::evaluateCombatStance(0.9F, 0.2F, 8.0F, false);
    assert(stanceHealthy == nimbo::ai::CombatStance::AggressivePush);

    const auto stanceCritical = nimbo::ai::ReaperCombat::evaluateCombatStance(0.18F, 0.1F, 8.0F, true);
    assert(stanceCritical == nimbo::ai::CombatStance::RetreatToCover);
}


} // namespace

int main() {
    std::cout << "=== EXECUTANDO TESTES DE STEERING E COMBATE TATICO DE IA ===" << std::endl;
    testSteeringBehaviors();
    testTacticalBotAi();
    testReaperCombat();
    std::cout << "All AI steering and tactical tests passed." << std::endl;
    return 0;
}
