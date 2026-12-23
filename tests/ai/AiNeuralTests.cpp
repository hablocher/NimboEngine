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
void testNeuralNetworkBasicsAndXor() {
    std::cout << "[TESTE] NeuralNetwork: convergencia XOR com Adam e determinismo..." << std::endl;
    using namespace nimbo::ai::neural;

    nimbo::ai::DeterministicRng rng(42ULL);
    NeuralNetwork net({2, 8, 1}, Activation::Tanh, Activation::Sigmoid, &rng);
    assert(net.inputSize() == 2);
    assert(net.outputSize() == 1);

    TrainConfig trainCfg;
    trainCfg.optimizer = OptimizerType::Adam;
    trainCfg.loss = LossType::MeanSquaredError;
    trainCfg.learningRate = 0.08F;
    trainCfg.weightDecay = 0.0001F;

    std::vector<Eigen::VectorXf> xData(4, Eigen::VectorXf(2));
    xData[0] << 0.0F, 0.0F;
    xData[1] << 0.0F, 1.0F;
    xData[2] << 1.0F, 0.0F;
    xData[3] << 1.0F, 1.0F;

    std::vector<Eigen::VectorXf> yData(4, Eigen::VectorXf(1));
    yData[0] << 0.0F;
    yData[1] << 1.0F;
    yData[2] << 1.0F;
    yData[3] << 0.0F;

    float initialLoss = 0.0F;
    for (size_t i = 0; i < 4; ++i) {
        const auto& pred = net.forward(xData[i]);
        float diff = pred[0] - yData[i][0];
        initialLoss += diff * diff;
    }
    initialLoss /= 4.0F;

    float finalLoss = initialLoss;
    for (int epoch = 0; epoch < 600; ++epoch) {
        finalLoss = 0.0F;
        for (size_t i = 0; i < 4; ++i) {
            finalLoss += net.trainStep(xData[i], yData[i], trainCfg);
        }
        finalLoss /= 4.0F;
    }

    assert(finalLoss < initialLoss);
    assert(finalLoss < 0.08F);

    auto p00 = net.forward(xData[0])[0];
    auto p01 = net.forward(xData[1])[0];
    auto p10 = net.forward(xData[2])[0];
    auto p11 = net.forward(xData[3])[0];

    assert(p00 < 0.25F);
    assert(p01 > 0.75F);
    assert(p10 > 0.75F);
    assert(p11 < 0.25F);
}

void testNeuralNetworkSerialization() {
    std::cout << "[TESTE] NeuralNetwork: serializacao e desserializacao de pesos..." << std::endl;
    using namespace nimbo::ai::neural;

    nimbo::ai::DeterministicRng rng(1337ULL);
    NeuralNetwork net1({3, 6, 2}, Activation::LeakyReLU, Activation::Linear, &rng);

    Eigen::VectorXf inSample(3);
    inSample << 0.5F, -0.2F, 1.0F;
    Eigen::VectorXf targetSample(2);
    targetSample << 1.0F, -0.5F;

    TrainConfig cfg;
    net1.trainStep(inSample, targetSample, cfg);

    std::string serialized = net1.serialize();
    assert(!serialized.empty());

    NeuralNetwork net2;
    assert(net2.deserialize(serialized));
    assert(net2.inputSize() == net1.inputSize());
    assert(net2.outputSize() == net1.outputSize());

    auto out1 = net1.forward(inSample);
    auto out2 = net2.forward(inSample);

    assert(out1.size() == out2.size());
    for (Eigen::Index i = 0; i < out1.size(); ++i) {
        assert(std::abs(out1[i] - out2[i]) < 1e-5F);
    }
}

void testFeatureNormalizer() {
    std::cout << "[TESTE] FeatureNormalizer: Welford running stats e inversao..." << std::endl;
    using namespace nimbo::ai::neural;

    FeatureNormalizer normalizer(3);
    assert(normalizer.dimension() == 3);
    assert(normalizer.count() == 0);

    nimbo::ai::DeterministicRng rng(777ULL);
    for (int i = 0; i < 200; ++i) {
        Eigen::VectorXf x(3);
        x << 10.0F + rng.nextFloatRange(-2.0F, 2.0F),
             -5.0F + rng.nextFloatRange(-1.0F, 1.0F),
             100.0F + rng.nextFloatRange(-20.0F, 20.0F);
        normalizer.update(x);
    }

    assert(normalizer.count() == 200);
    assert(std::abs(normalizer.mean()[0] - 10.0F) < 1.0F);
    assert(std::abs(normalizer.mean()[1] - (-5.0F)) < 1.0F);
    assert(std::abs(normalizer.mean()[2] - 100.0F) < 5.0F);

    Eigen::VectorXf testVec(3);
    testVec << 10.5F, -5.2F, 95.0F;
    auto normalized = normalizer.normalize(testVec);
    auto restored = normalizer.denormalize(normalized);

    for (Eigen::Index i = 0; i < testVec.size(); ++i) {
        assert(std::abs(testVec[i] - restored[i]) < 1e-4F);
    }

    // Roundtrip de serialização
    std::string serialized = normalizer.serialize();
    assert(!serialized.empty());

    FeatureNormalizer loaded;
    assert(loaded.deserialize(serialized));
    assert(loaded.dimension() == normalizer.dimension());
    assert(loaded.count() == normalizer.count());
    auto loadedNorm = loaded.normalize(testVec);
    for (Eigen::Index i = 0; i < 3; ++i) {
        assert(std::abs(normalized[i] - loadedNorm[i]) < 1e-6F);
    }
}

