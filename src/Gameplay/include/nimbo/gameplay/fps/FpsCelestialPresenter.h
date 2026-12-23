/**
 * @file
 * @brief Apresentador dos astros celestes (sol e lua) sincronizados com o ciclo dia/noite.
 */
#pragma once

#include "nimbo/gameplay/DayNightCycle.h"
#include "nimbo/renderer/IScene.h"
#include "nimbo/renderer/ISceneNode.h"
#include "nimbo/renderer/ISceneObject.h"
#include "nimbo/renderer/RendererTypes.h"

namespace nimbo::gameplay::fps {

/// Gerencia a criação, escala, rotação e visibilidade das esferas do sol e da lua na cena.
class FpsCelestialPresenter {
public:
    /// Inicializa os nós do sol e da lua a partir do estado atual do ciclo dia/noite.
    void initialize(renderer::IScene& scene, const EnvironmentLightingState& initialState) {
        if (!scene.rootNode()) return;
        sunNode_ = scene.rootNode()->createChildNode("CelestialSunNode");
        sunMesh_ = scene.createSphereMesh("CelestialSunMesh", "NimboSunMaterial",
                                          renderer::Color{1.0F, 0.96F, 0.85F, 1.0F}, 1.0F, 36, 36);
        if (sunNode_ && sunMesh_) {
            sunNode_->attachObject(sunMesh_);
            sunNode_->setScale(5.4F, 5.4F, 5.4F);
            sunNode_->setVisible(false);
        }

        moonNode_ = scene.rootNode()->createChildNode("CelestialMoonNode");
        moonMesh_ = scene.createSphereMesh("CelestialMoonMesh", "NimboMoonMaterial",
                                           renderer::Color{0.95F, 0.97F, 1.0F, 1.0F}, 1.0F, 36, 36);
        if (moonNode_ && moonMesh_) {
            moonNode_->attachObject(moonMesh_);
            moonNode_->setScale(4.6F, 4.6F, 4.6F);
            moonNode_->setVisible(false);
        }
        update(initialState, 0.0F);
    }

    /// Atualiza posição, escala e visibilidade do sol e da lua conforme o ciclo dia/noite.
    void update(const EnvironmentLightingState& env, float idleTimer) {
        if (sunNode_) {
            if (env.sunVisibility > 0.005F) {
                sunNode_->setPosition(env.sunPosition.x, env.sunPosition.y, env.sunPosition.z);
                const float sScale = 5.4F * (0.75F + 0.25F * env.sunVisibility);
                sunNode_->setScale(sScale, sScale, sScale);
                sunNode_->setOrientation(0.18F, idleTimer * 0.08F, 0.0F);
                sunNode_->setVisible(true);
            } else {
                sunNode_->setVisible(false);
            }
        }
        if (moonNode_) {
            if (env.moonVisibility > 0.005F) {
                moonNode_->setPosition(env.moonPosition.x, env.moonPosition.y, env.moonPosition.z);
                const float mScale = 4.6F * (0.75F + 0.25F * env.moonVisibility);
                moonNode_->setScale(mScale, mScale, mScale);
                moonNode_->setOrientation(0.12F, idleTimer * 0.04F, 0.0F);
                moonNode_->setVisible(true);
            } else {
                moonNode_->setVisible(false);
            }
        }
    }

private:
    renderer::ISceneNode* sunNode_{nullptr};
    renderer::ISceneObject* sunMesh_{nullptr};
    renderer::ISceneNode* moonNode_{nullptr};
    renderer::ISceneObject* moonMesh_{nullptr};
};

} // namespace nimbo::gameplay::fps
