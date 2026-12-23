#pragma once

#include "nimbo/physics/Physics.h"

#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace nimbo::world {

/// Volume axial para delimitar limites espaciais de um mapa genérico.
struct MapBounds {
    physics::Vector3 minimum{-40.0F, 0.0F, -40.0F};
    physics::Vector3 maximum{40.0F, 15.0F, 40.0F};

    constexpr bool contains(physics::Vector3 point, float tolerance = 0.001F) const noexcept {
        return point.x >= minimum.x - tolerance && point.x <= maximum.x + tolerance
            && point.y >= minimum.y - tolerance && point.y <= maximum.y + tolerance
            && point.z >= minimum.z - tolerance && point.z <= maximum.z + tolerance;
    }
};

/// Definição de uma caixa estática orientada no mundo.
struct StaticBox {
    std::string name{};
    physics::Vector3 position{};
    physics::Vector3 halfExtent{1.0F, 1.0F, 1.0F};
    physics::Quaternion rotation{physics::Quaternion::identity()};
    std::string materialName{};
    float red{1.0F};
    float green{1.0F};
    float blue{1.0F};
};

/// Definição de rampa contínua com subida e inclinação angular.
struct StaticRamp {
    std::string name{};
    physics::Vector3 baseCenter{};
    float width{4.0F};
    float length{8.0F};
    float height{3.0F};
    physics::Vector3 direction{0.0F, 0.0F, -1.0F}; // Vetor normalizado no plano XZ
    std::string materialName{};
    float red{1.0F};
    float green{1.0F};
    float blue{1.0F};

    /// Ângulo de inclinação em graus.
    float slopeAngleDegrees() const noexcept {
        return std::atan2(height, length) * (180.0F / 3.14159265F);
    }

    /// Ponto central da caixa da rampa.
    physics::Vector3 center() const noexcept {
        return {
            baseCenter.x + direction.x * (length * 0.5F),
            baseCenter.y + height * 0.5F,
            baseCenter.z + direction.z * (length * 0.5F)
        };
    }

    /// Comprimento diagonal da face inclinada.
    float surfaceLength() const noexcept {
        return std::sqrt(length * length + height * height);
    }
};

/// Definição de escada segmentada em degraus individuais.
struct StaircaseDefinition {
    std::string name{};
    physics::Vector3 bottomStart{};
    float stepWidth{3.0F};
    float stepHeight{0.25F};
    float stepDepth{0.35F};
    std::size_t stepCount{10};
    physics::Vector3 direction{0.0F, 0.0F, -1.0F}; // Direção de subida no plano XZ
    std::string materialName{};
    float red{1.0F};
    float green{1.0F};
    float blue{1.0F};

    /// Gera caixas estáticas correspondentes a cada degrau individual.
    std::vector<StaticBox> generateStepBoxes() const {
        std::vector<StaticBox> boxes;
        boxes.reserve(stepCount);
        for (std::size_t i = 0; i < stepCount; ++i) {
            const float progress = static_cast<float>(i);
            const float currentHeight = (progress + 1.0F) * stepHeight;
            const physics::Vector3 stepCenter{
                bottomStart.x + direction.x * (progress + 0.5F) * stepDepth,
                bottomStart.y + currentHeight * 0.5F,
                bottomStart.z + direction.z * (progress + 0.5F) * stepDepth
            };
            const physics::Vector3 halfExtent{
                std::abs(direction.z) > 0.5F ? (stepWidth * 0.5F) : (stepDepth * 0.5F),
                currentHeight * 0.5F,
                std::abs(direction.z) > 0.5F ? (stepDepth * 0.5F) : (stepWidth * 0.5F)
            };
            boxes.push_back({
                name + "_step_" + std::to_string(i),
                stepCenter,
                halfExtent,
                physics::Quaternion::identity(),
                materialName,
                red,
                green,
                blue
            });
        }
        return boxes;
    }
};

