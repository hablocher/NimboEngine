#pragma once

#include "nimbo/ai/DeterministicRng.h"
#include "nimbo/ai/neural/NeuralNetwork.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace nimbo::ai::neural {

/**
 * @brief Conjunto de ações táticas de alto nível sugeridas pela política neural.
 */
enum class TacticalActionKind {
    AggressivePursue = 0,   ///< Perseguição direta ofensiva
    ExploitOpening,         ///< Aproveitar abertura do jogador (salto, reload, costas)
    PredictiveIntercept,    ///< Antecipar rota futura do jogador e interceptar
    FlankLeft,              ///< Flanquear pela esquerda do jogador
    FlankRight,             ///< Flanquear pela direita do jogador
    EvadeThreat,            ///< Esquiva rápida defensiva (salto, dash, habilidade)
    TakeCoverOrFallBack,    ///< Recuo tático ou busca por cobertura
    HesitateMistake,        ///< Erro humano intencional (hesitação, não atacar)
    Count
};

[[nodiscard]] constexpr std::string_view tacticalActionToString(TacticalActionKind kind) noexcept {
    switch (kind) {
        case TacticalActionKind::AggressivePursue: return "AggressivePursue";
        case TacticalActionKind::ExploitOpening: return "ExploitOpening";
        case TacticalActionKind::PredictiveIntercept: return "PredictiveIntercept";
        case TacticalActionKind::FlankLeft: return "FlankLeft";
        case TacticalActionKind::FlankRight: return "FlankRight";
        case TacticalActionKind::EvadeThreat: return "EvadeThreat";
        case TacticalActionKind::TakeCoverOrFallBack: return "TakeCoverOrFallBack";
        case TacticalActionKind::HesitateMistake: return "HesitateMistake";
        default: return "Unknown";
    }
}

/**
 * @brief Estado de contexto tático para avaliação pela política contextual.
 */
struct TacticalPolicyContext {
    float distanceToPlayer{10.0F};       ///< Distância em metros
    float playerVulnerability{0.0F};     ///< Score [0, 1] vindo do PlayerBehaviorModel
    float playerThreat{0.0F};            ///< Score [0, 1] vindo do PlayerBehaviorModel
    float botHealthRatio{1.0F};          ///< Saúde atual do bot [0, 1]
    bool isPlayerAimingAtBot{false};     ///< Jogador está mirando diretamente no bot
    bool isPlayerGrounded{true};         ///< Jogador está no solo
    float motionConfidence{0.5F};        ///< Grau de certeza na predição de rota
    float timeInCurrentState{0.0F};      ///< Tempo contínuo na mesma ação (evita jitter)
};

/**
 * @brief Parâmetros de calibração comportamental e imperfeição intencional do bot.
 */
struct BotImperfectionProfile {
    float temperature{0.8F};            ///< Temperatura Softmax: baixa = tryhard, alta = errático/criativo
    float intentionalMistakeChance{0.1F};///< Probabilidade epsilon de cometer erro intencional
    float aggressionBias{0.0F};         ///< Viés aditivo para ações ofensivas [-1.0, 1.0]
    float selfPreservationBias{0.0F};   ///< Viés aditivo para evasão/recuo [-1.0, 1.0]
};

/**
 * @brief Política neural de tomada de decisão tática adaptativa com amostragem estocástica e erros intencionais.
 */
class TacticalBanditPolicy {
public:
    explicit TacticalBanditPolicy(std::uint64_t seed = 4242ULL);

    /**
     * @brief Seleciona a melhor ação tática para o contexto atual respeitando temperatura e erros intencionais.
     * @param context Vetor de características de contexto da situação de combate.
     * @param profile Parâmetros de personalidade, agressão e taxa de erro da criatura.
     * @param rng Gerador determinístico de números aleatórios.
     * @return Ação tática selecionada.
     */
    [[nodiscard]] TacticalActionKind selectAction(
        const TacticalPolicyContext& context,
        const BotImperfectionProfile& profile,
        DeterministicRng& rng);

    /**
     * @brief Registra feedback / recompensa para a última ação tomada (aprendizado por reforço).
     * @param chosenAction Ação executada.
     * @param context Contexto em que a ação foi tomada.
     * @param reward Recompensa escalar (+1.0 sucesso, -1.0 falha).
     */
    void recordReward(
        TacticalActionKind chosenAction,
        const TacticalPolicyContext& context,
        float reward);

    /**
     * @brief Serializa os pesos da política para persistência.
     */
    [[nodiscard]] std::string serialize() const;

    /**
     * @brief Restaura os pesos serializados da política.
     */
    bool deserialize(std::string_view data);

    [[nodiscard]] std::uint64_t totalDecisions() const noexcept { return totalDecisions_; }
    [[nodiscard]] std::uint64_t totalMistakesMade() const noexcept { return totalMistakesMade_; }

private:
    [[nodiscard]] Eigen::VectorXf contextToVector(const TacticalPolicyContext& ctx) const;

    NeuralNetwork policyNet_;           ///< MLP: 8 entradas de contexto -> 8 Q-values / logits de ação
    std::uint64_t totalDecisions_{0};
    std::uint64_t totalMistakesMade_{0};
};

} // namespace nimbo::ai::neural
