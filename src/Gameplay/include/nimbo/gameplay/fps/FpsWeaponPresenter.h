#pragma once

#include "nimbo/gameplay/fps/FpsWeaponMotion.h"
#include "nimbo/gameplay/fps/FpsWeapons.h"
#include "nimbo/gameplay/TracerManager.h"
#include "nimbo/physics/Physics.h"
#include "nimbo/physics/RigidBodyWorld.h"
#include "nimbo/renderer/IScene.h"
#include "nimbo/renderer/ISceneNode.h"
#include "nimbo/renderer/RendererTypes.h"

#include <string>
#include <vector>

namespace nimbo::gameplay::fps {

/// Configuração estética e de materiais para apresentação de armas FPS.
struct FpsWeaponConfig {
    std::string hitscanMaterial{"NimboHitscanWeaponMaterial"};
    renderer::Color hitscanColor{0.05F, 0.30F, 1.00F, 1.0F};
    std::string projectileMaterial{"NimboProjectileWeaponMaterial"};
    renderer::Color projectileColor{0.10F, 0.95F, 0.20F, 1.0F};
    std::string shotFlashMaterial{"NimboShotFlashMaterial"};
    renderer::Color shotFlashColor{1.00F, 0.70F, 0.10F, 1.0F};
    std::string hitscanTracerMaterial{"NimboHitscanTracerMaterial"};
    renderer::Color hitscanTracerColor{0.20F, 0.90F, 1.00F, 1.0F};
    std::string teleportTracerMaterial{"NimboTeleportTracerMaterial"};
    renderer::Color teleportTracerColor{0.80F, 0.30F, 1.00F, 1.0F};
    physics::Vector3 basePosition{0.42F, -0.34F, -0.85F};
};

/// Apresentador visual agnóstico para armas FPS.
/// Gerencia os nós acoplados à câmera, alternância de modelos visuais, animações de balanço (sway/bob),
/// recuo (recoil impulse), clarão de cano (muzzle flash) e raios traçadores (tracers).
class FpsWeaponPresenter {
public:
    FpsWeaponPresenter();
    ~FpsWeaponPresenter();

    /// Inicializa os nós de cena e malhas das armas na câmera.
    void init(renderer::IScene& scene, renderer::ISceneNode& cameraNode, const FpsWeaponConfig& config = {});

    /// Atualiza movimentação da arma (bobbing/sway), recuo e decaimento dos traçadores.
    void update(float dt, const physics::Vector3& playerPosition, bool grounded, WeaponKind activeWeapon);

    /// Adiciona deltas de rotação de visão ao balanço da arma.
    void addLookDelta(float deltaX, float deltaY);

    /// Dispara feedback de disparo: clarão de cano, recuo e raio traçador se for hitscan.
    void triggerShot(WeaponKind weapon, const physics::Vector3& startPos, const physics::Vector3& endPos);

    /// Dispara feedback visual de teletransporte (raio traçador entre origem e destino).
    void triggerTeleport(const physics::Vector3& startPos, const physics::Vector3& endPos);

    /// Controla a visibilidade dos modelos de armas (oculto no menu, visivel no combate).
    void setVisible(bool visible);

    /// Retorna se os modelos de arma estão atualmente visíveis.
    [[nodiscard]] bool isVisible() const noexcept { return visible_; }

    /// Acesso mutável ao subsistema de movimentação física, sway e balanço da arma.
    FpsWeaponMotion& motion() noexcept { return weaponMotion_; }

    /// Acesso constante ao subsistema de movimentação física, sway e balanço da arma.
    const FpsWeaponMotion& motion() const noexcept { return weaponMotion_; }

private:
    FpsWeaponConfig config_{};
    FpsWeaponMotion weaponMotion_{};
    bool visible_{true};
    TimedNodeEffect shotFlash_{};
    TimedNodeTracer hitscanTracer_{};
    TimedNodeTracer teleportTracer_{};

    renderer::ISceneNode* hitscanWeaponNode_{nullptr};
    renderer::ISceneNode* projectileWeaponNode_{nullptr};
    renderer::ISceneNode* shotFlashNode_{nullptr};
    renderer::ISceneNode* hitscanTracerNode_{nullptr};
    renderer::ISceneNode* teleportTracerNode_{nullptr};

    struct SpiralParticle {
        renderer::ISceneNode* node{nullptr};
        float angleOffset{0.0F};
        float tOffset{0.0F};
    };
    std::vector<SpiralParticle> spiralParticles_{};
    physics::Vector3 spiralStart_{};
    physics::Vector3 spiralEnd_{};
    float spiralTimer_{0.0F};
    float spiralDuration_{0.35F};
};

} // namespace nimbo::gameplay::fps
