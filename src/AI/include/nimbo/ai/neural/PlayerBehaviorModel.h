#pragma once

#include "nimbo/ai/DeterministicRng.h"
#include "nimbo/ai/neural/FeatureNormalizer.h"
#include "nimbo/ai/neural/NeuralNetwork.h"
#include "nimbo/ai/neural/PlayerTelemetry.h"
#include "nimbo/ai/neural/ReplayBuffer.h"
#include "nimbo/physics/Physics.h"

#include <cstddef>
#include <deque>
#include <memory>
#include <string>
#include <string_view>

namespace nimbo::ai::neural {

/**
 * @brief Configurações de hiperparâmetros e taxas de aprendizado para o modelo do jogador.
 */
struct PlayerBehaviorModelConfig {
    float predictionHorizonSeconds{0.5F};   ///< Horizonte temporal para antecipação de movimento (segundos)
    float motionLearningRate{0.005F};       ///< Taxa de aprendizado da rede cinemática
    float vulnerabilityLearningRate{0.008F};///< Taxa de aprendizado do classificador de vulnerabilidade
    float threatLearningRate{0.008F};       ///< Taxa de aprendizado do estimador de perigo
    std::size_t replayCapacity{512};        ///< Capacidade dos buffers de repetição
    std::size_t trainBatchSize{16};         ///< Tamanho do mini-batch para passos de treino
    float trainIntervalSeconds{0.2F};       ///< Intervalo de tempo entre passos de treino online
    std::uint64_t seed{1337ULL};            ///< Semente determinística
};

/**
 * @brief Estimativas e previsões táticas agregadas calculadas para o jogador atual.
 */
struct PlayerTacticalEvaluation {
    physics::Vector3 predictedPosition{};   ///< Posição estimada no horizonte predictionHorizonSeconds
    physics::Vector3 predictedVelocity{};   ///< Vetor de velocidade estimado
    float motionConfidence{0.5F};           ///< Grau de confiança na previsão de posição [0, 1]
    float vulnerabilityScore{0.0F};         ///< Score de vulnerabilidade / abertura para ataque [0, 1]
    float threatScore{0.0F};                ///< Nível de perigo iminente oferecido pelo jogador [0, 1]
    bool isLikelyToJump{false};             ///< Previsão de salto / evasão vertical do jogador
    bool isAimingAtTarget{false};           ///< Jogador está com a mira alinhada para a criatura
};

/**
 * @brief Amostra pendente para aprendizado temporal autossupervisionado de movimento.
 */
struct PendingMotionSample {
    float recordTime{0.0F};
    float targetTime{0.0F};
    Eigen::VectorXf rawFeatures{};
    physics::Vector3 originPos{};
};

/**
 * @brief Modelo neural adaptativo compartilhado do comportamento do jogador.
 * Analisa telemetria contínua, aprende online em tempo de jogo (autossupervisionado + feedback)
 * e fornece inferência em tempo real para tomada de decisão das criaturas.
 */
class PlayerBehaviorModel {
public:
    explicit PlayerBehaviorModel(
        const PlayerBehaviorModelConfig& config = PlayerBehaviorModelConfig{});

    ~PlayerBehaviorModel() = default;

    /**
     * @brief Atualiza a telemetria, gera amostras de treino temporal e executa passos de gradiente online.
     * @param dt Delta time do frame de simulação.
     * @param telemetry Histórico de telemetria e eventos discretos do jogador.
     */
    void update(float dt, const PlayerTelemetryRecorder& telemetry);

    /**
     * @brief Avalia o estado atual do jogador a partir de uma posição e perspectiva de bot de referência.
     * @param botPosition Posição da criatura avaliadora.
     * @param latestSample Última amostra de telemetria disponível.
     * @return Estrutura completa de avaliação tática com posição antecipada e scores.
     */
    [[nodiscard]] PlayerTacticalEvaluation evaluate(
        const physics::Vector3& botPosition,
        const PlayerTelemetrySample& latestSample);

    /**
     * @brief Notifica o modelo sobre acerto de projétil ou golpe no jogador (recompensa de predição).
     */
    void notifyBotHitPlayer(float damage);

    /**
     * @brief Notifica o modelo sobre golpe sofrido por um bot (aumento imediato de perigo).
     */
    void notifyBotTookDamage(float damage);

    /**
     * @brief Retorna as métricas de perda recentes das redes neurais.
     */
    [[nodiscard]] float latestMotionLoss() const noexcept { return latestMotionLoss_; }
    [[nodiscard]] float latestVulnerabilityLoss() const noexcept { return latestVulnerabilityLoss_; }
    [[nodiscard]] float latestThreatLoss() const noexcept { return latestThreatLoss_; }
    [[nodiscard]] std::uint64_t totalTrainSteps() const noexcept { return totalTrainSteps_; }

    /**
     * @brief Serializa toda a estrutura de pesos e momentos dos normalizadores em texto versionado.
     */
    [[nodiscard]] std::string serialize() const;

    /**
     * @brief Restaura pesos e estatísticas de uma string serializada.
     */
    bool deserialize(std::string_view data);

    /**
     * @brief Reseta os pesos das redes e limpa os buffers de repetição para estado inicial.
     */
    void reset();

private:
    void initializeNetworks();
    void stepMotionTraining(const PlayerTelemetryRecorder& telemetry);
    void stepVulnerabilityTraining(const PlayerTelemetryRecorder& telemetry);
    void stepThreatTraining(const PlayerTelemetryRecorder& telemetry);

    PlayerBehaviorModelConfig config_{};
    DeterministicRng rng_;

    // Redes neurais especializadas
    NeuralNetwork motionNet_;            ///< Input: 9 features -> Output: 3 (dx, dy, dz)
    NeuralNetwork vulnerabilityNet_;     ///< Input: 8 features -> Output: 1 (score [0, 1])
    NeuralNetwork threatNet_;            ///< Input: 8 features -> Output: 1 (score [0, 1])

    // Normalizadores Welford para cada espaço de entrada
    FeatureNormalizer motionNormalizer_{9};
    FeatureNormalizer vulnerabilityNormalizer_{8};
    FeatureNormalizer threatNormalizer_{8};

    // Experience Replay Buffers
    ReplayBuffer motionBuffer_;
    ReplayBuffer vulnerabilityBuffer_;
    ReplayBuffer threatBuffer_;

    // Fila de amostras pendentes para autossupervisão no tempo t + horizon
    std::deque<PendingMotionSample> pendingMotionSamples_{};

    float simTime_{0.0F};
    float trainAccumulator_{0.0F};

    float latestMotionLoss_{0.0F};
    float latestVulnerabilityLoss_{0.0F};
    float latestThreatLoss_{0.0F};
    std::uint64_t totalTrainSteps_{0};
};

} // namespace nimbo::ai::neural
