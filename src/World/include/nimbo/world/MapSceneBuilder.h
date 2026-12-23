#pragma once

#include "nimbo/gameplay/Traversal.h"
#include "nimbo/physics/RigidBodyWorld.h"
#include "nimbo/renderer/IScene.h"
#include "nimbo/world/MapDefinition.h"

#include <string>
#include <vector>

namespace nimbo::world {

/// Instância construída de uma entidade de tocha (`light_torch`) definida no arquivo .map (TrenchBroom).
struct BuiltTorchInstance {
    std::string name{};
    physics::Vector3 position{};
    renderer::Color baseColor{3.2F, 1.80F, 0.50F, 1.0F};
    float range{36.0F};
    renderer::ISceneNode* outerFlameNode{nullptr};
    renderer::ISceneNode* innerCoreNode{nullptr};
    renderer::ISceneNode* emberNode1{nullptr};
    renderer::ISceneNode* emberNode2{nullptr};
};

/// Estrutura contendo todos os recursos instanciados a partir de um MapDefinition.
struct BuiltMapScene {
    std::vector<renderer::ISceneNode*> nodes{};
    std::vector<renderer::ISceneObject*> objects{};
    std::vector<physics::IRigidBodyWorld::BodyHandle> collisionBodies{};
    std::vector<gameplay::TraversalBox> traversalBoxes{};
    std::vector<gameplay::TraversalRamp> traversalRamps{};
    std::vector<gameplay::LadderZone> traversalLadders{};
    std::vector<BuiltTorchInstance> torches{};
};

/// Construtor agnóstico de cena e física a partir de um MapDefinition (.map / TrenchBroom).
/// Instancia geometrias visuais, vegetação modular (prop_tree, prop_bush), tochas dinâmicas (light_torch),
/// luzes pontuais (light_point), corpos rígidos estáticos de colisão e volumes de travessia.
class MapSceneBuilder {
public:
    /// Constrói visualmente o mapa no IScene e opcionalmente popula colisão estática no IRigidBodyWorld.
    static BuiltMapScene build(
        const MapDefinition& map,
        renderer::IScene& scene,
        physics::IRigidBodyWorld* physicsWorld = nullptr);
};

} // namespace nimbo::world
