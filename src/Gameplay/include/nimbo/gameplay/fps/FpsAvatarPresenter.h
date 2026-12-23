/**
 * @file
 * @brief Apresentador visual de avatares (jogador local em 3ª pessoa e jogadores remotos em multiplayer).
 */
#pragma once

#include "nimbo/core/Logger.h"
#include "nimbo/physics/Physics.h"
#include "nimbo/renderer/IScene.h"
#include "nimbo/renderer/ISceneNode.h"
#include "nimbo/renderer/ISceneObject.h"
#include "nimbo/renderer/RendererTypes.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace nimbo::gameplay::fps {

/// Estrutura de nós visuais de um avatar de jogador (malha rigada ou protótipo articulado).
struct FpsAvatarVisual {
    renderer::ISceneNode* root{nullptr};
    renderer::ISceneNode* bodyNode{nullptr};
    renderer::ISceneNode* headNode{nullptr};
    renderer::ISceneNode* rightArmNode{nullptr};
    renderer::ISceneNode* weaponHandNode{nullptr};
    renderer::ISceneObject* riggedObject{nullptr};
};

/**
 * @brief Gerencia criação, atualização, animação de morte e limpeza de avatares locais e remotos.
 */
class FpsAvatarPresenter {
public:
    /// Garante criação do avatar local na cena fornecida.
    void ensureLocal(renderer::IScene* scene, const std::string& meshFile, bool visible) {
        if (localAvatar_.root || !scene) return;
        build(localAvatar_, scene, meshFile, "LocalPlayer", "NimboPlayerAvatarBody",
              {0.22F, 0.72F, 0.34F, 1.0F}, visible);
    }

    /// Atualiza posição, orientação, visibilidade e animação de morte do avatar local.
    void updateLocal(renderer::IScene* scene,
                     const std::string& meshFile,
                     const physics::Vector3& pos,
                     float yaw,
                     bool visible,
                     bool dead,
                     float dt,
                     float& deathTimer) {
        ensureLocal(scene, meshFile, visible);
        if (!localAvatar_.root) return;
        if (dead) {
            deathTimer = std::min(1.0F, deathTimer + dt * 2.2F);
            const float fallPitch = -1.52F * deathTimer;
            localAvatar_.root->setPosition(pos.x, pos.y + 0.16F * deathTimer, pos.z);
            localAvatar_.root->setOrientation(fallPitch, yaw, 0.0F);
        } else {
            deathTimer = 0.0F;
            localAvatar_.root->setPosition(pos.x, pos.y, pos.z);
            localAvatar_.root->setOrientation(0.0F, yaw, 0.0F);
        }
        localAvatar_.root->setVisible(visible);
    }

    /// Atualiza visibilidade direta do avatar local (ex.: alternância 1ª/3ª pessoa).
    void setLocalVisible(bool visible) {
        if (localAvatar_.root) localAvatar_.root->setVisible(visible);
    }

    /// Restaura a orientação ereta do avatar local ao iniciar/retomar partida.
    void resetLocalOrientation(float yaw) {
        if (localAvatar_.root) localAvatar_.root->setOrientation(0.0F, yaw, 0.0F);
    }

    /// Cria ou atualiza o avatar visual de um jogador remoto na mesma sessão.
    void upsertRemote(renderer::IScene* scene,
                      const std::string& meshFile,
                      std::uint32_t peerId,
                      const physics::Vector3& pos,
                      float yaw) {
        if (!scene || peerId == 0) return;
        auto it = remoteAvatars_.find(peerId);
        if (it == remoteAvatars_.end()) {
            FpsAvatarVisual visual;
            build(visual, scene, meshFile, "RemotePlayer_" + std::to_string(peerId),
                  "NimboRemoteAvatarBody", {0.18F, 0.62F, 0.95F, 1.0F}, true);
            it = remoteAvatars_.emplace(peerId, visual).first;
            core::logInfo("Avatar remoto criado para PeerId=" + std::to_string(peerId));
        }
        if (it->second.root) {
            it->second.root->setPosition(pos.x, pos.y, pos.z);
            it->second.root->setOrientation(0.0F, yaw, 0.0F);
            it->second.root->setVisible(true);
        }
    }

    /// Remove ou oculta o avatar de um jogador remoto desconectado.
    void removeRemote(std::uint32_t peerId) {
        auto it = remoteAvatars_.find(peerId);
        if (it == remoteAvatars_.end()) return;
        if (it->second.root) it->second.root->setVisible(false);
        remoteAvatars_.erase(it);
    }

