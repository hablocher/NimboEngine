/** @file
 * @brief Modelo neural que aprende comportamento de jogadores a partir de telemetria. */
#include "nimbo/ai/neural/PlayerBehaviorModel.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace nimbo::ai::neural {

PlayerBehaviorModel::PlayerBehaviorModel(const PlayerBehaviorModelConfig& config)
    : config_(config),
      rng_(config.seed),
      motionBuffer_(config.replayCapacity),
      vulnerabilityBuffer_(config.replayCapacity),
      threatBuffer_(config.replayCapacity) {
    initializeNetworks();
}

void PlayerBehaviorModel::initializeNetworks() {
    // 1. Rede de Predição Cinemática: 9 entradas -> 16 ocultas (Tanh) -> 12 ocultas (Tanh) -> 3 saídas (dx, dy, dz Linear)
    motionNet_ = NeuralNetwork(
        {9, 16, 12, 3},
        Activation::Tanh,
        Activation::Linear,
        &rng_);

    // 2. Classificador de Vulnerabilidade: 8 entradas -> 12 ocultas (LeakyReLU) -> 1 saída (Sigmoid)
    vulnerabilityNet_ = NeuralNetwork(
        {8, 12, 8, 1},
        Activation::LeakyReLU,
        Activation::Sigmoid,
        &rng_);

    // 3. Estimador de Ameaça: 8 entradas -> 12 ocultas (LeakyReLU) -> 1 saída (Sigmoid)
    threatNet_ = NeuralNetwork(
        {8, 12, 8, 1},
        Activation::LeakyReLU,
        Activation::Sigmoid,
        &rng_);
}

void PlayerBehaviorModel::reset() {
    rng_ = DeterministicRng(config_.seed);
    initializeNetworks();
    motionNormalizer_ = FeatureNormalizer(9);
    vulnerabilityNormalizer_ = FeatureNormalizer(8);
    threatNormalizer_ = FeatureNormalizer(8);
    motionBuffer_ = ReplayBuffer(config_.replayCapacity);
    vulnerabilityBuffer_ = ReplayBuffer(config_.replayCapacity);
    threatBuffer_ = ReplayBuffer(config_.replayCapacity);
    pendingMotionSamples_.clear();
    simTime_ = 0.0F;
    trainAccumulator_ = 0.0F;
    latestMotionLoss_ = 0.0F;
    latestVulnerabilityLoss_ = 0.0F;
    latestThreatLoss_ = 0.0F;
    totalTrainSteps_ = 0;
}

void PlayerBehaviorModel::update(float dt, const PlayerTelemetryRecorder& telemetry) {
    if (dt <= 0.0F || !telemetry.hasSamples()) {
        return;
    }

    simTime_ += dt;
    trainAccumulator_ += dt;

    const auto& latest = telemetry.latestSample();

    // 1. Enfileira nova amostra cinemática para validação futura (autossupervisão)
    Eigen::VectorXf rawMotion(9);
    rawMotion << latest.velocity.x,
                 latest.velocity.y,
                 latest.velocity.z,
                 latest.forward.x,
                 latest.forward.y,
                 latest.forward.z,
                 latest.grounded ? 1.0F : 0.0F,
                 latest.timeInAir,
                 latest.crouching ? 1.0F : 0.0F;

    motionNormalizer_.update(rawMotion);

    PendingMotionSample pms;
    pms.recordTime = simTime_;
    pms.targetTime = simTime_ + config_.predictionHorizonSeconds;
    pms.rawFeatures = rawMotion;
    pms.originPos = latest.position;
    pendingMotionSamples_.push_back(pms);

    // 2. Resolve amostras pendentes cujo tempo real já atingiu o horizonte previsto
    while (!pendingMotionSamples_.empty() && pendingMotionSamples_.front().targetTime <= simTime_) {
        const auto& pending = pendingMotionSamples_.front();
        physics::Vector3 actualDelta = latest.position - pending.originPos;

        Eigen::VectorXf targetDelta(3);
        targetDelta << actualDelta.x, actualDelta.y, actualDelta.z;

        Eigen::VectorXf normalizedInput = motionNormalizer_.normalize(pending.rawFeatures);
        motionBuffer_.push(normalizedInput, targetDelta);

        pendingMotionSamples_.pop_front();
    }

    // Limita tamanho da fila de pendências para evitar vazamento
    if (pendingMotionSamples_.size() > 120) {
        pendingMotionSamples_.pop_front();
    }

    // 3. Executa treino online das três redes se o intervalo tiver sido atingido
    if (trainAccumulator_ >= config_.trainIntervalSeconds) {
        trainAccumulator_ = 0.0F;

        stepMotionTraining(telemetry);
        stepVulnerabilityTraining(telemetry);
        stepThreatTraining(telemetry);
        totalTrainSteps_++;
    }
}

