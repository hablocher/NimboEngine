#pragma once

#include "nimbo/core/Logger.h"
#include "nimbo/gameplay/DebrisManager.h"
#include "nimbo/gameplay/Destruction.h"
#include "nimbo/gameplay/ImpactFxController.h"
#include "nimbo/gameplay/fps/FpsProjectileController.h"
#include "nimbo/physics/Physics.h"
#include "nimbo/physics/RigidBodyWorld.h"
#include "nimbo/renderer/IParticleSystem.h"
#include "nimbo/renderer/IScene.h"
#include "nimbo/renderer/ISceneNode.h"
#include "nimbo/renderer/ISceneObject.h"
#include "nimbo/renderer/RendererTypes.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace nimbo::gameplay::fps {

/// Configuração visual e física inicial de um alvo FPS.
/// Suporta tanto primitivas procedurais (cubos) quanto modelos 3D poligonais
/// (.mesh/.obj).
/// @see https://en.wikipedia.org/wiki/Polygon_mesh - Conceito de malha
/// poligonal 3D
/// @see https://ogrecave.github.io/ogre/api/latest/_mesh.html - Estrutura de
/// malha e submalhas da OGRE 3D
struct FpsTargetConfig {
  std::string name;
  std::string intactMaterial;
  std::string defeatedMaterial{"NimboNpcDefeatedMaterial"};
  renderer::Color intactColor{1.0F, 1.0F, 1.0F, 1.0F};
  physics::Vector3 scale{1.5F, 2.0F, 1.5F};
  float collisionRadius{1.0F};
  float height{2.0F};
  MaterialKind material{MaterialKind::Concrete};
  std::string
      meshName{}; ///< Nome do arquivo de malha 3D (ex: "personagem.mesh"). Se
                  ///< vazio, gera um cubo procedural.
};

/// Visão de estado de um alvo durante a simulação por frame.
struct FpsTargetStateView {
  physics::Vector3 position{};
  bool alive{true};
  MaterialKind material{MaterialKind::Concrete};
  DestructionState destructionState{DestructionState::Intact};
  std::uint32_t fragmentsCreated{0};
};

/// Apresentador agnóstico de alvos, detritos e efeitos de impacto na engine.
/// Conecta nós visuais do Scene Graph (ISceneNode) e corpos da simulação física
/// (IRigidBodyWorld).
/// @see https://en.wikipedia.org/wiki/Scene_graph - Padrão Arquitetural Scene
/// Graph
template <std::size_t TargetCount = 4, std::size_t MaxFragmentsPerTarget = 24>
class FpsTargetPresenter {
public:
  using DebrisBodies = std::array<
      std::array<physics::IRigidBodyWorld::BodyHandle, MaxFragmentsPerTarget>,
      TargetCount>;
  using DebrisBodyActivity =
      std::array<std::array<bool, MaxFragmentsPerTarget>, TargetCount>;

  FpsTargetPresenter() = default;

