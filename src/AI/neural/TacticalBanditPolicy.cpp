/**
 * @file
 * @brief Política de bandit contextual para seleção adaptativa de ações táticas.
 * @see https://en.wikipedia.org/wiki/Multi-armed_bandit
 */
#include "nimbo/ai/neural/TacticalBanditPolicy.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace nimbo::ai::neural {

TacticalBanditPolicy::TacticalBanditPolicy(std::uint64_t seed) {
    DeterministicRng rng(seed);
    // 8 entradas de contexto -> 16 ocultas (Tanh) -> 12 ocultas (Tanh) -> 8 ações (Linear logits)
    policyNet_ = NeuralNetwork(
        {8, 16, 12, static_cast<std::size_t>(TacticalActionKind::Count)},
        Activation::Tanh,
        Activation::Linear,
        &rng);
}

Eigen::VectorXf TacticalBanditPolicy::contextToVector(const TacticalPolicyContext& ctx) const {
    Eigen::VectorXf vec(8);
    vec << std::clamp(ctx.distanceToPlayer / 20.0F, 0.0F, 2.0F),
           std::clamp(ctx.playerVulnerability, 0.0F, 1.0F),
           std::clamp(ctx.playerThreat, 0.0F, 1.0F),
           std::clamp(ctx.botHealthRatio, 0.0F, 1.0F),
           ctx.isPlayerAimingAtBot ? 1.0F : 0.0F,
           ctx.isPlayerGrounded ? 1.0F : 0.0F,
           std::clamp(ctx.motionConfidence, 0.0F, 1.0F),
           std::clamp(ctx.timeInCurrentState / 5.0F, 0.0F, 1.0F);
    return vec;
}

TacticalActionKind TacticalBanditPolicy::selectAction(
    const TacticalPolicyContext& context,
    const BotImperfectionProfile& profile,
    DeterministicRng& rng) {

    totalDecisions_++;

    // 1. Erro intencional humano controlado pela taxa epsilon
    if (profile.intentionalMistakeChance > 0.0F && rng.nextFloat() < profile.intentionalMistakeChance) {
        totalMistakesMade_++;
        // Hesitação intencional ou escolha de ação passiva/sub-ótima
        return TacticalActionKind::HesitateMistake;
    }

    // 2. Inferência dos logits da rede neural
    Eigen::VectorXf input = contextToVector(context);
    Eigen::VectorXf logits = policyNet_.forward(input);

    const auto actionCount = static_cast<std::size_t>(TacticalActionKind::Count);

    // 3. Aplica vieses de personalidade da criatura (agressão vs auto-preservação)
    logits[static_cast<std::size_t>(TacticalActionKind::AggressivePursue)] += profile.aggressionBias * 0.5F;
    logits[static_cast<std::size_t>(TacticalActionKind::ExploitOpening)] += profile.aggressionBias * 0.7F;
    logits[static_cast<std::size_t>(TacticalActionKind::PredictiveIntercept)] += profile.aggressionBias * 0.4F;

    logits[static_cast<std::size_t>(TacticalActionKind::EvadeThreat)] += profile.selfPreservationBias * 0.7F;
    logits[static_cast<std::size_t>(TacticalActionKind::TakeCoverOrFallBack)] += profile.selfPreservationBias * 0.5F;

    // Reduz peso de hesitação no fluxo normal (reservada prioritariamente para intentionalMistakeChance)
    logits[static_cast<std::size_t>(TacticalActionKind::HesitateMistake)] -= 2.0F;

    // Se o jogador estiver muito vulnerável, incentiva diretamente ExploitOpening
    if (context.playerVulnerability > 0.6F) {
        logits[static_cast<std::size_t>(TacticalActionKind::ExploitOpening)] += 1.2F;
    }

    // Se a ameaça for crítica e a criatura estiver ferida, incentiva EvadeThreat
    if (context.playerThreat > 0.7F || context.botHealthRatio < 0.3F) {
        logits[static_cast<std::size_t>(TacticalActionKind::EvadeThreat)] += 1.5F;
    }

    // 4. Amostragem Softmax por Temperatura
    const float temperature = std::max(0.05F, profile.temperature);
    float maxLogit = logits.maxCoeff();

    std::vector<float> expValues(actionCount);
    float sumExp = 0.0F;
    for (std::size_t i = 0; i < actionCount; ++i) {
        expValues[i] = std::exp((logits[static_cast<Eigen::Index>(i)] - maxLogit) / temperature);
        sumExp += expValues[i];
    }

    // Roleta / CDF
    const float roll = rng.nextFloat() * sumExp;
    float cumulative = 0.0F;
    for (std::size_t i = 0; i < actionCount; ++i) {
        cumulative += expValues[i];
        if (roll <= cumulative) {
            return static_cast<TacticalActionKind>(i);
        }
    }

    return TacticalActionKind::AggressivePursue;
}

void TacticalBanditPolicy::recordReward(
    TacticalActionKind chosenAction,
    const TacticalPolicyContext& context,
    float reward) {

    Eigen::VectorXf input = contextToVector(context);
    Eigen::VectorXf currentQ = policyNet_.forward(input);

    const auto idx = static_cast<Eigen::Index>(chosenAction);
    if (idx >= 0 && idx < currentQ.size()) {
        // Atualização de gradiente em direção ao valor recompensado
        currentQ[idx] += reward * 0.15F;

        TrainConfig cfg;
        cfg.learningRate = 0.005F;
        cfg.optimizer = OptimizerType::Adam;
        cfg.loss = LossType::MeanSquaredError;

        policyNet_.trainStep(input, currentQ, cfg);
    }
}

std::string TacticalBanditPolicy::serialize() const {
    std::ostringstream ss;
    ss << "NIMBO_BANDIT_POLICY v1\n";
    ss << "DECISIONS " << totalDecisions_ << "\n";
    ss << "MISTAKES " << totalMistakesMade_ << "\n";
    ss << "[POLICY_NET]\n";
    ss << policyNet_.serialize() << "\n";
    ss << "[END_BANDIT_POLICY]\n";
    return ss.str();
}

bool TacticalBanditPolicy::deserialize(std::string_view data) {
    const std::string text(data);
    if (text.find("NIMBO_BANDIT_POLICY v1") == std::string::npos) {
        return false;
    }

    auto posDec = text.find("DECISIONS ");
    if (posDec != std::string::npos) {
        std::istringstream ss(text.substr(posDec + 10));
        ss >> totalDecisions_;
    }

    auto posMis = text.find("MISTAKES ");
    if (posMis != std::string::npos) {
        std::istringstream ss(text.substr(posMis + 9));
        ss >> totalMistakesMade_;
    }

    auto p1 = text.find("[POLICY_NET]");
    if (p1 == std::string::npos) return false;
    p1 += 12;
    while (p1 < text.size() && (text[p1] == '\r' || text[p1] == '\n')) p1++;

    auto p2 = text.find("[END_BANDIT_POLICY]", p1);
    if (p2 == std::string::npos) return false;

    return policyNet_.deserialize(text.substr(p1, p2 - p1));
}

} // namespace nimbo::ai::neural