void testReplayBuffer() {
    std::cout << "[TESTE] ReplayBuffer: circularidade e amostragem de mini-batch..." << std::endl;
    using namespace nimbo::ai::neural;

    ReplayBuffer buffer(5);
    assert(buffer.capacity() == 5);
    assert(buffer.empty());
    assert(buffer.size() == 0);

    for (int i = 0; i < 10; ++i) {
        Eigen::VectorXf in(1);
        in[0] = static_cast<float>(i);
        Eigen::VectorXf tgt(1);
        tgt[0] = static_cast<float>(i * 2);
        buffer.push(in, tgt);
    }

    assert(buffer.size() == 5);

    // Os últimos 5 devem ser 5, 6, 7, 8, 9
    nimbo::ai::DeterministicRng rng(1234ULL);
    std::vector<Eigen::VectorXf> batchIn;
    std::vector<Eigen::VectorXf> batchTgt;
    buffer.sample(3, rng, batchIn, batchTgt);
    assert(batchIn.size() == 3);
    assert(batchTgt.size() == 3);
    for (size_t i = 0; i < batchIn.size(); ++i) {
        assert(batchIn[i][0] >= 5.0F && batchIn[i][0] <= 9.0F);
        assert(std::abs(batchTgt[i][0] - batchIn[i][0] * 2.0F) < 1e-4F);
    }
}

void testPlayerTelemetry() {
    std::cout << "[TESTE] PlayerTelemetry: amostragem cinematica e contadores..." << std::endl;
    using namespace nimbo::ai::neural;

    PlayerTelemetryRecorder telemetry(32, 64);
    assert(!telemetry.hasSamples());
    assert(telemetry.samples().empty());

    // Simula 10 amostras
    for (int i = 0; i < 10; ++i) {
        PlayerTelemetrySample s;
        s.timestamp = i * 0.1F;
        s.position = {static_cast<float>(i), 0.0F, 0.0F};
        s.velocity = {10.0F, 0.0F, 0.0F};
        s.isFiring = (i % 3 == 0);
        telemetry.recordSample(s);
    }

    assert(telemetry.hasSamples());
    assert(telemetry.samples().size() == 10);
    assert(telemetry.latestSample().position.x == 9.0F);

    // Registra eventos de combate
    CombatEvent ev1;
    ev1.kind = CombatEventKind::PlayerFiredHitscan;
    ev1.timestamp = 0.5F;
    telemetry.recordEvent(ev1);

    CombatEvent ev2;
    ev2.kind = CombatEventKind::BotDodgedPlayerAttack;
    ev2.timestamp = 0.8F;
    telemetry.recordEvent(ev2);

    assert(telemetry.events().size() == 2);
    assert(telemetry.events().back().kind == CombatEventKind::BotDodgedPlayerAttack);

    std::ostringstream csvStream;
    telemetry.exportCsv(csvStream);
    assert(csvStream.str().find("timestamp,px,py,pz") != std::string::npos);
}

