#pragma once

#include "nimbo/ai/AiBackendKind.h"
#include "nimbo/ai/AiStateMachine.h"
#include "nimbo/ai/DeterministicRng.h"
#include "nimbo/ai/PerceptionSystem.h"
#include "nimbo/ai/SteeringBehaviors.h"
#include "nimbo/physics/Physics.h"

#include "nimbo/ai/TacticalBotConfig.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace nimbo::ai {

/**
 * @brief Implementação moderna de tomada de decisão tática baseada em BehaviorTree.CPP v4.
 * Executa árvores de comportamento reativas integradas com os sensores visuais e de navegação da engine.
 */
class BehaviorTreeBotAi {
public:
    static constexpr std::string_view kDefaultTreeXml = R"(<?xml version="1.0" encoding="UTF-8"?>
<root BTCPP_format="4" main_tree_to_execute="TacticalMonsterTree">
  <BehaviorTree ID="TacticalMonsterTree">
    <Fallback name="RootFallback">
      <!-- 1. Se ultrapassar o limite de 30m da coleira, força retorno imediato à base -->
      <Sequence name="CheckLeash">
        <IsLeashExceeded/>
        <ReturnToSpawnAction/>
      </Sequence>

      <!-- 2. Combate com o jogador se detectado visualmente ou engajado por dano -->
      <Sequence name="CombatSequence">
        <IsPlayerDetected/>
        <Fallback name="CombatChoice">
          <!-- Recuo tático em baixa vida (<= 25%) -->
          <Sequence name="LowHealthRetreat">
            <IsHealthLow/>
            <ReturnToSpawnAction/>
          </Sequence>
          <!-- Tática de flanqueamento contornando a visão do jogador -->
          <Sequence name="FlankTactic">
            <ShouldFlank/>
            <TacticalFlankAction/>
          </Sequence>
          <!-- Perseguição e ataque ofensivo / manutenção de distância -->
          <PursueAndAttackAction/>
        </Fallback>
      </Sequence>

      <!-- 3. Comportamento passivo padrão: vigília e patrulha ao redor da base -->
      <PatrolIdleAction/>
    </Fallback>
  </BehaviorTree>

