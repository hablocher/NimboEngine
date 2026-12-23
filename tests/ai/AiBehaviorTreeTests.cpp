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
void testBehaviorTreeAndBackendSwitch() {
    std::cout << "[TESTE] BehaviorTree.CPP v4 e Alternancia de Backend de IA..." << std::endl;

    // 1. Valida BehaviorTreeBotAi direto
    nimbo::ai::TacticalBotConfig btCfg;
    btCfg.detectionRange = 12.0F;
    btCfg.maxLeashDistance = 30.0F;
    btCfg.retreatHealthRatio = 0.25F;
    btCfg.combatTactic = nimbo::ai::CombatTactic::Flank;

    nimbo::ai::BehaviorTreeBotAi btBot(btCfg, 12345ULL);
    assert(!btBot.isDefeated());

    // Posições
    const nimbo::physics::Vector3 spawnOrigin{0.0F, 0.0F, 0.0F};
    const nimbo::physics::Vector3 botPos{0.0F, 0.0F, 5.0F};
    const nimbo::physics::Vector3 farPlayerPos{0.0F, 0.0F, 40.0F}; // Fora da detecção
    const nimbo::physics::Vector3 nearPlayerPos{0.0F, 0.0F, 10.0F}; // Dentro da detecção (5m de distância)

    // A. Jogador longe -> Árvore escolhe PatrolIdleAction
    auto outIdle = btBot.tick(botPos, 0.0F, farPlayerPos, {0.0F, 0.0F, -1.0F}, 0.1F, spawnOrigin);
    assert(outIdle.hasGoal);
    assert(btBot.activeAction() == "PatrolIdle");

    // B. Jogador perto -> Árvore ativa CombatSequence e escolhe Flank
    auto outCombat = btBot.tick(botPos, 0.0F, nearPlayerPos, {0.0F, 0.0F, -1.0F}, 0.1F, spawnOrigin);
    assert(outCombat.hasGoal);
    assert(btBot.activeAction() == "Flank");

    // C. Bot muito distante da base (> 30m) -> CheckLeash ativa e escolhe ReturnToSpawn
    const nimbo::physics::Vector3 overextendedPos{0.0F, 0.0F, 35.0F};
    auto outLeash = btBot.tick(overextendedPos, 0.0F, nearPlayerPos, {0.0F, 0.0F, -1.0F}, 0.1F, spawnOrigin);
    assert(outLeash.hasGoal);
    assert(btBot.activeAction() == "ReturnToSpawn");

    // D. Pouca vida (<= 25%) -> LowHealthRetreat ativa e escolhe ReturnToSpawn
    btBot.setHealthRatio(0.20F);
    auto outLowHp = btBot.tick(botPos, 0.0F, nearPlayerPos, {0.0F, 0.0F, -1.0F}, 0.1F, spawnOrigin);
    assert(outLowHp.hasGoal);
    assert(btBot.activeAction() == "ReturnToSpawn");

    // 2. Valida TacticalBotAi com suporte a troca por configuracao
    nimbo::ai::TacticalBotConfig fsmCfg;
    fsmCfg.backend = nimbo::ai::AiBackendKind::TacticalFsm;
    nimbo::ai::TacticalBotAi hybridBot(fsmCfg, 54321ULL);
    assert(hybridBot.backend() == nimbo::ai::AiBackendKind::TacticalFsm);

    // Roda no modo Tactical FSM original
    auto outFsm = hybridBot.tick(botPos, 0.0F, nearPlayerPos, {0.0F, 0.0F, -1.0F}, 0.1F, spawnOrigin);
    assert(outFsm.hasGoal);

    // Alterna para BehaviorTree.CPP via configuração em runtime
    hybridBot.setBackend(nimbo::ai::AiBackendKind::BehaviorTreeCpp);
    assert(hybridBot.backend() == nimbo::ai::AiBackendKind::BehaviorTreeCpp);
    assert(hybridBot.behaviorTreeAi() != nullptr);

    auto outBt = hybridBot.tick(botPos, 0.0F, nearPlayerPos, {0.0F, 0.0F, -1.0F}, 0.1F, spawnOrigin);
    assert(outBt.hasGoal);

    // Alterna de volta para Tactical FSM original
    hybridBot.setBackend(nimbo::ai::AiBackendKind::TacticalFsm);
    assert(hybridBot.backend() == nimbo::ai::AiBackendKind::TacticalFsm);
}