  /// Inicializa malhas (cubos ou malhas 3D externas), corpos físicos,
  /// fragmentos e sistemas de partículas.
  void init(renderer::IScene &scene, physics::IRigidBodyWorld *debrisWorld,
            const std::array<FpsTargetConfig, TargetCount> &configs,
            const std::array<physics::Vector3, TargetCount> &initialPositions) {
    configs_ = configs;
    auto *root = scene.rootNode();

    // 1. Inicializa nós e malhas dos alvos (cubo ou malha 3D dedicada)
    for (std::size_t i = 0; i < TargetCount; ++i) {
      targetNodes_[i] =
          root->createChildNode("FpsTargetNode_" + std::to_string(i));
      if (!configs[i].meshName.empty()) {
        targetObjects_[i] = scene.createMeshObject(
            configs[i].name, configs[i].meshName, configs[i].intactMaterial);
      } else {
        targetObjects_[i] = scene.createCubeMesh(
            configs[i].name, configs[i].intactMaterial, configs[i].intactColor);
      }
      targetNodes_[i]->attachObject(targetObjects_[i]);
      targetNodes_[i]->setScale(configs[i].scale);

      if (debrisWorld) {
        if (!debrisWorld->createBox(targetBodies_[i], initialPositions[i],
                                    {configs[i].collisionRadius,
                                     configs[i].height * 0.75F,
                                     configs[i].collisionRadius},
                                    false, 0.0F, 0.8F)) {
          core::logError(
              "FpsTargetPresenter: Falha ao criar corpo físico do alvo " +
              std::to_string(i));
        }
      }
    }

    // 2. Inicializa nós e malhas de fragmentos de escombros
    for (std::size_t i = 0; i < TargetCount; ++i) {
      const auto debrisInfo = getDebrisVisualInfo(configs[i].material);
      for (std::size_t f = 0; f < MaxFragmentsPerTarget; ++f) {
        auto *fragmentNode = root->createChildNode(
            "FpsDebrisNode_" + std::to_string(i) + "_" + std::to_string(f));
        auto *fragmentMesh = scene.createCubeMesh(
            "FpsDebrisMesh_" + std::to_string(i) + "_" + std::to_string(f),
            debrisInfo.materialName, debrisInfo.color);
        fragmentNode->attachObject(fragmentMesh);

        const float scaleVal =
            configs[i].material == MaterialKind::Glass ? 0.12F : 0.22F;
        fragmentNode->setScale(
            scaleVal, scaleVal,
            configs[i].material == MaterialKind::Metal ? 0.35F : scaleVal);
        fragmentNode->setVisible(false);
        fragmentNodes_[i][f] = fragmentNode;
      }
    }

    // 3. Inicializa nós e sistemas de partículas de impacto
    for (std::size_t i = 0; i < TargetCount; ++i) {
      const auto impactInfo = getImpactVisualInfo(configs[i].material);
      impactNodes_[i] =
          root->createChildNode("FpsImpactNode_" + std::to_string(i));
      auto *impactMesh =
          scene.createCubeMesh("FpsImpactMesh_" + std::to_string(i),
                               impactInfo.materialName, impactInfo.color);
      impactNodes_[i]->attachObject(impactMesh);
      impactNodes_[i]->setScale(0.35F, 0.35F, 0.35F);
      impactNodes_[i]->setVisible(false);

      impactParticles_[i] = scene.createParticleSystem(
          "FpsImpactParticles_" + std::to_string(i), 20,
          "NimboImpactParticleMaterial", 0.12F, 0.12F, 120.0F, 2.0F, 5.0F,
          0.35F, 0.65F, impactInfo.color);
      impactNodes_[i]->attachObject(impactParticles_[i]);
    }
  }

  void setSceneVisible(bool visible) noexcept {
    sceneVisible_ = visible;
    for (std::size_t i = 0; i < TargetCount; ++i) {
      if (targetNodes_[i]) {
        targetNodes_[i]->setVisible(visible);
      }
    }
  }

