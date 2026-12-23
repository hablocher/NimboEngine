#pragma once

#include "nimbo/world/MapDefinition.h"

#include <cmath>
#include <string>
#include <utility>

namespace nimbo::world {

/// Construtor fluente e ergonômico para criação programática e procedural de mapas.
class MapBuilder {
public:
    explicit MapBuilder(std::string name = "ProceduralMap", MapBounds bounds = {}) {
        map_.name = std::move(name);
        map_.bounds = bounds;
    }

    /// Cria automaticamente piso nivelado e as 4 paredes perimetrais ao redor dos limites do mapa.
    MapBuilder& addEnclosingRoom(
        float wallHeight = 4.0F,
        float wallThickness = 0.2F,
        std::string floorMaterial = "NimboFloorMaterial",
        std::string wallMaterial = "NimboWallMaterial") {
        const float halfWidth = (map_.bounds.maximum.x - map_.bounds.minimum.x) * 0.5F;
        const float halfDepth = (map_.bounds.maximum.z - map_.bounds.minimum.z) * 0.5F;
        const float centerX = (map_.bounds.minimum.x + map_.bounds.maximum.x) * 0.5F;
        const float centerZ = (map_.bounds.minimum.z + map_.bounds.maximum.z) * 0.5F;
        const float floorY = map_.bounds.minimum.y;

        // Piso
        map_.staticBoxes.push_back({
            "floor",
            {centerX, floorY - 0.2F, centerZ},
            {halfWidth, 0.2F, halfDepth},
            physics::Quaternion::identity(),
            std::move(floorMaterial),
            0.06F, 0.07F, 0.09F
        });

        // 4 Paredes (Norte, Sul, Oeste, Leste)
        const float halfWallH = wallHeight * 0.5F;
        const float wallCenterY = floorY + halfWallH;
        const float halfThick = wallThickness * 0.5F;

        // Norte (Z mínimo)
        map_.staticBoxes.push_back({
            "north-wall",
            {centerX, wallCenterY, map_.bounds.minimum.z},
            {halfWidth, halfWallH, halfThick},
            physics::Quaternion::identity(),
            wallMaterial,
            0.15F, 0.18F, 0.22F
        });

        // Sul (Z máximo)
        map_.staticBoxes.push_back({
            "south-wall",
            {centerX, wallCenterY, map_.bounds.maximum.z},
            {halfWidth, halfWallH, halfThick},
            physics::Quaternion::identity(),
            wallMaterial,
            0.15F, 0.18F, 0.22F
        });

        // Oeste (X mínimo)
        map_.staticBoxes.push_back({
            "west-wall",
            {map_.bounds.minimum.x, wallCenterY, centerZ},
            {halfThick, halfWallH, halfDepth},
            physics::Quaternion::identity(),
            wallMaterial,
            0.15F, 0.18F, 0.22F
        });

        // Leste (X máximo)
        map_.staticBoxes.push_back({
            "east-wall",
            {map_.bounds.maximum.x, wallCenterY, centerZ},
            {halfThick, halfWallH, halfDepth},
            physics::Quaternion::identity(),
            std::move(wallMaterial),
            0.15F, 0.18F, 0.22F
        });

        return *this;
    }

    MapBuilder& addBox(StaticBox box) {
        map_.staticBoxes.push_back(std::move(box));
        return *this;
    }

    MapBuilder& addRamp(StaticRamp ramp, bool generateSurfaceBox = true) {
        if (generateSurfaceBox) {
            const float rampAngle = std::atan2(ramp.height, ramp.length);
            const float sinHalf = std::sin(rampAngle * 0.5F);
            const float cosHalf = std::cos(rampAngle * 0.5F);
            const float rampDiagHalf = ramp.surfaceLength() * 0.5F;
            const auto c = ramp.center();

            map_.staticBoxes.push_back({
                ramp.name + "-surface",
                {c.x, c.y, c.z},
                {ramp.width * 0.5F, 0.1F, rampDiagHalf},
                {sinHalf, 0.0F, 0.0F, cosHalf},
                ramp.materialName.empty() ? "NimboRampMaterial" : ramp.materialName,
                ramp.red, ramp.green, ramp.blue
            });
        }
        map_.ramps.push_back(std::move(ramp));
        return *this;
    }

    MapBuilder& addStaircase(StaircaseDefinition staircase) {
        map_.staircases.push_back(std::move(staircase));
        return *this;
    }

    MapBuilder& addLadder(LadderDefinition ladder) {
        map_.ladders.push_back(std::move(ladder));
        return *this;
    }

    MapDefinition build() {
        return std::move(map_);
    }

private:
    MapDefinition map_{};
};

} // namespace nimbo::world