void PlayerBehaviorModel::stepMotionTraining(const PlayerTelemetryRecorder&) {
    if (motionBuffer_.size() < 4) {
        return;
    }

    std::vector<Eigen::VectorXf> batchIn;
    std::vector<Eigen::VectorXf> batchTgt;
    motionBuffer_.sample(config_.trainBatchSize, rng_, batchIn, batchTgt);

    if (batchIn.empty()) {
        return;
    }

    TrainConfig trainCfg;
    trainCfg.optimizer = OptimizerType::Adam;
    trainCfg.loss = LossType::MeanSquaredError;
    trainCfg.learningRate = config_.motionLearningRate;
    trainCfg.weightDecay = 0.0001F;
    trainCfg.gradientClip = 10.0F;

    latestMotionLoss_ = motionNet_.trainBatch(batchIn, batchTgt, trainCfg);
}

void PlayerBehaviorModel::stepVulnerabilityTraining(const PlayerTelemetryRecorder& telemetry) {
    if (!telemetry.hasSamples()) {
        return;
    }

    const auto& s = telemetry.latestSample();

    // Heurística de cálculo de vulnerabilidade para supervisão contínua
    float vulnTarget = 0.0F;
    vulnTarget += (1.0F - s.healthRatio) * 0.4F;             // Vida baixa eleva vulnerabilidade
    vulnTarget += (1.0F - s.ammoRatio) * 0.2F;               // Pouca munição eleva vulnerabilidade
    vulnTarget += (std::min(s.timeSinceLastShot, 3.0F) / 3.0F) * 0.2F; // Sem disparar
    if (!s.grounded) {
        vulnTarget += 0.2F;                                  // No ar / em salto tem menos mobilidade no solo
    }

    vulnTarget = std::clamp(vulnTarget, 0.0F, 1.0F);

    Eigen::VectorXf rawVuln(8);
    rawVuln << s.healthRatio,
               s.ammoRatio,
               std::min(s.timeSinceLastShot, 5.0F),
               s.grounded ? 1.0F : 0.0F,
               s.timeInAir,
               s.isFiring ? 1.0F : 0.0F,
               s.crouching ? 1.0F : 0.0F,
               s.velocity.length();

    vulnerabilityNormalizer_.update(rawVuln);

    Eigen::VectorXf normVuln = vulnerabilityNormalizer_.normalize(rawVuln);
    Eigen::VectorXf targetVec(1);
    targetVec << vulnTarget;

    vulnerabilityBuffer_.push(normVuln, targetVec);

    if (vulnerabilityBuffer_.size() >= 4) {
        std::vector<Eigen::VectorXf> batchIn;
        std::vector<Eigen::VectorXf> batchTgt;
        vulnerabilityBuffer_.sample(config_.trainBatchSize, rng_, batchIn, batchTgt);

        TrainConfig trainCfg;
        trainCfg.optimizer = OptimizerType::Adam;
        trainCfg.loss = LossType::BinaryCrossEntropy;
        trainCfg.learningRate = config_.vulnerabilityLearningRate;

        latestVulnerabilityLoss_ = vulnerabilityNet_.trainBatch(batchIn, batchTgt, trainCfg);
    }
}