  <!-- Modelo descritivo dos nós customizados para edição e visualização no Groot2 -->
  <TreeNodesModel>
    <Condition ID="IsHealthLow">
      <description>Verifica se o percentual de vida atual está abaixo do limite de recuo tático configurado.</description>
    </Condition>
    <Condition ID="IsLeashExceeded">
      <description>Verifica se a distância da criatura até a origem de spawn excede o limite máximo da coleira (30m).</description>
    </Condition>
    <Condition ID="IsPlayerDetected">
      <description>Detecta se o jogador foi avistado no cone de visão ou se a criatura sofreu dano recente.</description>
    </Condition>
    <Condition ID="ShouldFlank">
      <description>Verifica se a tática de combate ativa da entidade é de flanqueamento lateral.</description>
    </Condition>
    <Action ID="PatrolIdleAction">
      <description>Comportamento padrão passivo de vigília e patrulha ao redor do ninho ou base de spawn.</description>
    </Action>
    <Action ID="PursueAndAttackAction">
      <description>Perseguição ofensiva direta ou manutenção de distância ideal de tiro balístico.</description>
    </Action>
    <Action ID="ReturnToSpawnAction">
      <description>Comanda a locomoção de retorno suave ou rápida até a base de spawn.</description>
    </Action>
    <Action ID="TacticalFlankAction">
      <description>Manobra de aproximação tática contornando o campo de visão do jogador.</description>
    </Action>
    <Condition ID="IsPlayerVulnerable">
      <input_port name="threshold" default="0.5">Limite de vulnerabilidade neural para considerar o jogador vulneravel</input_port>
      <description>Verifica se o classificador neural de vulnerabilidade ultrapassa o threshold</description>
    </Condition>
    <Condition ID="IsThreatHigh">
      <input_port name="threshold" default="0.6">Limite de perigo para considerar ameaca alta</input_port>
      <description>Verifica se o estimador neural de ameaca ultrapassa o threshold</description>
    </Condition>
    <Condition ID="PolicySuggests">
      <input_port name="action">Nome da acao tatica recomendada pela politica neural</input_port>
      <description>Verifica se a politica neural sugeriu uma acao especifica</description>
    </Condition>
    <Action ID="ExploitOpeningAction">
      <description>Executa investida agressiva aproveitando uma abertura ou salto do jogador</description>
    </Action>
    <Action ID="PredictiveInterceptAction">
      <description>Persegue a posicao antecipada pela rede cinematica do jogador</description>
    </Action>
    <Action ID="EvadeThreatAction">
      <description>Executa esquiva rapida defensiva quando a ameaca calculada esta alta</description>
    </Action>
    <Action ID="TakeCoverAction">
      <description>Recua taticamente para buscar cobertura e recuperar compostura</description>
    </Action>
    <Action ID="HesitateAction">
      <description>Hesitacao intencional simulando erro humano controlado por temperatura</description>
    </Action>
  </TreeNodesModel>
</root>
)";

    /// Construtor principal da árvore de comportamento tática do bot/monstro.
    explicit BehaviorTreeBotAi(
        const TacticalBotConfig& config,
        std::uint64_t seed = 0x12345678ULL,
        std::string_view customTreeXml = "");

    ~BehaviorTreeBotAi();
    BehaviorTreeBotAi(BehaviorTreeBotAi&&) noexcept;
    BehaviorTreeBotAi& operator=(BehaviorTreeBotAi&&) noexcept;
    BehaviorTreeBotAi(const BehaviorTreeBotAi&) = delete;
    BehaviorTreeBotAi& operator=(const BehaviorTreeBotAi&) = delete;

    /// Carrega e reconstrói a árvore de comportamento a partir de um arquivo/asset XML externo (editável no Groot2).
    bool loadTreeFromFile(const std::string& filePath);

    /// Define e reconstrói a árvore de comportamento a partir de uma string XML direta.
    bool loadTreeFromXml(std::string_view xml);

    /// Retorna o XML atualmente em execução na árvore de comportamento.
    [[nodiscard]] const std::string& currentTreeXml() const noexcept {
        return currentTreeXml_;
    }

    /// Retorna a origem descritiva da árvore atual (ex: caminho do arquivo, "CustomXml" ou "kDefaultTreeXml").
    [[nodiscard]] const std::string& currentTreeSource() const noexcept {
        return currentTreeSource_;
    }

    /// Executa um ciclo de avaliação (tick) da árvore de comportamento e retorna o vetor de steering calculado.
    SteeringOutput tick(
        const physics::Vector3& currentPos,
        float currentYaw,
        const physics::Vector3& targetPos,
        const physics::Vector3& targetForward,
        float dt,
        const physics::Vector3& spawnOrigin = {0.0F, 0.0F, 0.0F},
        const std::function<bool(const physics::Vector3&, const physics::Vector3&)>& hasLineOfSight = nullptr);

    /// Notifica que a entidade sofreu dano recente, ativando estado de combate temporário mesmo sem visão direta.
    void notifyDamageTaken(float duration = 1.0F) noexcept {
        engagedFromDamageTimer_ = duration;
    }

    /// Atualiza a proporção de vida atual da entidade [0.0f a 1.0f].
    void setHealthRatio(float ratio) noexcept {
        healthRatio_ = std::clamp(ratio, 0.0F, 1.0F);
        if (healthRatio_ <= 0.0F) {
            defeated_ = true;
        }
    }

    /// Sinaliza que a criatura foi derrotada/abatida.
    void notifyDefeat() noexcept {
        defeated_ = true;
    }

    /// Consulta se a criatura está abatida.
    [[nodiscard]] bool isDefeated() const noexcept {
        return defeated_;
    }

    /// Retorna o nome do nó ou ação semântica ativa no ciclo mais recente.
    [[nodiscard]] std::string activeAction() const noexcept {
        return activeAction_;
    }

    /// Define as avaliações neurais e sugestão de política para alimentação do Blackboard.
    void setNeuralEvaluation(
        float vulnerability,
        float threat,
        const physics::Vector3& predictedPos,
        std::string_view policyAction,
        float motionConfidence = 0.5F) noexcept {
        vulnerability_ = vulnerability;
        threat_ = threat;
        predictedPlayerPos_ = predictedPos;
        policyAction_ = std::string(policyAction);
        motionConfidence_ = motionConfidence;
    }

private:
    struct Impl;
    void registerNodes();
    bool buildTree(std::string_view xml, std::string sourceDescription);

    TacticalBotConfig config_;
    DeterministicRng rng_;
    VisionCone visionCone_{};
    HearingSensor hearingSensor_{};

    std::unique_ptr<Impl> impl_{};

    std::string currentTreeXml_{};
    std::string currentTreeSource_{};
    float healthRatio_{1.0F};
    float engagedFromDamageTimer_{0.0F};
    float strafeTimer_{0.0F};
    float strafeDirection_{1.0F};
    float strafeInterval_{0.8F};
    bool defeated_{false};
    std::string activeAction_{"PatrolIdle"};
    float vulnerability_{0.0F};
    float threat_{0.0F};
    physics::Vector3 predictedPlayerPos_{};
    std::string policyAction_{};
    float motionConfidence_{0.5F};
};

} // namespace nimbo::ai
