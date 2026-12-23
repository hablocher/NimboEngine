/**
 * @file
 * @brief Apresentador de elementos visuais acoplados à câmera do jogador FPS:
 * bordas de flash de dano (4 lados) e barra 3D de estamina na base da tela.
 */
#pragma once

#include "nimbo/renderer/IScene.h"
#include "nimbo/renderer/ISceneNode.h"
#include "nimbo/renderer/ISceneObject.h"

#include <algorithm>

namespace nimbo::gameplay::fps {

/// Gerencia a criação e atualização das bordas de dano e barra de estamina acopladas à câmera.
class FpsPlayerOverlayPresenter {
public:
    /// Cria os nós de borda de dano e a barra de estamina como filhos da câmera.
    void initialize(renderer::IScene& scene, renderer::ISceneNode* cameraNode) {
        if (!cameraNode) return;
        initDamageBorders(scene, cameraNode);
        initStaminaBar(scene, cameraNode);
    }

    /// Oculta imediatamente as 4 bordas de dano.
    void hideDamageBorders() {
        damageBordersActive_ = false;
        if (damageBorderTopNode_) damageBorderTopNode_->setVisible(false);
        if (damageBorderBottomNode_) damageBorderBottomNode_->setVisible(false);
        if (damageBorderLeftNode_) damageBorderLeftNode_->setVisible(false);
        if (damageBorderRightNode_) damageBorderRightNode_->setVisible(false);
    }

    /// Atualiza o pulso visual das 4 bordas vermelhas quando o jogador recebe dano.
    void updateDamageFlash(float& damageFlashTimer, float damageFlashIntensity, float dt) {
        if (damageFlashTimer > 0.0F) {
            damageFlashTimer = std::max(0.0F, damageFlashTimer - dt);
            const float alpha = damageFlashTimer / 0.55F;
            const float thickness = 0.035F * alpha * damageFlashIntensity;
            if (damageBorderTopNode_) {
                damageBorderTopNode_->setScale(0.72F, thickness, 0.01F);
                damageBorderTopNode_->setVisible(true);
            }
            if (damageBorderBottomNode_) {
                damageBorderBottomNode_->setScale(0.72F, thickness, 0.01F);
                damageBorderBottomNode_->setVisible(true);
            }
            if (damageBorderLeftNode_) {
                damageBorderLeftNode_->setScale(thickness, 0.48F, 0.01F);
                damageBorderLeftNode_->setVisible(true);
            }
            if (damageBorderRightNode_) {
                damageBorderRightNode_->setScale(thickness, 0.48F, 0.01F);
                damageBorderRightNode_->setVisible(true);
            }
            damageBordersActive_ = true;
        } else if (damageBordersActive_) {
            hideDamageBorders();
        }
    }