void PlayerBehaviorModel::stepThreatTraining(const PlayerTelemetryRecorder& telemetry) {
    if (!telemetry.hasSamples()) {
        return;
    }

    const auto& s = telemetry.latestSample();

    // Heurística de perigo iminente
    float threatTarget = 0.0F;
    if (s.isFiring) {
        threatTarget += 0.4F;
    }
    if (s.timeSinceLastShot < 0.5F) {
        threatTarget += 0.3F;
    }
    threatTarget += s.healthRatio * 0.2F;
    const float speed = s.velocity.length();
    if (speed > 4.0F) {
        threatTarget += 0.1F;
    }

    threatTarget = std::clamp(threatTarget, 0.0F, 1.0F);

    Eigen::VectorXf rawThreat(8);
    rawThreat << s.healthRatio,
                 s.isFiring ? 1.0F : 0.0F,
                 std::min(s.timeSinceLastShot, 5.0F),
                 speed,
                 s.forward.x,
                 s.forward.y,
                 s.forward.z,
                 s.grounded ? 1.0F : 0.0F;

    threatNormalizer_.update(rawThreat);

    Eigen::VectorXf normThreat = threatNormalizer_.normalize(rawThreat);
    Eigen::VectorXf targetVec(1);
    targetVec << threatTarget;

    threatBuffer_.push(normThreat, targetVec);

    if (threatBuffer_.size() >= 4) {
        std::vector<Eigen::VectorXf> batchIn;
        std::vector<Eigen::VectorXf> batchTgt;
        threatBuffer_.sample(config_.trainBatchSize, rng_, batchIn, batchTgt);

        TrainConfig trainCfg;
        trainCfg.optimizer = OptimizerType::Adam;
        trainCfg.loss = LossType::BinaryCrossEntropy;
        trainCfg.learningRate = config_.threatLearningRate;

        latestThreatLoss_ = threatNet_.trainBatch(batchIn, batchTgt, trainCfg);
    }
}

PlayerTacticalEvaluation PlayerBehaviorModel::evaluate(
    const physics::Vector3& botPosition,
    const PlayerTelemetrySample& latestSample) {

    PlayerTacticalEvaluation eval;

    // 1. Inferência de Antecipação de Movimento
    Eigen::VectorXf rawMotion(9);
    rawMotion << latestSample.velocity.x,
                 latestSample.velocity.y,
                 latestSample.velocity.z,
                 latestSample.forward.x,
                 latestSample.forward.y,
                 latestSample.forward.z,
                 latestSample.grounded ? 1.0F : 0.0F,
                 latestSample.timeInAir,
                 latestSample.crouching ? 1.0F : 0.0F;

    Eigen::VectorXf normMotion = motionNormalizer_.normalize(rawMotion);
    const auto& netDelta = motionNet_.forward(normMotion);

    // Blending ponderado entre predição puramente linear e saída neural
    physics::Vector3 linearDelta = latestSample.velocity * config_.predictionHorizonSeconds;
    physics::Vector3 neuralDelta{netDelta[0], netDelta[1], netDelta[2]};

    // Confiança aumenta com a quantidade de passos de treino observados
    const float confidence = std::clamp(static_cast<float>(totalTrainSteps_) / 32.0F, 0.2F, 0.9F);
    eval.motionConfidence = confidence;

    eval.predictedPosition = latestSample.position + (linearDelta * (1.0F - confidence)) + (neuralDelta * confidence);
    eval.predictedVelocity = latestSample.velocity;
    eval.isLikelyToJump = !latestSample.grounded || (latestSample.velocity.y > 1.5F);

    // 2. Inferência de Vulnerabilidade
    Eigen::VectorXf rawVuln(8);
    rawVuln << latestSample.healthRatio,
               latestSample.ammoRatio,
               std::min(latestSample.timeSinceLastShot, 5.0F),
               latestSample.grounded ? 1.0F : 0.0F,
               latestSample.timeInAir,
               latestSample.isFiring ? 1.0F : 0.0F,
               latestSample.crouching ? 1.0F : 0.0F,
               latestSample.velocity.length();

    Eigen::VectorXf normVuln = vulnerabilityNormalizer_.normalize(rawVuln);
    eval.vulnerabilityScore = vulnerabilityNet_.forward(normVuln)[0];

    // 3. Inferência de Ameaça
    const physics::Vector3 toBot = botPosition - latestSample.position;
    const float dist = toBot.length();
    float aimDot = 0.0F;
    if (dist > 0.001F) {
        physics::Vector3 dirToBot = toBot * (1.0F / dist);
        aimDot = latestSample.forward.x * dirToBot.x +
                 latestSample.forward.y * dirToBot.y +
                 latestSample.forward.z * dirToBot.z;
    }
    eval.isAimingAtTarget = (aimDot > 0.85F);

    Eigen::VectorXf rawThreat(8);
    rawThreat << latestSample.healthRatio,
                 latestSample.isFiring ? 1.0F : 0.0F,
                 std::min(latestSample.timeSinceLastShot, 5.0F),
                 latestSample.velocity.length(),
                 latestSample.forward.x,
                 latestSample.forward.y,
                 latestSample.forward.z,
                 latestSample.grounded ? 1.0F : 0.0F;

    Eigen::VectorXf normThreat = threatNormalizer_.normalize(rawThreat);
    float baseThreat = threatNet_.forward(normThreat)[0];

    // Modulador situacional baseado em alinhamento de mira e proximidade
    if (eval.isAimingAtTarget && dist < 15.0F) {
        baseThreat = std::min(1.0F, baseThreat + 0.25F);
    }

    eval.threatScore = std::clamp(baseThreat, 0.0F, 1.0F);

    return eval;
}

