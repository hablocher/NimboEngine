/**
 * @file
 * @brief Apresentador e animador de tochas dinâmicas carregadas do mapa (.map):
 * chama externa, núcleo interno, fagulhas ascendentes e oscilação da luz pontual.
 */
#pragma once

#include "nimbo/renderer/IScene.h"
#include "nimbo/renderer/RendererTypes.h"
#include "nimbo/world/MapSceneBuilder.h"

#include <cmath>
#include <vector>

namespace nimbo::gameplay::fps {

/// Gerencia e anima as instâncias de tochas dinâmicas da cena.
class FpsTorchPresenter {
public:
    /// Armazena as tochas construídas pelo `MapSceneBuilder`.
    void setTorches(std::vector<world::BuiltTorchInstance> torches) {
        torches_ = std::move(torches);
    }

    /// Tempo acumulado de oscilação (reaproveitado em pulsos de aura).
    float timer() const noexcept { return flickerTimer_; }

    /// Atualiza posição, escala e cor das chamas, fagulhas e luzes pontuais.
    void update(renderer::IScene* scene, float dt) {
        flickerTimer_ += (dt > 0.0F ? dt : 0.016F);
        if (!scene || torches_.empty()) return;

        for (std::size_t i = 0; i < torches_.size(); ++i) {
            const auto& torch = torches_[i];
            const float phase = static_cast<float>(i) * 1.93F;
            const float wave1 = std::sin(flickerTimer_ * 13.5F + phase);
            const float wave2 = std::cos(flickerTimer_ * 23.0F + phase * 1.7F);
            const float wave3 = std::sin(flickerTimer_ * 31.0F + phase * 0.6F);

            const float intensity = 0.92F + 0.22F * (0.5F * wave1 + 0.3F * wave2 + 0.2F * wave3);
            const float warmShift = 0.08F * wave2;
            const renderer::Color dynamicLightColor{
                torch.baseColor.r * intensity,
                torch.baseColor.g * (intensity + warmShift),
                torch.baseColor.b * (intensity - warmShift * 0.5F),
                1.0F
            };
            scene->lighting().setPointLightColor(torch.name, dynamicLightColor, dynamicLightColor * 0.25F);

            const float lightSwayX = wave1 * 0.14F + wave3 * 0.05F;
            const float lightSwayY = 0.48F + std::abs(wave2) * 0.16F;
            const float lightSwayZ = wave2 * 0.14F - wave1 * 0.05F;
            scene->lighting().setPointLightPosition(
                torch.name,
                {torch.position.x + lightSwayX, torch.position.y + lightSwayY, torch.position.z + lightSwayZ});

            if (torch.outerFlameNode) {
                const float sx = 0.36F + wave2 * 0.07F;
                const float sy = 0.68F + wave1 * 0.18F + std::abs(wave3) * 0.10F;
                const float sz = 0.36F - wave2 * 0.06F;
                torch.outerFlameNode->setScale(sx, sy, sz);
                torch.outerFlameNode->setPosition(
                    torch.position.x + wave1 * 0.04F,
                    torch.position.y + 0.14F + sy * 0.45F,
                    torch.position.z + wave2 * 0.04F);
                torch.outerFlameNode->setOrientation(wave2 * 0.15F, flickerTimer_ * 3.5F + phase, wave1 * 0.15F);
            }
            if (torch.innerCoreNode) {
                const float cx = 0.21F + wave3 * 0.04F;
                const float cy = 0.48F + wave2 * 0.14F;
                torch.innerCoreNode->setScale(cx, cy, cx);
                torch.innerCoreNode->setPosition(
                    torch.position.x - wave2 * 0.025F,
                    torch.position.y + 0.12F + cy * 0.42F,
                    torch.position.z + wave1 * 0.025F);
                torch.innerCoreNode->setOrientation(-wave1 * 0.12F, -flickerTimer_ * 5.0F + phase, wave2 * 0.12F);
            }
            if (torch.emberNode1) {
                const float cycle1 = std::fmod(flickerTimer_ * 1.8F + phase, 1.0F);
                const float eScale1 = (1.0F - cycle1) * 0.16F;
                torch.emberNode1->setPosition(
                    torch.position.x + std::sin(cycle1 * 8.0F + phase) * 0.14F,
                    torch.position.y + 0.40F + cycle1 * 1.15F,
                    torch.position.z + std::cos(cycle1 * 8.0F + phase) * 0.14F);
                torch.emberNode1->setScale(eScale1, eScale1 * 1.4F, eScale1);
            }
            if (torch.emberNode2) {
                const float cycle2 = std::fmod(flickerTimer_ * 2.3F + phase + 0.5F, 1.0F);
                const float eScale2 = (1.0F - cycle2) * 0.13F;
                torch.emberNode2->setPosition(
                    torch.position.x + std::cos(cycle2 * 9.0F + phase) * 0.16F,
                    torch.position.y + 0.45F + cycle2 * 1.30F,
                    torch.position.z - std::sin(cycle2 * 9.0F + phase) * 0.16F);
                torch.emberNode2->setScale(eScale2, eScale2 * 1.4F, eScale2);
            }
        }
    }

private:
    std::vector<world::BuiltTorchInstance> torches_{};
    float flickerTimer_{0.0F};
};

} // namespace nimbo::gameplay::fps
