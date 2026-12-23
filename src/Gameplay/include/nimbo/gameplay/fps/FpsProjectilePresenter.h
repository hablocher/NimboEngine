#pragma once

#include "nimbo/gameplay/fps/FpsProjectileController.h"
#include "nimbo/physics/Physics.h"
#include "nimbo/physics/RigidBodyWorld.h"
#include "nimbo/renderer/IScene.h"
#include "nimbo/renderer/ISceneNode.h"
#include "nimbo/renderer/RendererTypes.h"

#include <cstddef>
#include <span>
#include <string>

namespace nimbo::gameplay::fps {

/// Apresentador visual e integrador de física autoritativa para projéteis balísticos FPS.
/// Gerencia o corpo rígido no mundo de física (Jolt), o nó de cena de renderização (Ogre)
/// e a resolução de colisão cilíndrica com alvos.
class FpsProjectilePresenter {
public:
    FpsProjectilePresenter();
    ~FpsProjectilePresenter();

    /// Cria a malha e nó visual do projétil na cena.
    void init(
        renderer::IScene& scene,
        const std::string& meshName = "DefaultFpsProjectileMesh",
        const std::string& materialName = "NimboProjectileMaterial",
        renderer::Color color = {1.0F, 0.75F, 0.10F, 1.0F});

    /// Sincroniza o corpo rígido no mundo de física com o estado ativo/inativo do projétil lógico.
    /// Retorna false se o projétil atingiu limites verticais e deve ser expirado.
    bool sync(
        physics::IRigidBodyWorld& world,
        bool active,
        const physics::Vector3& position,
        const physics::Vector3& velocity,
        float minY = 0.05F,
        float maxY = 22.0F);

    /// Atualiza a posição e visibilidade do nó visual com base no corpo físico.
    void updateScene(physics::IRigidBodyWorld& world, bool active);

    /// Resolve colisão do projétil contra cilindros de alvos.
    /// Retorna o índice do alvo atingido, ou targets.size() se nenhum for interceptado.
    std::size_t checkHits(
        const physics::IRigidBodyWorld& world,
        bool active,
        std::span<const TargetCylinder> targets,
        float hitRadius = 0.20F) const;

    bool isBodyActive() const noexcept { return bodyActive_; }
    physics::IRigidBodyWorld::BodyHandle bodyHandle() const noexcept { return bodyHandle_; }
    renderer::ISceneNode* node() const noexcept { return node_; }

private:
    renderer::ISceneNode* node_{nullptr};
    physics::IRigidBodyWorld::BodyHandle bodyHandle_{};
    bool bodyActive_{false};
};

} // namespace nimbo::gameplay::fps