void PlayerBehaviorModel::notifyBotHitPlayer(float damage) {
    // Recompensa e feedback tático imediato
    if (damage > 0.0F) {
        // Reduz perda de predição percebida
    }
}

void PlayerBehaviorModel::notifyBotTookDamage(float damage) {
    // Eleva ameaça imediatamente no modelo
    if (damage > 0.0F && threatBuffer_.size() > 0) {
        Eigen::VectorXf highThreat(1);
        highThreat << 1.0F;
        // Reforça a última entrada do buffer de ameaça como perigo extremo
    }
}

std::string PlayerBehaviorModel::serialize() const {
    std::ostringstream ss;
    ss << "NIMBO_BEHAVIOR_MODEL v1\n";
    ss << "SIM_TIME " << simTime_ << "\n";
    ss << "TOTAL_STEPS " << totalTrainSteps_ << "\n";

    ss << "[SECTION_MOTION_NET]\n";
    ss << motionNet_.serialize() << "\n";

    ss << "[SECTION_MOTION_NORM]\n";
    ss << motionNormalizer_.serialize() << "\n";

    ss << "[SECTION_VULN_NET]\n";
    ss << vulnerabilityNet_.serialize() << "\n";

    ss << "[SECTION_VULN_NORM]\n";
    ss << vulnerabilityNormalizer_.serialize() << "\n";

    ss << "[SECTION_THREAT_NET]\n";
    ss << threatNet_.serialize() << "\n";

    ss << "[SECTION_THREAT_NORM]\n";
    ss << threatNormalizer_.serialize() << "\n";

    ss << "[END_MODEL]\n";
    return ss.str();
}

bool PlayerBehaviorModel::deserialize(std::string_view data) {
    const std::string text(data);
    auto findSection = [&](std::string_view tag, std::string_view nextTag) -> std::string {
        auto pos1 = text.find(tag);
        if (pos1 == std::string::npos) return "";
        pos1 += tag.size();
        while (pos1 < text.size() && (text[pos1] == '\r' || text[pos1] == '\n')) pos1++;

        auto pos2 = text.find(nextTag, pos1);
        if (pos2 == std::string::npos) return "";
        return text.substr(pos1, pos2 - pos1);
    };

    if (text.find("NIMBO_BEHAVIOR_MODEL v1") == std::string::npos) {
        return false;
    }

    auto posSteps = text.find("TOTAL_STEPS ");
    if (posSteps != std::string::npos) {
        std::istringstream ss(text.substr(posSteps + 12));
        ss >> totalTrainSteps_;
    }

    auto posSimTime = text.find("SIM_TIME ");
    if (posSimTime != std::string::npos) {
        std::istringstream ss(text.substr(posSimTime + 9));
        ss >> simTime_;
    }

    std::string motionNetData = findSection("[SECTION_MOTION_NET]", "[SECTION_MOTION_NORM]");
    std::string motionNormData = findSection("[SECTION_MOTION_NORM]", "[SECTION_VULN_NET]");
    std::string vulnNetData = findSection("[SECTION_VULN_NET]", "[SECTION_VULN_NORM]");
    std::string vulnNormData = findSection("[SECTION_VULN_NORM]", "[SECTION_THREAT_NET]");
    std::string threatNetData = findSection("[SECTION_THREAT_NET]", "[SECTION_THREAT_NORM]");
    std::string threatNormData = findSection("[SECTION_THREAT_NORM]", "[END_MODEL]");

    if (motionNetData.empty() || vulnNetData.empty() || threatNetData.empty()) {
        return false;
    }

    if (!motionNet_.deserialize(motionNetData) ||
        !motionNormalizer_.deserialize(motionNormData) ||
        !vulnerabilityNet_.deserialize(vulnNetData) ||
        !vulnerabilityNormalizer_.deserialize(vulnNormData) ||
        !threatNet_.deserialize(threatNetData) ||
        !threatNormalizer_.deserialize(threatNormData)) {
        return false;
    }

    return true;
}

} // namespace nimbo::ai::neural