    /// Atualiza largura, visibilidade e material da barra 3D de estamina.
    void updateStaminaBar(bool playing, float stamina, float maxStamina, bool exhausted) {
        if (!staminaBarBgNode_ || !staminaBarFillNode_) return;
        if (!playing) {
            staminaBarBgNode_->setVisible(false);
            staminaBarFillNode_->setVisible(false);
            return;
        }

        const float safeMax = (maxStamina > 0.001F) ? maxStamina : 100.0F;
        const float stamRatio = std::clamp(stamina / safeMax, 0.0F, 1.0F);
        constexpr float kMaxBarWidth = 0.236F;
        const float fillWidth = std::max(0.002F, kMaxBarWidth * stamRatio);
        const float leftAlignOffset = -0.5F * (kMaxBarWidth - fillWidth);

        staminaBarBgNode_->setVisible(true);
        staminaBarFillNode_->setPosition(leftAlignOffset, -0.185F, -0.318F);
        staminaBarFillNode_->setScale(fillWidth, 0.0065F, 0.002F);
        staminaBarFillNode_->setVisible(stamRatio > 0.005F);

        if (staminaBarFillMesh_) {
            if (exhausted) {
                staminaBarFillMesh_->setMaterialName("NimboStaminaBarExhaustedMaterial");
            } else if (stamRatio < 0.35F) {
                staminaBarFillMesh_->setMaterialName("NimboStaminaBarWarnMaterial");
            } else {
                staminaBarFillMesh_->setMaterialName("NimboStaminaBarFillMaterial");
            }
        }
    }

private:
    void initDamageBorders(renderer::IScene& scene, renderer::ISceneNode* cameraNode) {
        damageBorderTopNode_ = cameraNode->createChildNode("DamageBorderTopNode");
        damageBorderTopMesh_ = scene.createCubeMesh("DamageBorderTopMesh", "NimboDamageBorderMaterial", {1.0F, 0.08F, 0.08F, 1.0F});
        if (damageBorderTopNode_ && damageBorderTopMesh_) {
            damageBorderTopNode_->attachObject(damageBorderTopMesh_);
            damageBorderTopNode_->setPosition(0.0F, 0.22F, -0.32F);
            damageBorderTopNode_->setScale(0.72F, 0.035F, 0.01F);
            damageBorderTopNode_->setVisible(false);
        }

        damageBorderBottomNode_ = cameraNode->createChildNode("DamageBorderBottomNode");
        damageBorderBottomMesh_ = scene.createCubeMesh("DamageBorderBottomMesh", "NimboDamageBorderMaterial", {1.0F, 0.08F, 0.08F, 1.0F});
        if (damageBorderBottomNode_ && damageBorderBottomMesh_) {
            damageBorderBottomNode_->attachObject(damageBorderBottomMesh_);
            damageBorderBottomNode_->setPosition(0.0F, -0.22F, -0.32F);
            damageBorderBottomNode_->setScale(0.72F, 0.035F, 0.01F);
            damageBorderBottomNode_->setVisible(false);
        }

        damageBorderLeftNode_ = cameraNode->createChildNode("DamageBorderLeftNode");
        damageBorderLeftMesh_ = scene.createCubeMesh("DamageBorderLeftMesh", "NimboDamageBorderMaterial", {1.0F, 0.08F, 0.08F, 1.0F});
        if (damageBorderLeftNode_ && damageBorderLeftMesh_) {
            damageBorderLeftNode_->attachObject(damageBorderLeftMesh_);
            damageBorderLeftNode_->setPosition(-0.30F, 0.0F, -0.32F);
            damageBorderLeftNode_->setScale(0.035F, 0.48F, 0.01F);
            damageBorderLeftNode_->setVisible(false);
        }

        damageBorderRightNode_ = cameraNode->createChildNode("DamageBorderRightNode");
        damageBorderRightMesh_ = scene.createCubeMesh("DamageBorderRightMesh", "NimboDamageBorderMaterial", {1.0F, 0.08F, 0.08F, 1.0F});
        if (damageBorderRightNode_ && damageBorderRightMesh_) {
            damageBorderRightNode_->attachObject(damageBorderRightMesh_);
            damageBorderRightNode_->setPosition(0.30F, 0.0F, -0.32F);
            damageBorderRightNode_->setScale(0.035F, 0.48F, 0.01F);
            damageBorderRightNode_->setVisible(false);
        }
    }

    void initStaminaBar(renderer::IScene& scene, renderer::ISceneNode* cameraNode) {
        staminaBarBgNode_ = cameraNode->createChildNode("HudStaminaBarBgNode");
        staminaBarBgMesh_ = scene.createCubeMesh("HudStaminaBarBgMesh", "NimboStaminaBarBgMaterial", {0.10F, 0.12F, 0.16F, 1.0F});
        if (staminaBarBgNode_ && staminaBarBgMesh_) {
            staminaBarBgMesh_->setCastShadows(false);
            staminaBarBgNode_->attachObject(staminaBarBgMesh_);
            staminaBarBgNode_->setPosition(0.0F, -0.185F, -0.32F);
            staminaBarBgNode_->setScale(0.24F, 0.009F, 0.002F);
            staminaBarBgNode_->setVisible(false);
        }

        staminaBarFillNode_ = cameraNode->createChildNode("HudStaminaBarFillNode");
        staminaBarFillMesh_ = scene.createCubeMesh("HudStaminaBarFillMesh", "NimboStaminaBarFillMaterial", {0.12F, 0.92F, 0.38F, 1.0F});
        if (staminaBarFillNode_ && staminaBarFillMesh_) {
            staminaBarFillMesh_->setCastShadows(false);
            staminaBarFillNode_->attachObject(staminaBarFillMesh_);
            staminaBarFillNode_->setPosition(0.0F, -0.185F, -0.318F);
            staminaBarFillNode_->setScale(0.236F, 0.0065F, 0.002F);
            staminaBarFillNode_->setVisible(false);
        }
    }

    bool damageBordersActive_{false};
    renderer::ISceneNode* damageBorderTopNode_{nullptr};
    renderer::ISceneNode* damageBorderBottomNode_{nullptr};
    renderer::ISceneNode* damageBorderLeftNode_{nullptr};
    renderer::ISceneNode* damageBorderRightNode_{nullptr};
    renderer::ISceneObject* damageBorderTopMesh_{nullptr};
    renderer::ISceneObject* damageBorderBottomMesh_{nullptr};
    renderer::ISceneObject* damageBorderLeftMesh_{nullptr};
    renderer::ISceneObject* damageBorderRightMesh_{nullptr};
    renderer::ISceneNode* staminaBarBgNode_{nullptr};
    renderer::ISceneNode* staminaBarFillNode_{nullptr};
    renderer::ISceneObject* staminaBarBgMesh_{nullptr};
    renderer::ISceneObject* staminaBarFillMesh_{nullptr};
};

} // namespace nimbo::gameplay::fps
