/** @file
 * @brief Apresentação visual de arma, recuo e teletransporte. */
#include "nimbo/gameplay/fps/FpsWeaponPresenter.h"

namespace nimbo::gameplay::fps {

FpsWeaponPresenter::FpsWeaponPresenter() = default;

FpsWeaponPresenter::~FpsWeaponPresenter() = default;

void FpsWeaponPresenter::init(
    renderer::IScene& scene,
    renderer::ISceneNode& cameraNode,
    const FpsWeaponConfig& config) {
    config_ = config;
    auto* root = scene.rootNode();

    // 1. Arma 1: Galho de Árvore Místico (tronco + bifurcação + cristal emissivo na ponta)
    scene.createMaterial("NimboBranchBarkMaterial", {0.36F, 0.22F, 0.11F, 1.0F});
    scene.createMaterial("NimboBranchLeafMaterial", {0.18F, 0.65F, 0.26F, 1.0F});
    scene.createMaterial("NimboBranchMagicTipMaterial", {0.25F, 0.92F, 1.00F, 1.0F}, true);

    hitscanWeaponNode_ = cameraNode.createChildNode("WeaponPresenter_HitscanNode");
    hitscanWeaponNode_->setPosition(config_.basePosition);
    if (auto* shaftNode = hitscanWeaponNode_->createChildNode("WeaponPresenter_BranchShaft")) {
        auto* shaftMesh = scene.createCubeMesh("WeaponPresenter_BranchShaftMesh", "NimboBranchBarkMaterial", {0.36F, 0.22F, 0.11F, 1.0F});
        shaftNode->attachObject(shaftMesh);
        shaftNode->setPosition(0.0F, 0.0F, 0.0F);
        shaftNode->setScale(0.08F, 0.08F, 0.88F);
        shaftNode->setOrientation(0.05F, 0.02F, 0.12F);
    }
    if (auto* twigNode = hitscanWeaponNode_->createChildNode("WeaponPresenter_BranchTwig")) {
        auto* twigMesh = scene.createCubeMesh("WeaponPresenter_BranchTwigMesh", "NimboBranchBarkMaterial", {0.36F, 0.22F, 0.11F, 1.0F});
        twigNode->attachObject(twigMesh);
        twigNode->setPosition(-0.07F, 0.09F, -0.18F);
        twigNode->setScale(0.045F, 0.045F, 0.34F);
        twigNode->setOrientation(0.35F, 0.32F, 0.0F);
    }
    if (auto* leafNode = hitscanWeaponNode_->createChildNode("WeaponPresenter_BranchLeaf")) {
        auto* leafMesh = scene.createCubeMesh("WeaponPresenter_BranchLeafMesh", "NimboBranchLeafMaterial", {0.18F, 0.65F, 0.26F, 1.0F});
        leafNode->attachObject(leafMesh);
        leafNode->setPosition(-0.085F, 0.115F, -0.22F);
        leafNode->setScale(0.065F, 0.022F, 0.11F);
        leafNode->setOrientation(0.25F, 0.40F, 0.15F);
    }
    if (auto* tipNode = hitscanWeaponNode_->createChildNode("WeaponPresenter_BranchMagicTip")) {
        auto* tipMesh = scene.createSphereMesh("WeaponPresenter_BranchMagicTipMesh", "NimboBranchMagicTipMaterial", {0.25F, 0.92F, 1.00F, 1.0F}, 0.08F, 10, 12);
        tipNode->attachObject(tipMesh);
        tipNode->setPosition(0.01F, 0.02F, -0.44F);
    }

    // 2. Arma 2: Estilingue Estilizado (cabo + forquilha em Y + elásticos + pedra)
    scene.createMaterial("NimboSlingshotWoodMaterial", {0.48F, 0.28F, 0.14F, 1.0F});
    scene.createMaterial("NimboSlingshotBandMaterial", {0.72F, 0.16F, 0.16F, 1.0F});
    scene.createMaterial("NimboSlingshotStoneMaterial", {0.58F, 0.56F, 0.52F, 1.0F});

    projectileWeaponNode_ = cameraNode.createChildNode("WeaponPresenter_ProjectileNode");
    projectileWeaponNode_->setPosition(config_.basePosition);
    if (auto* handleNode = projectileWeaponNode_->createChildNode("WeaponPresenter_SlingHandle")) {
        auto* handleMesh = scene.createCubeMesh("WeaponPresenter_SlingHandleMesh", "NimboSlingshotWoodMaterial", {0.48F, 0.28F, 0.14F, 1.0F});
        handleNode->attachObject(handleMesh);
        handleNode->setPosition(0.0F, -0.10F, 0.08F);
        handleNode->setScale(0.07F, 0.24F, 0.07F);
    }
    if (auto* forkL = projectileWeaponNode_->createChildNode("WeaponPresenter_SlingForkL")) {
        auto* forkMesh = scene.createCubeMesh("WeaponPresenter_SlingForkLMesh", "NimboSlingshotWoodMaterial", {0.48F, 0.28F, 0.14F, 1.0F});
        forkL->attachObject(forkMesh);
        forkL->setPosition(-0.09F, 0.08F, 0.08F);
        forkL->setScale(0.055F, 0.24F, 0.055F);
        forkL->setOrientation(0.0F, 0.0F, 0.42F);
    }
    if (auto* forkR = projectileWeaponNode_->createChildNode("WeaponPresenter_SlingForkR")) {
        auto* forkMesh = scene.createCubeMesh("WeaponPresenter_SlingForkRMesh", "NimboSlingshotWoodMaterial", {0.48F, 0.28F, 0.14F, 1.0F});
        forkR->attachObject(forkMesh);
        forkR->setPosition(0.09F, 0.08F, 0.08F);
        forkR->setScale(0.055F, 0.24F, 0.055F);
        forkR->setOrientation(0.0F, 0.0F, -0.42F);
    }
    if (auto* bandL = projectileWeaponNode_->createChildNode("WeaponPresenter_SlingBandL")) {
        auto* bandMesh = scene.createCubeMesh("WeaponPresenter_SlingBandLMesh", "NimboSlingshotBandMaterial", {0.72F, 0.16F, 0.16F, 1.0F});
        bandL->attachObject(bandMesh);
        bandL->setPosition(-0.08F, 0.16F, 0.17F);
        bandL->setScale(0.02F, 0.025F, 0.20F);
        bandL->setOrientation(0.0F, -0.35F, 0.0F);
    }
    if (auto* bandR = projectileWeaponNode_->createChildNode("WeaponPresenter_SlingBandR")) {
        auto* bandMesh = scene.createCubeMesh("WeaponPresenter_SlingBandRMesh", "NimboSlingshotBandMaterial", {0.72F, 0.16F, 0.16F, 1.0F});
        bandR->attachObject(bandMesh);
        bandR->setPosition(0.08F, 0.16F, 0.17F);
        bandR->setScale(0.02F, 0.025F, 0.20F);
        bandR->setOrientation(0.0F, 0.35F, 0.0F);
    }
    if (auto* stoneNode = projectileWeaponNode_->createChildNode("WeaponPresenter_SlingStone")) {
        auto* stoneMesh = scene.createSphereMesh("WeaponPresenter_SlingStoneMesh", "NimboSlingshotStoneMaterial", {0.58F, 0.56F, 0.52F, 1.0F}, 0.055F, 8, 10);
        stoneNode->attachObject(stoneMesh);
        stoneNode->setPosition(0.0F, 0.16F, 0.24F);
    }
    projectileWeaponNode_->setVisible(false);

    // 3. Clarão de disparo (Muzzle Flash)
    shotFlashNode_ = cameraNode.createChildNode("WeaponPresenter_ShotFlashNode");
    auto* shotFlashMesh = scene.createCubeMesh(
        "WeaponPresenter_ShotFlashMesh",
        config_.shotFlashMaterial,
        config_.shotFlashColor);
    shotFlashNode_->attachObject(shotFlashMesh);
    shotFlashNode_->setPosition(config_.basePosition.x, config_.basePosition.y, config_.basePosition.z - 0.33F);
    shotFlashNode_->setScale(0.22F, 0.22F, 0.32F);
    shotFlashNode_->setVisible(false);

    // 4. Traçadores de Hitscan e Teleporte no nó raiz do mundo
    if (root) {
        hitscanTracerNode_ = root->createChildNode("WeaponPresenter_HitscanTracerNode");
        auto* hitscanTracerMesh = scene.createCubeMesh(
            "WeaponPresenter_HitscanTracerMesh",
            config_.hitscanTracerMaterial,
            config_.hitscanTracerColor);
        hitscanTracerNode_->attachObject(hitscanTracerMesh);
        hitscanTracerNode_->setVisible(false);

        teleportTracerNode_ = root->createChildNode("WeaponPresenter_TeleportTracerNode");
        auto* teleTracerMesh = scene.createCubeMesh(
            "WeaponPresenter_TeleportTracerMesh",
            config_.teleportTracerMaterial,
            config_.teleportTracerColor);
        teleportTracerNode_->attachObject(teleTracerMesh);
        teleportTracerNode_->setVisible(false);

        // Partículas em espiral para a magia do galho (Arma 1)
        spiralParticles_.clear();
        for (int i = 0; i < 10; ++i) {
            SpiralParticle sp;
            sp.node = root->createChildNode("WeaponPresenter_Spiral_" + std::to_string(i));
            if (sp.node) {
                auto* mesh = scene.createSphereMesh(
                    "WeaponPresenter_SpiralMesh_" + std::to_string(i),
                    "NimboBranchMagicTipMaterial",
                    {0.25F, 0.92F, 1.00F, 1.0F},
                    0.06F, 6, 8);
                sp.node->attachObject(mesh);
                sp.node->setVisible(false);
            }
            sp.angleOffset = static_cast<float>(i) * 1.15F;
            sp.tOffset = static_cast<float>(i) * 0.085F;
            spiralParticles_.push_back(sp);
        }
    }
}

void FpsWeaponPresenter::setVisible(bool visible) {
    visible_ = visible;
    if (!visible_) {
        if (hitscanWeaponNode_) hitscanWeaponNode_->setVisible(false);
        if (projectileWeaponNode_) projectileWeaponNode_->setVisible(false);
        if (shotFlashNode_) shotFlashNode_->setVisible(false);
    }
}

void FpsWeaponPresenter::update(
    float dt,
    const physics::Vector3& playerPosition,
    bool grounded,
    WeaponKind activeWeapon) {
    // Atualiza efeitos de mundo mesmo quando o viewmodel de 1ª pessoa está oculto (3ª pessoa/multiplayer).
    shotFlash_.update(dt, shotFlashNode_);
    hitscanTracer_.update(dt, hitscanTracerNode_);
    teleportTracer_.update(dt, teleportTracerNode_);

    if (spiralTimer_ > 0.0F) {
        spiralTimer_ = std::max(0.0F, spiralTimer_ - dt);
        const float progress = 1.0F - (spiralTimer_ / std::max(spiralDuration_, 0.001F));
        const physics::Vector3 delta = spiralEnd_ - spiralStart_;
        const float len = delta.length();
        const physics::Vector3 dir = (len > 0.01F) ? (delta * (1.0F / len)) : physics::Vector3{0.0F, 0.0F, 1.0F};
        physics::Vector3 right{-dir.z, 0.0F, dir.x};
        const float rLen = right.length();
        right = (rLen > 0.01F) ? (right * (1.0F / rLen)) : physics::Vector3{1.0F, 0.0F, 0.0F};
        const physics::Vector3 up{
            dir.y * right.z - dir.z * right.y,
            dir.z * right.x - dir.x * right.z,
            dir.x * right.y - dir.y * right.x};

        for (auto& sp : spiralParticles_) {
            if (!sp.node) continue;
            const float t = progress - sp.tOffset * 0.45F;
            if (spiralTimer_ <= 0.0F || t < 0.0F || t > 1.0F) {
                sp.node->setVisible(false);
                continue;
            }
            const float radius = 0.22F * (1.0F - t * 0.35F);
            const float angle = t * 18.0F + sp.angleOffset;
            const physics::Vector3 pos = spiralStart_ + (delta * t) +
                                         (right * (std::cos(angle) * radius)) +
                                         (up * (std::sin(angle) * radius));
            sp.node->setPosition(pos.x, pos.y, pos.z);
            sp.node->setVisible(true);
        }
    } else {
        for (auto& sp : spiralParticles_) {
            if (sp.node) sp.node->setVisible(false);
        }
    }

    if (!visible_) {
        if (hitscanWeaponNode_) hitscanWeaponNode_->setVisible(false);
        if (projectileWeaponNode_) projectileWeaponNode_->setVisible(false);
        if (shotFlashNode_) shotFlashNode_->setVisible(false);
        return;
    }

    weaponMotion_.updateWithPosition(dt, playerPosition, grounded);

    const bool isProjectile = activeWeapon == WeaponKind::Projectile;
    if (hitscanWeaponNode_) {
        hitscanWeaponNode_->setVisible(!isProjectile);
        weaponMotion_.applyToNode(*hitscanWeaponNode_, config_.basePosition);
    }
    if (projectileWeaponNode_) {
        projectileWeaponNode_->setVisible(isProjectile);
        weaponMotion_.applyToNode(*projectileWeaponNode_, config_.basePosition);
    }
}

void FpsWeaponPresenter::addLookDelta(float deltaX, float deltaY) {
    weaponMotion_.addLookDelta(deltaX, deltaY);
}

void FpsWeaponPresenter::triggerShot(
    WeaponKind weapon,
    const physics::Vector3& startPos,
    const physics::Vector3& endPos) {
    if (shotFlashNode_) {
        shotFlash_.trigger(*shotFlashNode_, 0.12F);
    }
    weaponMotion_.addRecoilImpulse(1.0F);

    if (weapon == WeaponKind::Hitscan) {
        if (hitscanTracerNode_) {
            hitscanTracer_.trigger(*hitscanTracerNode_, startPos, endPos, 0.14F, 0.03F);
        }
        spiralStart_ = startPos;
        spiralEnd_ = endPos;
        spiralDuration_ = 0.32F;
        spiralTimer_ = spiralDuration_;
    }
}

void FpsWeaponPresenter::triggerTeleport(
    const physics::Vector3& startPos,
    const physics::Vector3& endPos) {
    if (teleportTracerNode_) {
        const physics::Vector3 start{startPos.x, startPos.y + 0.9F, startPos.z};
        const physics::Vector3 end{endPos.x, endPos.y + 0.9F, endPos.z};
        teleportTracer_.trigger(*teleportTracerNode_, start, end, 0.20F, 0.08F);
    }
}

} // namespace nimbo::gameplay::fps
