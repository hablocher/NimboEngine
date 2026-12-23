/** @file
 * @brief Materializa a definição de mapa em cena, corpos físicos e entidades. */
#include "nimbo/world/MapSceneBuilder.h"

#include <cmath>
#include <sstream>
#include <string>
#include <utility>

namespace nimbo::world {

namespace {

float parseFloatProp(
    const std::unordered_map<std::string, std::string>& props,
    const std::string& key,
    float defaultVal) {
    auto it = props.find(key);
    if (it == props.end() || it->second.empty()) {
        return defaultVal;
    }
    try {
        return std::stof(it->second);
    } catch (...) {
        return defaultVal;
    }
}

int parseIntProp(
    const std::unordered_map<std::string, std::string>& props,
    const std::string& key,
    int defaultVal) {
    auto it = props.find(key);
    if (it == props.end() || it->second.empty()) {
        return defaultVal;
    }
    try {
        return std::stoi(it->second);
    } catch (...) {
        return defaultVal;
    }
}

std::string parseStringProp(
    const std::unordered_map<std::string, std::string>& props,
    const std::string& key,
    const std::string& defaultVal) {
    auto it = props.find(key);
    if (it == props.end() || it->second.empty()) {
        return defaultVal;
    }
    return it->second;
}

renderer::Color parseColorProp(
    const std::unordered_map<std::string, std::string>& props,
    const std::string& key,
    renderer::Color defaultCol) {
    auto it = props.find(key);
    if (it == props.end() || it->second.empty()) {
        return defaultCol;
    }
    std::istringstream css(it->second);
    float r = defaultCol.r;
    float g = defaultCol.g;
    float b = defaultCol.b;
    if (css >> r >> g >> b) {
        return renderer::Color{r, g, b, 1.0F};
    }
    return defaultCol;
}

bool isGroundOrGrassBox(const StaticBox& obj) {
    if (obj.name == "floor" || obj.name.rfind("grass_", 0) == 0) {
        return true;
    }
    if (obj.materialName.find("Grass") != std::string::npos ||
        obj.materialName.find("grass") != std::string::npos) {
        return true;
    }
    if (obj.materialName.find("Floor") != std::string::npos && obj.position.y <= 0.10F && obj.halfExtent.y <= 0.30F) {
        return true;
    }
    return false;
}

} // namespace

BuiltMapScene MapSceneBuilder::build(
    const MapDefinition& map,
    renderer::IScene& scene,
    physics::IRigidBodyWorld* physicsWorld) {
    BuiltMapScene result;
    auto* root = scene.rootNode();
    if (!root) return result;

    // 1. Instanciação visual de caixas estáticas (pisos, canteiros de grama, paredes, plataformas, degraus)
    for (std::size_t i = 0; i < map.staticBoxes.size(); ++i) {
        const auto& obj = map.staticBoxes[i];
        auto* node = root->createChildNode("MapObjNode_" + std::to_string(i));
        auto* cube = scene.createCubeMesh(
            "MapObjMesh_" + std::to_string(i),
            obj.materialName,
            renderer::Color{obj.red, obj.green, obj.blue, 1.0F});

        if (isGroundOrGrassBox(obj)) {
            if (cube) {
                cube->setCastShadows(false);
            }
        } else if (obj.name.find("ramp") != std::string::npos) {
            // Superfícies inclinadas de rampa são tratadas analiticamente por traversalRamps
        } else {
            // Caixas que não são chão/grama nem rampas compõem o ambiente cinemático de obstáculos
            result.traversalBoxes.push_back({
                {obj.position.x, obj.position.y, obj.position.z},
                {obj.halfExtent.x, obj.halfExtent.y, obj.halfExtent.z}
            });
        }

        if (node && cube) {
            node->attachObject(cube);
            node->setPosition(obj.position.x, obj.position.y, obj.position.z);
            node->setScale(obj.halfExtent.x * 2.0F, obj.halfExtent.y * 2.0F, obj.halfExtent.z * 2.0F);
            node->setOrientation(obj.rotation);
        }

        result.nodes.push_back(node);
        result.objects.push_back(cube);
    }

    // 2. Instanciação visual de escadas verticais (ladders)
    for (std::size_t i = 0; i < map.ladders.size(); ++i) {
        const auto& lad = map.ladders[i];
        const auto ladderMaterial = lad.materialName.empty() ? "NimboLadderMaterial" : lad.materialName;
        const renderer::Color ladderColor{lad.red, lad.green, lad.blue, 1.0F};

        // Trilho esquerdo
        auto* railLNode = root->createChildNode("MapLadderRailL_" + std::to_string(i));
        auto* railLCube = scene.createCubeMesh(
            "MapLadderRailLMesh_" + std::to_string(i),
            ladderMaterial,
            ladderColor);
        railLNode->attachObject(railLCube);
        railLNode->setPosition(
            lad.bottomCenter.x - lad.width * 0.45F,
            lad.bottomCenter.y + lad.height * 0.5F,
            lad.bottomCenter.z);
        railLNode->setScale(0.08F, lad.height, 0.08F);
        result.nodes.push_back(railLNode);
        result.objects.push_back(railLCube);

        // Trilho direito
        auto* railRNode = root->createChildNode("MapLadderRailR_" + std::to_string(i));
        auto* railRCube = scene.createCubeMesh(
            "MapLadderRailRMesh_" + std::to_string(i),
            ladderMaterial,
            ladderColor);
        railRNode->attachObject(railRCube);
        railRNode->setPosition(
            lad.bottomCenter.x + lad.width * 0.45F,
            lad.bottomCenter.y + lad.height * 0.5F,
            lad.bottomCenter.z);
        railRNode->setScale(0.08F, lad.height, 0.08F);
        result.nodes.push_back(railRNode);
        result.objects.push_back(railRCube);

        // Degraus intermediários
        const int rungsCount = static_cast<int>(lad.height / 0.40F);
        for (int r = 1; r <= rungsCount; ++r) {
            auto* rungNode = root->createChildNode(
                "MapLadderRung_" + std::to_string(i) + "_" + std::to_string(r));
            auto* rungCube = scene.createCubeMesh(
                "MapLadderRungMesh_" + std::to_string(i) + "_" + std::to_string(r),
                ladderMaterial,
                ladderColor);
            rungNode->attachObject(rungCube);
            rungNode->setPosition(
                lad.bottomCenter.x,
                lad.bottomCenter.y + static_cast<float>(r) * 0.40F - 0.2F,
                lad.bottomCenter.z);
            rungNode->setScale(lad.width * 0.85F, 0.05F, 0.05F);
            result.nodes.push_back(rungNode);
            result.objects.push_back(rungCube);
        }

        // Adiciona à lista de travessia cinemática
        result.traversalLadders.push_back({
            {lad.bottomCenter.x, lad.bottomCenter.y, lad.bottomCenter.z},
            lad.height,
            lad.width,
            lad.triggerDepth,
            {lad.outwardNormal.x, lad.outwardNormal.y, lad.outwardNormal.z}
        });
    }

    // 3. Instanciação visual, colisão física e volumes de travessia para rampas
    result.traversalRamps.reserve(map.ramps.size());
    for (std::size_t i = 0; i < map.ramps.size(); ++i) {
        const auto& r = map.ramps[i];
        const float rampLength = r.length > 0.01F ? r.length : 1.0F;
        const float rampHeight = r.height > 0.01F ? r.height : 1.0F;
        const float rampWidth = r.width > 0.01F ? r.width : 1.0F;
        const float slopeLength = std::sqrt(rampLength * rampLength + rampHeight * rampHeight);
        const float slopeAngle = std::atan2(rampHeight, rampLength);
        const float thickness = 0.20F;

        physics::Vector3 dir = {r.direction.x, 0.0F, r.direction.z};
        const float dirLen = std::sqrt(dir.x * dir.x + dir.z * dir.z);
        if (dirLen > 1e-4F) {
            dir.x /= dirLen;
            dir.z /= dirLen;
        } else {
            dir = {0.0F, 0.0F, -1.0F};
        }

        const physics::Vector3 center = {
            r.baseCenter.x + dir.x * (rampLength * 0.5F),
            r.baseCenter.y + rampHeight * 0.5F,
            r.baseCenter.z + dir.z * (rampLength * 0.5F)
        };

        physics::Vector3 scaleDim{};
        physics::Quaternion q = physics::Quaternion::identity();
        const float halfAngle = slopeAngle * 0.5F;
        const float sinH = std::sin(halfAngle);
        const float cosH = std::cos(halfAngle);

        if (std::abs(dir.z) >= std::abs(dir.x)) {
            scaleDim = {rampWidth, thickness, slopeLength};
            q = (dir.z < 0.0F)
                ? physics::Quaternion{sinH, 0.0F, 0.0F, cosH}
                : physics::Quaternion{-sinH, 0.0F, 0.0F, cosH};
        } else {
            scaleDim = {slopeLength, thickness, rampWidth};
            q = (dir.x > 0.0F)
                ? physics::Quaternion{0.0F, 0.0F, -sinH, cosH}
                : physics::Quaternion{0.0F, 0.0F, sinH, cosH};
        }

        auto* node = root->createChildNode("MapRampNode_" + std::to_string(i));
        auto* cube = scene.createCubeMesh(
            "MapRampMesh_" + std::to_string(i),
            r.materialName.empty() ? "NimboRampMaterial" : r.materialName,
            renderer::Color{r.red, r.green, r.blue, 1.0F});

        node->attachObject(cube);
        node->setPosition(center.x, center.y, center.z);
        node->setScale(scaleDim.x, scaleDim.y, scaleDim.z);
        node->setOrientation(q);

        result.nodes.push_back(node);
        result.objects.push_back(cube);

        // Corpo rígido estático no mundo físico para colisão e projéteis
        if (physicsWorld) {
            physics::IRigidBodyWorld::BodyHandle rampHandle{};
            physicsWorld->createOrientedBox(
                rampHandle,
                center,
                {scaleDim.x * 0.5F, scaleDim.y * 0.5F, scaleDim.z * 0.5F},
                q,
                false,
                0.0F,
                0.8F);
            result.collisionBodies.push_back(rampHandle);
        }

        result.traversalRamps.push_back({
            {r.baseCenter.x, r.baseCenter.y, r.baseCenter.z},
            rampWidth,
            rampLength,
            rampHeight,
            {dir.x, 0.0F, dir.z}
        });
    }

    // 4. Instanciação visual de malhas poligonais customizadas do TrenchBroom (customMeshes)
    for (std::size_t i = 0; i < map.customMeshes.size(); ++i) {
        const auto& mesh = map.customMeshes[i];
        if (mesh.vertices.empty() || mesh.indices.empty()) {
            continue;
        }

        auto* node = root->createChildNode("MapCustomMeshNode_" + std::to_string(i));
        auto* customObj = scene.createCustomMesh(
            "MapCustomMesh_" + std::to_string(i),
            mesh.materialName.empty() ? "NimboWallMaterial" : mesh.materialName,
            renderer::Color{mesh.red, mesh.green, mesh.blue, 1.0F},
            mesh.vertices,
            mesh.indices,
            mesh.normals);

        if (customObj) {
            node->attachObject(customObj);
            node->setPosition(0.0F, 0.0F, 0.0F);
            result.nodes.push_back(node);
            result.objects.push_back(customObj);
        }

        const physics::Vector3 halfExtent{
            std::max((mesh.aabbMax.x - mesh.aabbMin.x) * 0.5F, 0.05F),
            std::max((mesh.aabbMax.y - mesh.aabbMin.y) * 0.5F, 0.05F),
            std::max((mesh.aabbMax.z - mesh.aabbMin.z) * 0.5F, 0.05F)
        };
        const physics::Vector3 center{
            (mesh.aabbMin.x + mesh.aabbMax.x) * 0.5F,
            (mesh.aabbMin.y + mesh.aabbMax.y) * 0.5F,
            (mesh.aabbMin.z + mesh.aabbMax.z) * 0.5F
        };

        result.traversalBoxes.push_back({
            {center.x, center.y, center.z},
            {halfExtent.x, halfExtent.y, halfExtent.z}
        });
    }

    // 5. Instanciação de entidades de ambiente e iluminação definidas no TrenchBroom (.map):
    //    - prop_tree / env_jungle_tree (árvores modulares / Samaúmas com sapopembas e copa em 3 camadas)
    //    - prop_bush / env_bush (moitas e arbustos de folhagem)
    //    - light_torch / prop_torch (tochas dinâmicas com braseiro, chama em camadas, fagulhas e PointLight)
    //    - light / light_point (luzes pontuais estáticas)
    std::size_t treeCounter = 0;
    std::size_t bushCounter = 0;
    std::size_t torchCounter = 0;
    std::size_t pointLightCounter = 0;

    for (const auto& ent : map.entities) {
        if (ent.type == "prop_tree" || ent.type == "env_jungle_tree") {
            const std::string id = std::to_string(treeCounter++);
            const float height = parseFloatProp(ent.properties, "height", 16.0F);
            const float trunkWidth = parseFloatProp(ent.properties, "trunk_width", 2.0F);
            const float canopyWidth = parseFloatProp(ent.properties, "canopy_width", 9.0F);
            const int hasRoots = parseIntProp(ent.properties, "has_roots", 1);
            const std::string trunkMat = parseStringProp(ent.properties, "trunk_material", "NimboBarkMaterial");
            const std::string canopyMat = parseStringProp(ent.properties, "canopy_material", "NimboCanopyMaterial");
            const std::string foliageMat = parseStringProp(ent.properties, "foliage_material", "NimboFoliageMaterial");

            // Tronco principal
            auto* trunkNode = root->createChildNode("MapTreeTrunkNode_" + id);
            auto* trunkMesh = scene.createCubeMesh(
                "MapTreeTrunkMesh_" + id,
                trunkMat,
                renderer::Color{0.88F, 0.84F, 0.78F, 1.0F});
            if (trunkNode && trunkMesh) {
                trunkMesh->setCastShadows(true);
                trunkNode->attachObject(trunkMesh);
                trunkNode->setPosition(ent.position.x, ent.position.y + height * 0.5F, ent.position.z);
                trunkNode->setScale(trunkWidth, height, trunkWidth);
                result.nodes.push_back(trunkNode);
                result.objects.push_back(trunkMesh);
            }

            // Colisão física e de travessia do tronco da árvore
            const physics::Vector3 trunkCenter{ent.position.x, ent.position.y + height * 0.5F, ent.position.z};
            const physics::Vector3 trunkHalf{trunkWidth * 0.5F, height * 0.5F, trunkWidth * 0.5F};
            result.traversalBoxes.push_back({
                {trunkCenter.x, trunkCenter.y, trunkCenter.z},
                {trunkHalf.x, trunkHalf.y, trunkHalf.z}
            });
            if (physicsWorld) {
                physics::IRigidBodyWorld::BodyHandle trunkHandle{};
                physicsWorld->createOrientedBox(
                    trunkHandle,
                    trunkCenter,
                    trunkHalf,
                    physics::Quaternion::identity(),
                    false,
                    0.0F,
                    0.8F);
                result.collisionBodies.push_back(trunkHandle);
            }

            // Sapopembas / Raízes tabulares na base (4 direções)
            if (hasRoots != 0) {
                const float rootLen = trunkWidth * 1.5F;
                const float rootH = 2.5F;
                const float rootThick = 0.35F;
                const std::pair<float, float> rootOffsets[4] = {
                    {rootLen * 0.5F, 0.0F}, {-rootLen * 0.5F, 0.0F},
                    {0.0F, rootLen * 0.5F}, {0.0F, -rootLen * 0.5F}
                };
                for (int r = 0; r < 4; ++r) {
                    const std::string rId = id + "_" + std::to_string(r);
                    auto* rootNode = root->createChildNode("MapTreeRootNode_" + rId);
                    auto* rootMesh = scene.createCubeMesh(
                        "MapTreeRootMesh_" + rId,
                        trunkMat,
                        renderer::Color{0.82F, 0.76F, 0.70F, 1.0F});
                    if (rootNode && rootMesh) {
                        rootMesh->setCastShadows(true);
                        rootNode->attachObject(rootMesh);
                        rootNode->setPosition(
                            ent.position.x + rootOffsets[r].first,
                            ent.position.y + rootH * 0.5F,
                            ent.position.z + rootOffsets[r].second);
                        const float sx = (r < 2) ? rootLen : rootThick;
                        const float sz = (r < 2) ? rootThick : rootLen;
                        rootNode->setScale(sx, rootH, sz);
                        result.nodes.push_back(rootNode);
                        result.objects.push_back(rootMesh);
                    }
                }
            }

            // Copas frondosas escalonadas em 3 camadas
            const float canopyY1 = ent.position.y + height * 0.70F;
            auto* c1Node = root->createChildNode("MapTreeCanopy1Node_" + id);
            auto* c1Mesh = scene.createCubeMesh(
                "MapTreeCanopy1Mesh_" + id,
                canopyMat,
                renderer::Color{0.85F, 0.94F, 0.85F, 1.0F});
            if (c1Node && c1Mesh) {
                c1Mesh->setCastShadows(true);
                c1Node->attachObject(c1Mesh);
                c1Node->setPosition(ent.position.x, canopyY1, ent.position.z);
                c1Node->setScale(canopyWidth * 1.1F, 3.2F, canopyWidth * 1.1F);
                result.nodes.push_back(c1Node);
                result.objects.push_back(c1Mesh);
            }

            const float canopyY2 = ent.position.y + height * 0.88F;
            auto* c2Node = root->createChildNode("MapTreeCanopy2Node_" + id);
            auto* c2Mesh = scene.createCubeMesh(
                "MapTreeCanopy2Mesh_" + id,
                foliageMat,
                renderer::Color{0.88F, 0.96F, 0.88F, 1.0F});
            if (c2Node && c2Mesh) {
                c2Mesh->setCastShadows(true);
                c2Node->attachObject(c2Mesh);
                c2Node->setPosition(ent.position.x, canopyY2, ent.position.z);
                c2Node->setScale(canopyWidth * 0.85F, 2.8F, canopyWidth * 0.85F);
                result.nodes.push_back(c2Node);
                result.objects.push_back(c2Mesh);
            }

            const float canopyY3 = ent.position.y + height + 1.2F;
            auto* c3Node = root->createChildNode("MapTreeCanopy3Node_" + id);
            auto* c3Mesh = scene.createCubeMesh(
                "MapTreeCanopy3Mesh_" + id,
                canopyMat,
                renderer::Color{0.80F, 0.90F, 0.80F, 1.0F});
            if (c3Node && c3Mesh) {
                c3Mesh->setCastShadows(true);
                c3Node->attachObject(c3Mesh);
                c3Node->setPosition(ent.position.x, canopyY3, ent.position.z);
                c3Node->setScale(canopyWidth * 0.55F, 2.2F, canopyWidth * 0.55F);
                result.nodes.push_back(c3Node);
                result.objects.push_back(c3Mesh);
            }
        } else if (ent.type == "prop_bush" || ent.type == "env_bush") {
            const std::string id = std::to_string(bushCounter++);
            const float bScale = parseFloatProp(ent.properties, "scale", 1.5F);
            const float bHeight = parseFloatProp(ent.properties, "height", 1.2F);
            const std::string mat = parseStringProp(ent.properties, "material", "NimboFoliageMaterial");

            auto* node = root->createChildNode("MapBushNode_" + id);
            auto* mesh = scene.createCubeMesh(
                "MapBushMesh_" + id,
                mat,
                renderer::Color{0.86F, 0.95F, 0.86F, 1.0F});
            if (node && mesh) {
                mesh->setCastShadows(true);
                node->attachObject(mesh);
                node->setPosition(ent.position.x, ent.position.y, ent.position.z);
                node->setScale(bScale, bHeight, bScale);
                result.nodes.push_back(node);
                result.objects.push_back(mesh);
            }
        } else if (ent.type == "light_torch" || ent.type == "prop_torch") {
            const std::string idStr = std::to_string(torchCounter++);
            BuiltTorchInstance torch;
            torch.name = ent.name.empty() ? ("MapTorch_" + idStr) : ent.name;
            torch.position = ent.position;
            torch.baseColor = parseColorProp(ent.properties, "color", renderer::Color{3.2F, 1.80F, 0.50F, 1.0F});
            torch.range = parseFloatProp(ent.properties, "range", 36.0F);
            const float scale = parseFloatProp(ent.properties, "scale", 1.0F);

            // Pedestal da tocha
            auto* postNode = root->createChildNode("MapTorchPostNode_" + idStr);
            auto* postMesh = scene.createCubeMesh(
                "MapTorchPostMesh_" + idStr,
                "NimboTorchPostMaterial",
                renderer::Color{0.42F, 0.28F, 0.16F, 1.0F});
            if (postNode && postMesh) {
                postNode->attachObject(postMesh);
                postNode->setPosition(torch.position.x, torch.position.y - 0.8F * scale, torch.position.z);
                postNode->setScale(0.24F * scale, 1.6F * scale, 0.24F * scale);
                result.nodes.push_back(postNode);
                result.objects.push_back(postMesh);
            }

            // Braseiro de ferro no topo
            auto* brazierNode = root->createChildNode("MapTorchBrazierNode_" + idStr);
            auto* brazierMesh = scene.createCubeMesh(
                "MapTorchBrazierMesh_" + idStr,
                "NimboTorchBrazierMaterial",
                renderer::Color{0.26F, 0.22F, 0.18F, 1.0F});
            if (brazierNode && brazierMesh) {
                brazierNode->attachObject(brazierMesh);
                brazierNode->setPosition(torch.position.x, torch.position.y + 0.02F * scale, torch.position.z);
                brazierNode->setScale(0.42F * scale, 0.18F * scale, 0.42F * scale);
                result.nodes.push_back(brazierNode);
                result.objects.push_back(brazierMesh);
            }

            // Camada externa da chama (labareda laranja-rubra)
            torch.outerFlameNode = root->createChildNode("MapTorchFireOuterNode_" + idStr);
            auto* fireOuterMesh = scene.createCubeMesh(
                "MapTorchFireOuterMesh_" + idStr,
                "NimboTorchFireMaterial",
                renderer::Color{1.0F, 0.50F, 0.10F, 1.0F});
            if (torch.outerFlameNode && fireOuterMesh) {
                fireOuterMesh->setCastShadows(false);
                torch.outerFlameNode->attachObject(fireOuterMesh);
                torch.outerFlameNode->setPosition(torch.position.x, torch.position.y + 0.34F * scale, torch.position.z);
                torch.outerFlameNode->setScale(0.38F * scale, 0.65F * scale, 0.38F * scale);
                result.nodes.push_back(torch.outerFlameNode);
                result.objects.push_back(fireOuterMesh);
            }

            // Núcleo interno incandescente da chama (amarelo-solar)
            torch.innerCoreNode = root->createChildNode("MapTorchFireCoreNode_" + idStr);
            auto* fireCoreMesh = scene.createCubeMesh(
                "MapTorchFireCoreMesh_" + idStr,
                "NimboTorchCoreMaterial",
                renderer::Color{1.0F, 0.96F, 0.55F, 1.0F});
            if (torch.innerCoreNode && fireCoreMesh) {
                fireCoreMesh->setCastShadows(false);
                torch.innerCoreNode->attachObject(fireCoreMesh);
                torch.innerCoreNode->setPosition(torch.position.x, torch.position.y + 0.28F * scale, torch.position.z);
                torch.innerCoreNode->setScale(0.22F * scale, 0.48F * scale, 0.22F * scale);
                result.nodes.push_back(torch.innerCoreNode);
                result.objects.push_back(fireCoreMesh);
            }

            // Fagulhas ascendentes (Embers 1 e 2)
            torch.emberNode1 = root->createChildNode("MapTorchEmber1Node_" + idStr);
            auto* ember1Mesh = scene.createCubeMesh(
                "MapTorchEmber1Mesh_" + idStr,
                "NimboTorchEmberMaterial",
                renderer::Color{1.0F, 0.78F, 0.20F, 1.0F});
            if (torch.emberNode1 && ember1Mesh) {
                ember1Mesh->setCastShadows(false);
                torch.emberNode1->attachObject(ember1Mesh);
                torch.emberNode1->setPosition(torch.position.x, torch.position.y + 0.75F * scale, torch.position.z);
                torch.emberNode1->setScale(0.12F * scale, 0.18F * scale, 0.12F * scale);
                result.nodes.push_back(torch.emberNode1);
                result.objects.push_back(ember1Mesh);
            }

            torch.emberNode2 = root->createChildNode("MapTorchEmber2Node_" + idStr);
            auto* ember2Mesh = scene.createCubeMesh(
                "MapTorchEmber2Mesh_" + idStr,
                "NimboTorchCoreMaterial",
                renderer::Color{1.0F, 0.92F, 0.40F, 1.0F});
            if (torch.emberNode2 && ember2Mesh) {
                ember2Mesh->setCastShadows(false);
                torch.emberNode2->attachObject(ember2Mesh);
                torch.emberNode2->setPosition(torch.position.x, torch.position.y + 0.95F * scale, torch.position.z);
                torch.emberNode2->setScale(0.08F * scale, 0.12F * scale, 0.08F * scale);
                result.nodes.push_back(torch.emberNode2);
                result.objects.push_back(ember2Mesh);
            }

            scene.lighting().createPointLight(
                torch.name,
                {torch.position.x, torch.position.y + 0.45F * scale, torch.position.z},
                torch.baseColor,
                torch.range);

            result.torches.push_back(std::move(torch));
        } else if (ent.type == "light" || ent.type == "light_point") {
            const std::string idStr = std::to_string(pointLightCounter++);
            const std::string lightName = ent.name.empty() ? ("MapPointLight_" + idStr) : ent.name;
            const renderer::Color col = parseColorProp(ent.properties, "color", renderer::Color{1.5F, 1.4F, 1.2F, 1.0F});
            const float range = parseFloatProp(ent.properties, "range", 28.0F);
            scene.lighting().createPointLight(lightName, ent.position, col, range);
        }
    }

    // 6. Criação de corpos rígidos de colisão estática no mundo de física (se fornecido)
    if (physicsWorld) {
        const auto collisionBoxes = map.allCollisionBoxes();
        result.collisionBodies.reserve(result.collisionBodies.size() + collisionBoxes.size());
        for (std::size_t index = 0; index < collisionBoxes.size(); ++index) {
            const auto& box = collisionBoxes[index];
            // Canteiros de grama (grass_ / GrassMaterial) não criam degrau sólido no Jolt Physics
            if (box.name.rfind("grass_", 0) == 0 ||
                box.materialName.find("Grass") != std::string::npos ||
                box.materialName.find("grass") != std::string::npos) {
                continue;
            }
            physics::IRigidBodyWorld::BodyHandle boxHandle{};
            physicsWorld->createOrientedBox(
                boxHandle,
                box.position,
                box.halfExtent,
                box.rotation,
                false,
                0.0F,
                0.8F);
            result.collisionBodies.push_back(boxHandle);
        }
    }

    return result;
}

} // namespace nimbo::world