void testPlayerBehaviorModel() {
    std::cout << "[TESTE] PlayerBehaviorModel: treino online, antecipacao cinematica e serializacao..." << std::endl;
    using namespace nimbo::ai::neural;

    PlayerBehaviorModelConfig cfg;
    cfg.predictionHorizonSeconds = 0.5F;
    cfg.trainIntervalSeconds = 0.05F;
    cfg.trainBatchSize = 8;
    cfg.seed = 999ULL;

    PlayerBehaviorModel model(cfg);
    PlayerTelemetryRecorder telemetry(128, 128);

    // Simula 3 segundos de movimento retilíneo do jogador a 10 m/s em +Z
    const float dt = 0.016F; // 60 FPS
    for (int frame = 0; frame < 180; ++frame) {
        PlayerTelemetrySample s;
        s.timestamp = frame * dt;
        s.position = {0.0F, 1.0F, frame * dt * 10.0F};
        s.velocity = {0.0F, 0.0F, 10.0F};
        s.forward = {0.0F, 0.0F, 1.0F};
        s.grounded = true;
        s.healthRatio = 1.0F;
        s.ammoRatio = 1.0F;
        s.isFiring = (frame > 100);
        s.timeSinceLastShot = (frame > 100) ? 0.0F : 5.0F;

        telemetry.recordSample(s);
        model.update(dt, telemetry);
    }

    assert(model.totalTrainSteps() > 0);

    const auto& lastSample = telemetry.latestSample();
    nimbo::physics::Vector3 botPos{0.0F, 1.0F, lastSample.position.z + 10.0F};
    auto eval = model.evaluate(botPos, lastSample);

    // A posição prevista para 0.5s à frente deve estar aproximadamente a +5m em Z
    assert(eval.predictedPosition.z > lastSample.position.z + 2.0F);
    assert(eval.vulnerabilityScore >= 0.0F && eval.vulnerabilityScore <= 1.0F);
    assert(eval.threatScore >= 0.0F && eval.threatScore <= 1.0F);
    assert(eval.motionConfidence >= 0.2F);

    // Teste de serialização
    std::string serialized = model.serialize();
    assert(!serialized.empty());
    assert(serialized.find("NIMBO_BEHAVIOR_MODEL v1") != std::string::npos);

    PlayerBehaviorModel restoredModel;
    assert(restoredModel.deserialize(serialized));

    auto restoredEval = restoredModel.evaluate(botPos, lastSample);
    assert(std::abs(restoredEval.predictedPosition.z - eval.predictedPosition.z) < 1e-4F);
    assert(std::abs(restoredEval.vulnerabilityScore - eval.vulnerabilityScore) < 1e-4F);
    assert(std::abs(restoredEval.threatScore - eval.threatScore) < 1e-4F);
}

void testTacticalBanditPolicy() {
    std::cout << "[TESTE] TacticalBanditPolicy: amostragem softmax, erros intencionais e RL..." << std::endl;
    using namespace nimbo::ai::neural;

    TacticalBanditPolicy policy(4242ULL);
    nimbo::ai::DeterministicRng rng(777ULL);

    // 1. Teste de erro intencional com chance 100%
    BotImperfectionProfile mistakeProfile;
    mistakeProfile.intentionalMistakeChance = 1.0F;

    TacticalPolicyContext ctx;
    ctx.distanceToPlayer = 5.0F;
    ctx.playerVulnerability = 0.9F;

    auto actionMistake = policy.selectAction(ctx, mistakeProfile, rng);
    assert(actionMistake == TacticalActionKind::HesitateMistake);
    assert(policy.totalMistakesMade() == 1);

    // 2. Teste de exploração de vulnerabilidade sob perfil ótimo (temperatura baixa, sem erros)
    BotImperfectionProfile optimalProfile;
    optimalProfile.intentionalMistakeChance = 0.0F;
    optimalProfile.temperature = 0.1F;
    optimalProfile.aggressionBias = 0.5F;

    auto actionOptimal = policy.selectAction(ctx, optimalProfile, rng);
    assert(actionOptimal == TacticalActionKind::ExploitOpening || actionOptimal == TacticalActionKind::AggressivePursue);

    // 3. Teste de auto-preservação sob alta ameaça
    TacticalPolicyContext dangerCtx;
    dangerCtx.distanceToPlayer = 4.0F;
    dangerCtx.playerThreat = 0.95F;
    dangerCtx.botHealthRatio = 0.2F;

    BotImperfectionProfile cautiousProfile;
    cautiousProfile.intentionalMistakeChance = 0.0F;
    cautiousProfile.temperature = 0.1F;
    cautiousProfile.selfPreservationBias = 0.8F;

    auto actionDanger = policy.selectAction(dangerCtx, cautiousProfile, rng);
    assert(actionDanger == TacticalActionKind::EvadeThreat || actionDanger == TacticalActionKind::TakeCoverOrFallBack);

    // 4. Teste de roundtrip de serialização
    std::string serialized = policy.serialize();
    assert(!serialized.empty());
    assert(serialized.find("NIMBO_BANDIT_POLICY v1") != std::string::npos);

    TacticalBanditPolicy loadedPolicy;
    assert(loadedPolicy.deserialize(serialized));
    assert(loadedPolicy.totalDecisions() == policy.totalDecisions());
    assert(loadedPolicy.totalMistakesMade() == policy.totalMistakesMade());
}


} // namespace

int main() {
    std::cout << "=== EXECUTANDO TESTES DE REDE NEURAL E RL CONTEXTUAL BANDIT ===" << std::endl;
    testNeuralNetworkBasicsAndXor();
    testNeuralNetworkSerialization();
    testFeatureNormalizer();
    testReplayBuffer();
    testPlayerTelemetry();
    testPlayerBehaviorModel();
    testTacticalBanditPolicy();
    std::cout << "All AI neural tests passed." << std::endl;
    return 0;
}