  /// Sincroniza alvos, detritos, animações procedurais de repouso (idle) e
  /// efeitos de impacto por frame.
  /// @see https://en.wikipedia.org/wiki/Skeletal_animation - Conceitos de
  /// animação de personagens em jogos
  void sync(physics::IRigidBodyWorld *debrisWorld,
            const std::array<FpsTargetStateView, TargetCount> &targets,
            std::size_t visibleFragmentBudget,
            const std::optional<DestructionEvent> &lastDestructionEvent,
            float dt) {
    idleAnimationTimer_ += dt;

    // Atualiza nós visuais dos alvos com animação procedural de respiração e
    // prontidão
    for (std::size_t i = 0; i < TargetCount; ++i) {
      const auto &t = targets[i];
      if (targetNodes_[i]) {
        const float yOffset =
            configs_[i].meshName.empty() ? (configs_[i].height * 0.5F) : 0.0F;

        if (!configs_[i].meshName.empty() && t.alive) {
          // 1. Respiração no tórax e corpo (~20 respirações por minuto)
          const float breath = std::sin(idleAnimationTimer_ * 2.1F +
                                        static_cast<float>(i) * 1.5F);
          const float scaleY = configs_[i].scale.y * (1.0F + breath * 0.022F);
          const float scaleXZ = configs_[i].scale.x * (1.0F + breath * 0.012F);
          targetNodes_[i]->setScale(scaleXZ, scaleY, scaleXZ);

          // 2. Olhar para os lados (Yaw dinâmico de vigília florestal)
          const float lookYaw = std::sin(idleAnimationTimer_ * 0.75F) * 0.28F +
                                std::sin(idleAnimationTimer_ * 1.6F) * 0.08F;
          // 3. Leve inclinação de guarda / caçador
          const float lookPitch = std::sin(idleAnimationTimer_ * 1.1F) * 0.025F;
          targetNodes_[i]->setOrientation(lookPitch, lookYaw, 0.0F);

          // 4. Micro-movimento vertical de apoio do corpo
          const float bob = std::sin(idleAnimationTimer_ * 2.1F) * 0.012F;
          targetNodes_[i]->setPosition(
              t.position.x, t.position.y + yOffset + bob, t.position.z);
        } else {
          targetNodes_[i]->setScale(configs_[i].scale);
          targetNodes_[i]->setOrientation(0.0F, 0.0F, 0.0F);
          targetNodes_[i]->setPosition(t.position.x, t.position.y + yOffset,
                                       t.position.z);
        }

        targetNodes_[i]->setVisible(sceneVisible_ && t.alive);
      }
      if (targetObjects_[i]) {
        const auto &mat =
            t.alive ? configs_[i].intactMaterial : configs_[i].defeatedMaterial;
        if (!mat.empty()) {
          targetObjects_[i]->setMaterialName(mat);
        }
      }
    }

    // Sincroniza fragmentos físicos e visuais de escombros
    std::size_t visibleFragments = 0;
    if (debrisWorld) {
      for (std::size_t i = 0; i < TargetCount; ++i) {
        const auto &t = targets[i];
        const bool showDebris =
            t.destructionState == DestructionState::Destroyed;
        DebrisManager::syncTargetDebris(
            *debrisWorld, t.position, t.material, showDebris,
            t.fragmentsCreated, debrisInitialized_[i], debrisBodies_[i],
            debrisBodyActive_[i], fragmentNodes_[i], visibleFragments,
            visibleFragmentBudget);
      }
    }

    // Dispara e atualiza efeitos visuais de impacto
    std::array<ImpactFxSlot, TargetCount> impactSlots{};
    for (std::size_t i = 0; i < TargetCount; ++i) {
      impactSlots[i] = {impactNodes_[i], impactParticles_[i]};
    }

    if (lastDestructionEvent &&
        lastDestructionEvent->sequence != lastImpactSequence_) {
      lastImpactSequence_ = lastDestructionEvent->sequence;
      const std::size_t impactIndex = lastDestructionEvent->targetId;
      if (impactIndex < TargetCount) {
        const auto &target = targets[impactIndex];
        impactFx_.trigger(impactIndex,
                          physics::Vector3{target.position.x,
                                           target.position.y + 1.0F,
                                           target.position.z},
                          impactSlots, 0.12F);
      }
    }

    impactFx_.update(dt, impactSlots);
  }

  /// Retorna cilindros de colisão para detecção de acertos físicos.
  std::array<TargetCylinder, TargetCount> getCylinderTargets(
      physics::IRigidBodyWorld *debrisWorld,
      const std::array<FpsTargetStateView, TargetCount> &targets) const {
    std::array<TargetCylinder, TargetCount> cylinders{};
    for (std::size_t i = 0; i < TargetCount; ++i) {
      const auto pos = (debrisWorld && targetBodies_[i] != 0)
                           ? debrisWorld->bodyPosition(targetBodies_[i])
                           : targets[i].position;
      cylinders[i] = {pos, configs_[i].collisionRadius, configs_[i].height,
                      targets[i].alive};
    }
    return cylinders;
  }