/// Definição de escada vertical (ladder / escada de marinheiro).
struct LadderDefinition {
    std::string name{};
    physics::Vector3 bottomCenter{};
    float height{6.0F};
    float width{1.2F};
    float triggerDepth{0.7F};
    physics::Vector3 outwardNormal{0.0F, 0.0F, 1.0F}; // Normal voltada para o jogador
    std::string materialName{};
    float red{1.0F};
    float green{1.0F};
    float blue{1.0F};

    /// Testa se um ponto está dentro do volume de engate da escada vertical.
    bool contains(physics::Vector3 point, float tolerance = 0.2F) const noexcept {
        const float halfW = (width * 0.5F) + tolerance;
        const float minH = bottomCenter.y - tolerance;
        const float maxH = bottomCenter.y + height + tolerance;
        if (point.y < minH || point.y > maxH) {
            return false;
        }

        const float dx = point.x - bottomCenter.x;
        const float dz = point.z - bottomCenter.z;
        const float normalDist = dx * outwardNormal.x + dz * outwardNormal.z;
        const float lateralDist = dx * (-outwardNormal.z) + dz * outwardNormal.x;

        return std::abs(lateralDist) <= halfW
            && normalDist >= -tolerance
            && normalDist <= (triggerDepth + tolerance);
    }
};

/// Definição genérica de spawn de entidades (jogadores, npcs, itens, gatilhos, luzes).
struct EntitySpawnDefinition {
    std::string name{};
    std::string type{}; // ex: "player_spawn", "npc", "pickup", "light"
    physics::Vector3 position{};
    physics::Quaternion rotation{physics::Quaternion::identity()};
    std::unordered_map<std::string, std::string> properties{};
};

/// Definição de malha poligonal arbitrária para brushes convexos ou recortados do TrenchBroom.
struct StaticPolygonMesh {
    std::string name{};
    std::string materialName{"NimboWallMaterial"};
    float red{1.0F};
    float green{1.0F};
    float blue{1.0F};
    std::vector<physics::Vector3> vertices{};
    std::vector<unsigned short> indices{};
    std::vector<physics::Vector3> normals{};
    physics::Vector3 aabbMin{};
    physics::Vector3 aabbMax{};
};

/// Definição declarativa genérica de um mapa da engine Nimbo.
struct MapDefinition {
    std::string name{"DefaultMap"};
    MapBounds bounds{};
    std::vector<StaticBox> staticBoxes{};
    std::vector<StaticPolygonMesh> customMeshes{};
    std::vector<StaticRamp> ramps{};
    std::vector<StaircaseDefinition> staircases{};
    std::vector<LadderDefinition> ladders{};
    std::vector<EntitySpawnDefinition> entities{};
    std::unordered_map<std::string, std::string> customProperties{};

    /// Agrega todas as caixas estáticas de piso, paredes, malhas customizadas e degraus de escada.
    std::vector<StaticBox> allCollisionBoxes() const {
        std::vector<StaticBox> result = staticBoxes;
        for (const auto& staircase : staircases) {
            auto steps = staircase.generateStepBoxes();
            result.insert(result.end(), steps.begin(), steps.end());
        }
        for (const auto& mesh : customMeshes) {
            StaticBox b;
            b.name = mesh.name;
            b.position = {
                (mesh.aabbMin.x + mesh.aabbMax.x) * 0.5F,
                (mesh.aabbMin.y + mesh.aabbMax.y) * 0.5F,
                (mesh.aabbMin.z + mesh.aabbMax.z) * 0.5F
            };
            b.halfExtent = {
                std::max((mesh.aabbMax.x - mesh.aabbMin.x) * 0.5F, 0.05F),
                std::max((mesh.aabbMax.y - mesh.aabbMin.y) * 0.5F, 0.05F),
                std::max((mesh.aabbMax.z - mesh.aabbMin.z) * 0.5F, 0.05F)
            };
            b.rotation = physics::Quaternion::identity();
            b.materialName = mesh.materialName;
            b.red = mesh.red;
            b.green = mesh.green;
            b.blue = mesh.blue;
            result.push_back(b);
        }
        return result;
    }
};

} // namespace nimbo::world
