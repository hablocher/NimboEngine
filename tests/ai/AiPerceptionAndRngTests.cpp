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
void testDeterministicRng() {
    std::cout << "[TESTE] DeterministicRng: reprodutibilidade identica com a mesma semente..." << std::endl;
    nimbo::ai::DeterministicRng rngA(42ULL);
    nimbo::ai::DeterministicRng rngB(42ULL);

    for (int i = 0; i < 100; ++i) {
        const float a = rngA.nextFloat();
        const float b = rngB.nextFloat();
        assert(std::abs(a - b) < 0.000001F);
    }

    for (int i = 0; i < 50; ++i) {
        const int valA = rngA.nextInt(-10, 25);
        const int valB = rngB.nextInt(-10, 25);
        assert(valA == valB);
        assert(valA >= -10 && valA <= 25);
    }
}

void testVisionCone() {
    std::cout << "[TESTE] VisionCone: deteccao frontal, angular, alcance e oclusao..." << std::endl;
    nimbo::ai::VisionCone cone;
    cone.origin = {0.0F, 1.0F, 0.0F};
    cone.forward = {0.0F, 0.0F, 1.0F}; // Olhando para +Z
    cone.horizontalFovDegrees = 90.0F;
    cone.maxDistance = 20.0F;

    // Alvo diretamente à frente dentro do alcance
    const nimbo::physics::Vector3 frontTarget{0.0F, 1.0F, 10.0F};
    assert(cone.canSee(frontTarget));

    // Alvo diretamente atrás
    const nimbo::physics::Vector3 backTarget{0.0F, 1.0F, -5.0F};
    assert(!cone.canSee(backTarget));

    // Alvo além da distância máxima
    const nimbo::physics::Vector3 farTarget{0.0F, 1.0F, 25.0F};
    assert(!cone.canSee(farTarget));

    // Alvo na lateral fora do cone de 90 graus (ex: 60 graus para o lado)
    const nimbo::physics::Vector3 sideTarget{15.0F, 1.0F, 2.0F};
    assert(!cone.canSee(sideTarget));

    // Alvo dentro do cone mas com oclusao na linha de visada
    auto occlusionChecker = [](const nimbo::physics::Vector3&, const nimbo::physics::Vector3&) {
        return false; // Parede bloqueando
    };
    assert(!cone.canSee(frontTarget, occlusionChecker));
}

void testHearingAndBlackboard() {
    std::cout << "[TESTE] HearingSensor e TacticalBlackboard: propagacao de som e alerta..." << std::endl;
    nimbo::ai::HearingSensor ear;
    ear.origin = {0.0F, 0.0F, 0.0F};
    ear.hearingRadius = 15.0F;
    ear.sensitivity = 1.0F;

    // Ruído próximo de passos
    const nimbo::physics::Vector3 stepPos{5.0F, 0.0F, 5.0F};
    assert(ear.canHear(stepPos, 8.0F));

    // Ruído fraco distante
    const nimbo::physics::Vector3 farNoise{30.0F, 0.0F, 0.0F};
    assert(!ear.canHear(farNoise, 10.0F));

    // Ruído forte de disparo de arma a 30m
    assert(ear.canHear(farNoise, 35.0F));

    // Blackboard
    nimbo::ai::TacticalBlackboard bb;
    assert(bb.alertLevel == nimbo::ai::AlertLevel::Calm);

    // Registra som distante mas audível
    bb.registerSound(stepPos, 8.0F, "passos_jogador");
    assert(bb.alertLevel == nimbo::ai::AlertLevel::Suspicious);
    assert(bb.targetMemory.suspicionTimer > 0.0F);

    // Contato visual direto eleva para Engaged
    bb.updateVisualContact(true, {0.0F, 0.0F, 10.0F}, 0.1F);
    assert(bb.alertLevel == nimbo::ai::AlertLevel::Engaged);
    assert(bb.targetMemory.visibleNow);
}


} // namespace

int main() {
    std::cout << "=== EXECUTANDO TESTES DE PERCEPCAO E RNG DE IA ===" << std::endl;
    testDeterministicRng();
    testVisionCone();
    testHearingAndBlackboard();
    std::cout << "All AI perception and RNG tests passed." << std::endl;
    return 0;
}