void testBehaviorTreeExternalAssetAndHotSwap() {
    std::cout << "[TESTE] BehaviorTreeBotAi: carregamento de asset externo (Groot2), fallback e troca em runtime..." << std::endl;

    const nimbo::physics::Vector3 botPos{0.0F, 0.0F, 0.0F};
    const nimbo::physics::Vector3 farPlayerPos{0.0F, 0.0F, 25.0F};
    const nimbo::physics::Vector3 spawnOrigin{0.0F, 0.0F, 0.0F};

    // 1. Carregamento com caminho de asset válido
    nimbo::ai::TacticalBotConfig assetCfg;
    assetCfg.backend = nimbo::ai::AiBackendKind::BehaviorTreeCpp;
    assetCfg.behaviorTreeXmlPath = "tests/ai/assets/tactical_monster_tree.xml";
    nimbo::ai::BehaviorTreeBotAi botWithAsset(assetCfg, 12345ULL);
    assert(!botWithAsset.currentTreeXml().empty());
    assert(botWithAsset.currentTreeXml().find("TreeNodesModel") != std::string::npos);
    assert(botWithAsset.currentTreeSource().find("tactical_monster_tree.xml") != std::string::npos);

    // Avalia tick passivo (jogador longe -> PatrolIdle)
    auto outPatrol = botWithAsset.tick(botPos, 0.0F, farPlayerPos, {0.0F, 0.0F, -1.0F}, 0.1F, spawnOrigin);
    assert(outPatrol.hasGoal);
    assert(botWithAsset.activeAction() == "PatrolIdle");

    // 2. Fallback resiliente com caminho inexistente (não deve abortar, usa kDefaultTreeXml)
    nimbo::ai::TacticalBotConfig invalidCfg;
    invalidCfg.backend = nimbo::ai::AiBackendKind::BehaviorTreeCpp;
    invalidCfg.behaviorTreeXmlPath = "inexistent_directory/non_existent_tree.xml";
    nimbo::ai::BehaviorTreeBotAi botFallback(invalidCfg, 12345ULL);
    assert(!botFallback.currentTreeXml().empty());
    assert(botFallback.currentTreeXml().find("TreeNodesModel") != std::string::npos);
    assert(botFallback.currentTreeSource() == "kDefaultTreeXml");

    // 3. Troca em tempo de execução via XML direto (árvore customizada agressiva)
    constexpr std::string_view kAggressiveTreeXml = R"(<?xml version="1.0" encoding="UTF-8"?>
<root BTCPP_format="4" main_tree_to_execute="AggressiveMonsterTree">
  <BehaviorTree ID="AggressiveMonsterTree">
    <PursueAndAttackAction/>
  </BehaviorTree>
  <TreeNodesModel>
    <Action ID="PursueAndAttackAction">
      <description>Persegue e ataca imediatamente sem checagem de distancia</description>
    </Action>
  </TreeNodesModel>
</root>
)";
    const bool swapXmlSuccess = botWithAsset.loadTreeFromXml(kAggressiveTreeXml);
    assert(swapXmlSuccess);
    assert(botWithAsset.currentTreeSource() == "DirectXml");

    // Com a nova árvore agressiva, mesmo com o jogador a 25m, a ação selecionada é PursueAndAttackAction ("CombatEngage")
    auto outAggro = botWithAsset.tick(botPos, 0.0F, farPlayerPos, {0.0F, 0.0F, -1.0F}, 0.1F, spawnOrigin);
    assert(outAggro.hasGoal);
    assert(botWithAsset.activeAction() == "CombatEngage");

    // 4. Troca em tempo de execução recarregando o arquivo original do disco
    const bool reloadFileSuccess = botWithAsset.loadTreeFromFile("tests/ai/assets/tactical_monster_tree.xml");
    assert(reloadFileSuccess);
    assert(botWithAsset.currentTreeSource().find("tactical_monster_tree.xml") != std::string::npos);

    // O jogador está longe, agora volta a ser PatrolIdle
    auto outRestored = botWithAsset.tick(botPos, 0.0F, farPlayerPos, {0.0F, 0.0F, -1.0F}, 0.1F, spawnOrigin);
    assert(outRestored.hasGoal);
    assert(botWithAsset.activeAction() == "PatrolIdle");

    // 5. Troca no controlador agnóstico de alto nível TacticalBotAi
    nimbo::ai::TacticalBotConfig highLevelCfg;
    highLevelCfg.backend = nimbo::ai::AiBackendKind::BehaviorTreeCpp;
    highLevelCfg.behaviorTreeXmlPath = "tests/ai/assets/tactical_monster_tree.xml";
    nimbo::ai::TacticalBotAi tacticalBot(highLevelCfg, 99999ULL);
    assert(tacticalBot.behaviorTreeAi() != nullptr);
    assert(tacticalBot.currentBehaviorTreeSource().find("tactical_monster_tree.xml") != std::string::npos);

    assert(tacticalBot.setBehaviorTreeXml(kAggressiveTreeXml));
    assert(tacticalBot.currentBehaviorTreeSource() == "DirectXml");

    assert(tacticalBot.loadBehaviorTreeFile("tests/ai/assets/tactical_monster_tree.xml"));
    assert(tacticalBot.currentBehaviorTreeSource().find("tactical_monster_tree.xml") != std::string::npos);
}


