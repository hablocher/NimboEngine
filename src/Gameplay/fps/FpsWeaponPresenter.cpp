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

    // 1. Arma Hitscan
    hitscanWeaponNode_ = cameraNode.createChildNode("WeaponPresenter_HitscanNode");
    auto* hitscanMesh = scene.createCubeMesh(
        "WeaponPresenter_HitscanMesh",
        config_.hitscanMaterial,
        config_.hitscanColor);
    hitscanWeaponNode_->attachObject(hitscanMesh);
    hitscanWeaponNode_->setPosition(config_.basePosition);
    hitscanWeaponNode_->setScale(0.18F, 0.18F, 0.75F);

    // 2. Arma de Projétil
    projectileWeaponNode_ = cameraNode.createChildNode("WeaponPresenter_ProjectileNode");
    auto* projectileMesh = scene.createCubeMesh(
        "WeaponPresenter_ProjectileMesh",
        config_.projectileMaterial,
        config_.projectileColor);
    projectileWeaponNode_->attachObject(projectileMesh);
    projectileWeaponNode_->setPosition(config_.basePosition);
    projectileWeaponNode_->setScale(0.28F, 0.28F, 0.55F);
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

    shotFlash_.update(dt, shotFlashNode_);
    hitscanTracer_.update(dt, hitscanTracerNode_);
    teleportTracer_.update(dt, teleportTracerNode_);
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

    if (weapon == WeaponKind::Hitscan && hitscanTracerNode_) {
        hitscanTracer_.trigger(*hitscanTracerNode_, startPos, endPos, 0.12F, 0.04F);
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