    /// Oculta e remove todos os avatares remotos.
    void clearRemotes() {
        for (auto& [_, visual] : remoteAvatars_) {
            if (visual.root) visual.root->setVisible(false);
        }
        remoteAvatars_.clear();
    }

    /// Retorna a posição do jogador mais próximo entre o local e os avatares remotos.
    physics::Vector3 nearestPlayerPosition(const physics::Vector3& origin,
                                           const physics::Vector3& localPos) const noexcept {
        physics::Vector3 bestPos = localPos;
        float bestDistSq = origin.distanceSquared(bestPos);
        for (const auto& [_, avatar] : remoteAvatars_) {
            if (!avatar.root) continue;
            const auto pos = avatar.root->position();
            const float dSq = origin.distanceSquared(pos);
            if (dSq < bestDistSq) {
                bestDistSq = dSq;
                bestPos = pos;
            }
        }
        return bestPos;
    }

private:
    static void build(FpsAvatarVisual& visual,
                      renderer::IScene* scene,
                      const std::string& meshFile,
                      const std::string& prefix,
                      const std::string& bodyMaterial,
                      const renderer::Color& bodyColor,
                      bool initiallyVisible) {
        if (!scene) return;
        auto* rootParent = scene->rootNode();
        if (!rootParent) return;
        visual.root = rootParent->createChildNode(prefix + "_Root");
        if (!visual.root) return;

        if (!meshFile.empty()) {
            try {
                if (auto* meshObj = scene->createMeshObject(prefix + "_Mesh", meshFile)) {
                    visual.root->attachObject(meshObj);
                    visual.riggedObject = meshObj;
                }
            } catch (...) {
                visual.riggedObject = nullptr;
            }
        }

        if (!visual.riggedObject) {
            scene->createMaterial(bodyMaterial, bodyColor);
            scene->createMaterial("NimboPlayerAvatarHead", {0.90F, 0.72F, 0.54F, 1.0F});
            scene->createMaterial("NimboPlayerAvatarLeather", {0.26F, 0.16F, 0.09F, 1.0F});
            scene->createMaterial("NimboPlayerAvatarHair", {0.10F, 0.08F, 0.06F, 1.0F});
            scene->createMaterial("NimboPlayerAvatarEyes", {0.06F, 0.08F, 0.10F, 1.0F});

            auto addPart = [&](const std::string& suffix,
                               const std::string& mat,
                               const renderer::Color& col,
                               float px, float py, float pz,
                               float sx, float sy, float sz) -> renderer::ISceneNode* {
                auto* node = visual.root->createChildNode(prefix + "_" + suffix);
                if (!node) return nullptr;
                if (auto* obj = scene->createCubeMesh(prefix + "_" + suffix + "Mesh", mat, col)) {
                    node->attachObject(obj);
                }
                node->setPosition(px, py, pz);
                node->setScale(sx, sy, sz);
                return node;
            };

            visual.bodyNode = addPart("Torso", bodyMaterial, bodyColor, 0.0F, 1.08F, 0.0F, 0.52F, 0.62F, 0.30F);
            addPart("Belt", "NimboPlayerAvatarLeather", {0.26F, 0.16F, 0.09F, 1.0F}, 0.0F, 0.79F, 0.0F, 0.55F, 0.10F, 0.33F);
            addPart("Backpack", "NimboPlayerAvatarLeather", {0.26F, 0.16F, 0.09F, 1.0F}, 0.0F, 1.12F, -0.22F, 0.36F, 0.44F, 0.16F);
            addPart("Neck", "NimboPlayerAvatarHead", {0.90F, 0.72F, 0.54F, 1.0F}, 0.0F, 1.42F, 0.0F, 0.18F, 0.12F, 0.18F);
            visual.headNode = addPart("Head", "NimboPlayerAvatarHead", {0.90F, 0.72F, 0.54F, 1.0F}, 0.0F, 1.59F, 0.0F, 0.36F, 0.34F, 0.34F);
            addPart("Hair", "NimboPlayerAvatarHair", {0.10F, 0.08F, 0.06F, 1.0F}, 0.0F, 1.72F, -0.02F, 0.39F, 0.16F, 0.38F);
            addPart("EyeL", "NimboPlayerAvatarEyes", {0.06F, 0.08F, 0.10F, 1.0F}, -0.09F, 1.61F, 0.17F, 0.06F, 0.05F, 0.04F);
            addPart("EyeR", "NimboPlayerAvatarEyes", {0.06F, 0.08F, 0.10F, 1.0F}, 0.09F, 1.61F, 0.17F, 0.06F, 0.05F, 0.04F);
            addPart("ShoulderL", bodyMaterial, bodyColor, 0.34F, 1.29F, 0.0F, 0.18F, 0.18F, 0.22F);
            addPart("ArmL", bodyMaterial, bodyColor, 0.36F, 1.02F, 0.0F, 0.15F, 0.44F, 0.16F);
            addPart("HandL", "NimboPlayerAvatarHead", {0.90F, 0.72F, 0.54F, 1.0F}, 0.36F, 0.77F, 0.02F, 0.13F, 0.13F, 0.13F);
            addPart("ShoulderR", bodyMaterial, bodyColor, -0.34F, 1.29F, 0.0F, 0.18F, 0.18F, 0.22F);
            addPart("LegL", "NimboPlayerAvatarLeather", {0.26F, 0.16F, 0.09F, 1.0F}, 0.14F, 0.45F, 0.0F, 0.19F, 0.62F, 0.20F);
            addPart("LegR", "NimboPlayerAvatarLeather", {0.26F, 0.16F, 0.09F, 1.0F}, -0.14F, 0.45F, 0.0F, 0.19F, 0.62F, 0.20F);
            addPart("BootL", "NimboPlayerAvatarHair", {0.10F, 0.08F, 0.06F, 1.0F}, 0.14F, 0.09F, 0.04F, 0.20F, 0.18F, 0.29F);
            addPart("BootR", "NimboPlayerAvatarHair", {0.10F, 0.08F, 0.06F, 1.0F}, -0.14F, 0.09F, 0.04F, 0.20F, 0.18F, 0.29F);
        }

        // Braço direito + mão + galho místico preso na mão direita real (-X em avatar olhando para +Z).
        visual.rightArmNode = visual.root->createChildNode(prefix + "_RightArm");
        if (visual.rightArmNode) {
            visual.rightArmNode->setPosition(-0.36F, 1.12F, 0.16F);
            if (!visual.riggedObject) {
                if (auto* armMeshNode = visual.rightArmNode->createChildNode(prefix + "_ArmRMeshNode")) {
                    if (auto* armObj = scene->createCubeMesh(prefix + "_ArmMesh", bodyMaterial, bodyColor)) {
                        armMeshNode->attachObject(armObj);
                    }
                    armMeshNode->setScale(0.15F, 0.16F, 0.44F);
                }
                if (auto* handNode = visual.rightArmNode->createChildNode(prefix + "_HandR")) {
                    if (auto* handObj = scene->createCubeMesh(prefix + "_HandRMesh", "NimboPlayerAvatarHead", {0.90F, 0.72F, 0.54F, 1.0F})) {
                        handNode->attachObject(handObj);
                    }
                    handNode->setPosition(0.0F, -0.01F, 0.26F);
                    handNode->setScale(0.13F, 0.13F, 0.13F);
                }
            }
            visual.weaponHandNode = visual.rightArmNode->createChildNode(prefix + "_WeaponInHand");
            if (visual.weaponHandNode) {
                scene->createMaterial("NimboBranchBarkMaterial", {0.36F, 0.22F, 0.11F, 1.0F});
                scene->createMaterial("NimboBranchMagicTipMaterial", {0.25F, 0.92F, 1.00F, 1.0F}, true);
                if (auto* shaftNode = visual.weaponHandNode->createChildNode(prefix + "_BranchShaft")) {
                    if (auto* weaponObj = scene->createCubeMesh(prefix + "_WeaponMesh", "NimboBranchBarkMaterial", {0.36F, 0.22F, 0.11F, 1.0F})) {
                        shaftNode->attachObject(weaponObj);
                    }
                    shaftNode->setPosition(0.0F, 0.02F, 0.50F);
                    shaftNode->setScale(0.08F, 0.08F, 0.62F);
                }
                if (auto* tipNode = visual.weaponHandNode->createChildNode(prefix + "_BranchTip")) {
                    if (auto* accentObj = scene->createSphereMesh(prefix + "_WeaponAccentMesh", "NimboBranchMagicTipMaterial", {0.25F, 0.92F, 1.00F, 1.0F}, 0.07F, 8, 10)) {
                        tipNode->attachObject(accentObj);
                    }
                    tipNode->setPosition(0.0F, 0.04F, 0.84F);
                }
            }
        }
        visual.root->setVisible(initiallyVisible);
    }

    FpsAvatarVisual localAvatar_{};
    std::unordered_map<std::uint32_t, FpsAvatarVisual> remoteAvatars_{};
};

} // namespace nimbo::gameplay::fps