void testBehaviorTreeAdaptiveNeuralNodes() {
    std::cout << "[TESTE] BehaviorTreeBotAi: nós neurais adaptativos e arvore externa adaptive_monster_tree.xml..." << std::endl;

    nimbo::ai::TacticalBotConfig cfg;
    cfg.backend = nimbo::ai::AiBackendKind::BehaviorTreeCpp;
    cfg.behaviorTreeXmlPath = "tests/ai/assets/adaptive_monster_tree.xml";

    nimbo::ai::BehaviorTreeBotAi bot(cfg, 12345ULL);
    assert(bot.currentTreeSource().find("adaptive_monster_tree.xml") != std::string::npos);

    const nimbo::physics::Vector3 botPos{0.0F, 0.0F, 0.0F};
    const nimbo::physics::Vector3 playerPos{0.0F, 0.0F, 10.0F};
    const nimbo::physics::Vector3 playerForward{0.0F, 0.0F, -1.0F};
    const nimbo::physics::Vector3 spawnOrigin{0.0F, 0.0F, 0.0F};

    // 1. Simulação com erro intencional sugerido pela política neural ("HesitateMistake")
    bot.setNeuralEvaluation(0.0F, 0.0F, playerPos, "HesitateMistake", 0.5F);
    auto outHesitate = bot.tick(botPos, 0.0F, playerPos, playerForward, 0.1F, spawnOrigin);
    assert(bot.activeAction() == "Hesitate");
    assert(outHesitate.hasGoal);

    // 2. Simulação com alta ameaça (> 0.7) -> EvadeThreatAction
    bot.setNeuralEvaluation(0.0F, 0.85F, playerPos, "", 0.5F);
    auto outEvade = bot.tick(botPos, 0.0F, playerPos, playerForward, 0.1F, spawnOrigin);
    assert(bot.activeAction() == "EvadeThreat");
    assert(outEvade.hasGoal);

    // 3. Simulação com alta vulnerabilidade (> 0.55) -> ExploitOpeningAction
    bot.setNeuralEvaluation(0.8F, 0.2F, playerPos, "", 0.5F);
    auto outExploit = bot.tick(botPos, 0.0F, playerPos, playerForward, 0.1F, spawnOrigin);
    assert(bot.activeAction() == "ExploitOpening");
    assert(outExploit.hasGoal);

    // 4. Simulação com predição cinemática sugerida pela política -> PredictiveInterceptAction
    const nimbo::physics::Vector3 predictedPlayerPos{5.0F, 0.0F, 15.0F};
    bot.setNeuralEvaluation(0.2F, 0.2F, predictedPlayerPos, "PredictiveIntercept", 0.8F);
    auto outIntercept = bot.tick(botPos, 0.0F, playerPos, playerForward, 0.1F, spawnOrigin);
    assert(bot.activeAction() == "PredictiveIntercept");
    assert(outIntercept.hasGoal);
}


} // namespace

int main() {
    std::cout << "=== EXECUTANDO TESTES DE BEHAVIOR TREE E GROOT2 ===" << std::endl;
    testBehaviorTreeAndBackendSwitch();
    testBehaviorTreeExternalAssetAndHotSwap();
    testBehaviorTreeAdaptiveNeuralNodes();
    std::cout << "All AI behavior tree tests passed." << std::endl;
    return 0;
}