  /// Retorna o número total de detritos ativos na simulação.
  std::size_t countActiveDebris() const noexcept {
    return DebrisManager::countActiveDebris(debrisBodyActive_);
  }

  // Acessores para persistência
  DebrisBodies &debrisBodies() noexcept { return debrisBodies_; }
  const DebrisBodies &debrisBodies() const noexcept { return debrisBodies_; }

  DebrisBodyActivity &debrisBodyActive() noexcept { return debrisBodyActive_; }
  const DebrisBodyActivity &debrisBodyActive() const noexcept {
    return debrisBodyActive_;
  }

  std::array<bool, TargetCount> &debrisInitialized() noexcept {
    return debrisInitialized_;
  }
  const std::array<bool, TargetCount> &debrisInitialized() const noexcept {
    return debrisInitialized_;
  }

  physics::IRigidBodyWorld::BodyHandle
  targetBody(std::size_t index) const noexcept {
    return index < TargetCount ? targetBodies_[index] : 0;
  }

private:
  struct MaterialVisual {
    const char *materialName;
    renderer::Color color;
  };

  static MaterialVisual getDebrisVisualInfo(MaterialKind material) noexcept {
    switch (material) {
    case MaterialKind::Wood:
      return {"NimboWoodDebrisMaterial",
              renderer::Color{0.55F, 0.25F, 0.05F, 1.0F}};
    case MaterialKind::Metal:
      return {"NimboMetalDebrisMaterial",
              renderer::Color{0.45F, 0.50F, 0.60F, 1.0F}};
    case MaterialKind::Glass:
      return {"NimboGlassDebrisMaterial",
              renderer::Color{0.08F, 0.92F, 1.0F, 1.0F}};
    case MaterialKind::Concrete:
    default:
      return {"NimboConcreteDebrisMaterial",
              renderer::Color{0.45F, 0.08F, 0.05F, 1.0F}};
    }
  }

  static MaterialVisual getImpactVisualInfo(MaterialKind material) noexcept {
    switch (material) {
    case MaterialKind::Wood:
      return {"NimboWoodImpactMaterial",
              renderer::Color{1.0F, 0.65F, 0.05F, 1.0F}};
    case MaterialKind::Metal:
      return {"NimboMetalImpactMaterial",
              renderer::Color{0.85F, 0.92F, 1.0F, 1.0F}};
    case MaterialKind::Glass:
      return {"NimboGlassImpactMaterial",
              renderer::Color{0.40F, 1.0F, 1.0F, 1.0F}};
    case MaterialKind::Concrete:
    default:
      return {"NimboConcreteImpactMaterial",
              renderer::Color{1.0F, 0.20F, 0.08F, 1.0F}};
    }
  }

  std::array<FpsTargetConfig, TargetCount> configs_{};
  std::array<renderer::ISceneNode *, TargetCount> targetNodes_{};
  std::array<renderer::ISceneObject *, TargetCount> targetObjects_{};
  std::array<physics::IRigidBodyWorld::BodyHandle, TargetCount> targetBodies_{};

  std::array<std::array<renderer::ISceneNode *, MaxFragmentsPerTarget>,
             TargetCount>
      fragmentNodes_{};
  std::array<renderer::ISceneNode *, TargetCount> impactNodes_{};
  std::array<renderer::IParticleSystem *, TargetCount> impactParticles_{};

  DebrisBodies debrisBodies_{};
  DebrisBodyActivity debrisBodyActive_{};
  std::array<bool, TargetCount> debrisInitialized_{};

  ImpactFxController impactFx_{};
  std::uint64_t lastImpactSequence_{0};
  float idleAnimationTimer_{0.0F};
  bool sceneVisible_{true};
};

} // namespace nimbo::gameplay::fps
