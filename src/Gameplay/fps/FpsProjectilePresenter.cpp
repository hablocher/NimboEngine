/** @file
 * @brief Representação visual de projéteis e efeitos de impacto. */
#include "nimbo/gameplay/fps/FpsProjectilePresenter.h"

namespace nimbo::gameplay::fps {

FpsProjectilePresenter::FpsProjectilePresenter() = default;

FpsProjectilePresenter::~FpsProjectilePresenter() = default;

void FpsProjectilePresenter::init(
    renderer::IScene& scene,
    const std::string& meshName,
    const std::string& materialName,
    renderer::Color color) {
    auto* root = scene.rootNode();
    if (!root) return;

    node_ = root->createChildNode(meshName + "Node");
    auto* mesh = scene.createCubeMesh(meshName, materialName, color);
    node_->attachObject(mesh);
    node_->setScale(0.25F, 0.25F, 0.25F);
    node_->setVisible(false);
}

bool FpsProjectilePresenter::sync(
    physics::IRigidBodyWorld& world,
    bool active,
    const physics::Vector3& position,
    const physics::Vector3& velocity,
    float minY,
    float maxY) {
    return FpsProjectileController::syncPhysicalBody(
        world,
        active,
        position,
        velocity,
        bodyHandle_,
        bodyActive_,
        node_,
        minY,
        maxY);
}

void FpsProjectilePresenter::updateScene(physics::IRigidBodyWorld& world, bool active) {
    if (!node_) return;
    const bool shouldBeVisible = active && bodyActive_;
    node_->setVisible(shouldBeVisible);
    if (shouldBeVisible) {
        const auto pos = world.bodyPosition(bodyHandle_);
        node_->setPosition(pos.x, pos.y, pos.z);
    }
}

std::size_t FpsProjectilePresenter::checkHits(
    const physics::IRigidBodyWorld& world,
    bool active,
    std::span<const TargetCylinder> targets,
    float hitRadius) const {
    if (!active || !bodyActive_) {
        return targets.size();
    }
    const auto pos = world.bodyPosition(bodyHandle_);
    return FpsProjectileController::checkCylinderHit(pos, targets, hitRadius);
}

} // namespace nimbo::gameplay::fps
