/** @file
 * @brief Carregamento e serialização JSON de mapas e conversão de coordenadas/quaternions. */
#include "nimbo/world/MapLoader.h"
#include "nimbo/core/Logger.h"

#include <nlohmann/json.hpp>

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace nimbo::world {

namespace {

using json = nlohmann::json;

physics::Vector3 parseVector3(const json& j, const physics::Vector3& defaultValue = {}) {
    if (j.is_null()) {
        return defaultValue;
    }
    if (j.is_array() && j.size() >= 3) {
        return {j[0].get<float>(), j[1].get<float>(), j[2].get<float>()};
    }
    if (j.is_object()) {
        return {
            j.value("x", defaultValue.x),
            j.value("y", defaultValue.y),
            j.value("z", defaultValue.z)};
    }
    return defaultValue;
}

json serializeVector3(const physics::Vector3& v) {
    return json::array({v.x, v.y, v.z});
}

physics::Quaternion parseQuaternion(const json& j, const physics::Quaternion& defaultValue = physics::Quaternion::identity()) {
    if (j.is_null()) {
        return defaultValue;
    }
    if (j.is_array() && j.size() >= 4) {
        const float c0 = j[0].get<float>();
        const float c1 = j[1].get<float>();
        const float c2 = j[2].get<float>();
        const float c3 = j[3].get<float>();
        // Suporte a compatibilidade para [1, 0, 0, 0] legado de identidade (ordem [w, x, y, z])
        if (c0 == 1.0F && c1 == 0.0F && c2 == 0.0F && c3 == 0.0F) {
            return physics::Quaternion::identity();
        }
        // Padrão canônico da engine e de glTF: [x, y, z, w]
        return {c0, c1, c2, c3};
    }
    if (j.is_object()) {
        return {
            j.value("x", defaultValue.x),
            j.value("y", defaultValue.y),
            j.value("z", defaultValue.z),
            j.value("w", defaultValue.w)};
    }
    return defaultValue;
}

json serializeQuaternion(const physics::Quaternion& q) {
    return json::array({q.x, q.y, q.z, q.w});
}

} // namespace

MapDefinition MapLoader::loadFromJsonString(std::string_view jsonContent) {
    json j;
    try {
        j = json::parse(jsonContent);
    } catch (const json::parse_error& e) {
        throw std::runtime_error(std::string("MapLoader: erro ao processar JSON: ") + e.what());
    }

    if (!j.is_object()) {
        throw std::runtime_error("MapLoader: o elemento raiz do JSON deve ser um objeto");
    }

    MapDefinition map;
    map.name = j.value("name", "UnnamedMap");

    // Bounds
    if (j.contains("bounds") && j["bounds"].is_object()) {
        const auto& b = j["bounds"];
        map.bounds.minimum = parseVector3(b.value("min", json::array({-40.0F, 0.0F, -40.0F})));
        map.bounds.maximum = parseVector3(b.value("max", json::array({40.0F, 15.0F, 40.0F})));
    }

    // Static Boxes
    if (j.contains("staticBoxes") && j["staticBoxes"].is_array()) {
        for (const auto& boxJson : j["staticBoxes"]) {
            StaticBox box;
            box.name = boxJson.value("name", "Box");
            box.position = parseVector3(boxJson.value("position", json::array({0.0F, 0.0F, 0.0F})));
            box.halfExtent = parseVector3(boxJson.value("halfExtent", json::array({1.0F, 1.0F, 1.0F})));
            box.rotation = parseQuaternion(boxJson.value("rotation", json::array({0.0F, 0.0F, 0.0F, 1.0F})));
            box.materialName = boxJson.value("material", "");

            if (boxJson.contains("color") && boxJson["color"].is_array() && boxJson["color"].size() >= 3) {
                box.red = boxJson["color"][0].get<float>();
                box.green = boxJson["color"][1].get<float>();
                box.blue = boxJson["color"][2].get<float>();
            }
            map.staticBoxes.push_back(box);
        }
    }

    // Ramps
    if (j.contains("ramps") && j["ramps"].is_array()) {
        for (const auto& rampJson : j["ramps"]) {
            StaticRamp ramp;
            ramp.name = rampJson.value("name", "Ramp");
            ramp.baseCenter = parseVector3(rampJson.value("baseCenter", json::array({0.0F, 0.0F, 0.0F})));
            ramp.width = rampJson.value("width", 4.0F);
            ramp.length = rampJson.value("length", 8.0F);
            ramp.height = rampJson.value("height", 3.0F);
            ramp.direction = parseVector3(rampJson.value("direction", json::array({0.0F, 0.0F, -1.0F})));
            ramp.materialName = rampJson.value("material", "");

            if (rampJson.contains("color") && rampJson["color"].is_array() && rampJson["color"].size() >= 3) {
                ramp.red = rampJson["color"][0].get<float>();
                ramp.green = rampJson["color"][1].get<float>();
                ramp.blue = rampJson["color"][2].get<float>();
            }
            map.ramps.push_back(ramp);
        }
    }

    // Staircases
    if (j.contains("staircases") && j["staircases"].is_array()) {
        for (const auto& stairJson : j["staircases"]) {
            StaircaseDefinition stair;
            stair.name = stairJson.value("name", "Staircase");
            stair.bottomStart = parseVector3(stairJson.value("bottomStart", json::array({0.0F, 0.0F, 0.0F})));
            stair.stepWidth = stairJson.value("stepWidth", 3.0F);
            stair.stepHeight = stairJson.value("stepHeight", 0.25F);
            stair.stepDepth = stairJson.value("stepDepth", 0.35F);
            stair.stepCount = stairJson.value("stepCount", 10ULL);
            stair.direction = parseVector3(stairJson.value("direction", json::array({0.0F, 0.0F, -1.0F})));
            stair.materialName = stairJson.value("material", "");

            if (stairJson.contains("color") && stairJson["color"].is_array() && stairJson["color"].size() >= 3) {
                stair.red = stairJson["color"][0].get<float>();
                stair.green = stairJson["color"][1].get<float>();
                stair.blue = stairJson["color"][2].get<float>();
            }
            map.staircases.push_back(stair);
        }
    }

    // Ladders
    if (j.contains("ladders") && j["ladders"].is_array()) {
        for (const auto& ladderJson : j["ladders"]) {
            LadderDefinition ladder;
            ladder.name = ladderJson.value("name", "Ladder");
            ladder.bottomCenter = parseVector3(ladderJson.value("bottomCenter", json::array({0.0F, 0.0F, 0.0F})));
            ladder.height = ladderJson.value("height", 6.0F);
            ladder.width = ladderJson.value("width", 1.2F);
            ladder.triggerDepth = ladderJson.value("triggerDepth", 0.7F);
            ladder.outwardNormal = parseVector3(ladderJson.value("outwardNormal", json::array({0.0F, 0.0F, 1.0F})));
            ladder.materialName = ladderJson.value("material", "");

            if (ladderJson.contains("color") && ladderJson["color"].is_array() && ladderJson["color"].size() >= 3) {
                ladder.red = ladderJson["color"][0].get<float>();
                ladder.green = ladderJson["color"][1].get<float>();
                ladder.blue = ladderJson["color"][2].get<float>();
            }
            map.ladders.push_back(ladder);
        }
    }

    // Generic Entities
    if (j.contains("entities") && j["entities"].is_array()) {
        for (const auto& entityJson : j["entities"]) {
            EntitySpawnDefinition entity;
            entity.name = entityJson.value("name", "Entity");
            entity.type = entityJson.value("type", "generic");
            entity.position = parseVector3(entityJson.value("position", json::array({0.0F, 0.0F, 0.0F})));
            entity.rotation = parseQuaternion(entityJson.value("rotation", json::array({0.0F, 0.0F, 0.0F, 1.0F})));

            if (entityJson.contains("properties") && entityJson["properties"].is_object()) {
                for (auto it = entityJson["properties"].begin(); it != entityJson["properties"].end(); ++it) {
                    if (it.value().is_string()) {
                        entity.properties[it.key()] = it.value().get<std::string>();
                    } else {
                        entity.properties[it.key()] = it.value().dump();
                    }
                }
            }
            map.entities.push_back(entity);
        }
    }

    // Custom Properties
    if (j.contains("customProperties") && j["customProperties"].is_object()) {
        for (auto it = j["customProperties"].begin(); it != j["customProperties"].end(); ++it) {
            if (it.value().is_string()) {
                map.customProperties[it.key()] = it.value().get<std::string>();
            } else {
                map.customProperties[it.key()] = it.value().dump();
            }
        }
    }

    return map;
}

MapDefinition MapLoader::loadFromMapString(
    std::string_view mapText,
    const TrenchBroomConfig& config) {
    return MapFormatTrenchBroom::importFromMapString(mapText, config);
}

MapDefinition MapLoader::loadFromFile(
    const std::filesystem::path& pathOrUri,
    const core::IAssetManager* assetManager) {

    const auto uriString = pathOrUri.string();
    std::string fileContent;

    if (assetManager != nullptr) {
        fileContent = assetManager->readTextFile(uriString);
    } else {
        auto& defaultMgr = core::AssetManager::defaultManager();
        if (uriString.find("://") != std::string::npos || defaultMgr.fileExists(uriString)) {
            fileContent = defaultMgr.readTextFile(uriString);
        } else {
            std::ifstream file(pathOrUri, std::ios::in | std::ios::binary);
            if (!file.is_open()) {
                throw std::runtime_error("MapLoader: não foi possível abrir o arquivo: " + pathOrUri.string());
            }
            std::ostringstream ss;
            ss << file.rdbuf();
            fileContent = ss.str();
        }
    }

    const auto ext = pathOrUri.extension().string();
    if (ext == ".map") {
        return loadFromMapString(fileContent);
    }

    // Heurística caso a extensão seja genérica ou não fornecida
    const std::size_t firstChar = fileContent.find_first_not_of(" \t\r\n");
    if (firstChar != std::string::npos && fileContent[firstChar] == '/') {
        return loadFromMapString(fileContent);
    }
    if (fileContent.find("\"classname\"") != std::string::npos && fileContent.find("\"worldspawn\"") != std::string::npos) {
        return loadFromMapString(fileContent);
    }

    return loadFromJsonString(fileContent);
}

std::string MapLoader::saveToJsonString(const MapDefinition& map, int indent) {
    json j;
    j["name"] = map.name;
    j["bounds"] = {
        {"min", serializeVector3(map.bounds.minimum)},
        {"max", serializeVector3(map.bounds.maximum)}
    };

    // Static Boxes
    auto boxesArray = json::array();
    for (const auto& box : map.staticBoxes) {
        boxesArray.push_back({
            {"name", box.name},
            {"position", serializeVector3(box.position)},
            {"halfExtent", serializeVector3(box.halfExtent)},
            {"rotation", serializeQuaternion(box.rotation)},
            {"material", box.materialName},
            {"color", json::array({box.red, box.green, box.blue})}
        });
    }
    j["staticBoxes"] = boxesArray;

    // Ramps
    auto rampsArray = json::array();
    for (const auto& ramp : map.ramps) {
        rampsArray.push_back({
            {"name", ramp.name},
            {"baseCenter", serializeVector3(ramp.baseCenter)},
            {"width", ramp.width},
            {"length", ramp.length},
            {"height", ramp.height},
            {"direction", serializeVector3(ramp.direction)},
            {"material", ramp.materialName},
            {"color", json::array({ramp.red, ramp.green, ramp.blue})}
        });
    }
    j["ramps"] = rampsArray;

    // Staircases
    auto stairsArray = json::array();
    for (const auto& stair : map.staircases) {
        stairsArray.push_back({
            {"name", stair.name},
            {"bottomStart", serializeVector3(stair.bottomStart)},
            {"stepWidth", stair.stepWidth},
            {"stepHeight", stair.stepHeight},
            {"stepDepth", stair.stepDepth},
            {"stepCount", stair.stepCount},
            {"direction", serializeVector3(stair.direction)},
            {"material", stair.materialName},
            {"color", json::array({stair.red, stair.green, stair.blue})}
        });
    }
    j["staircases"] = stairsArray;

    // Ladders
    auto laddersArray = json::array();
    for (const auto& ladder : map.ladders) {
        laddersArray.push_back({
            {"name", ladder.name},
            {"bottomCenter", serializeVector3(ladder.bottomCenter)},
            {"height", ladder.height},
            {"width", ladder.width},
            {"triggerDepth", ladder.triggerDepth},
            {"outwardNormal", serializeVector3(ladder.outwardNormal)},
            {"material", ladder.materialName},
            {"color", json::array({ladder.red, ladder.green, ladder.blue})}
        });
    }
    j["ladders"] = laddersArray;

    // Entities
    auto entitiesArray = json::array();
    for (const auto& entity : map.entities) {
        json entityJson;
        entityJson["name"] = entity.name;
        entityJson["type"] = entity.type;
        entityJson["position"] = serializeVector3(entity.position);
        entityJson["rotation"] = serializeQuaternion(entity.rotation);
        entityJson["properties"] = entity.properties;
        entitiesArray.push_back(entityJson);
    }
    j["entities"] = entitiesArray;

    // Custom Properties
    if (!map.customProperties.empty()) {
        j["customProperties"] = map.customProperties;
    }

    return j.dump(indent);
}

bool MapLoader::saveToFile(const MapDefinition& map, const std::filesystem::path& outputPath) {
    std::ofstream file(outputPath, std::ios::out | std::ios::trunc | std::ios::binary);
    if (!file.is_open()) {
        return false;
    }
    const auto content = saveToJsonString(map);
    file.write(content.data(), static_cast<std::streamsize>(content.size()));
    return file.good();
}

std::string MapLoader::saveToMapString(
    const MapDefinition& map,
    const TrenchBroomConfig& config) {
    return MapFormatTrenchBroom::exportToMapString(map, config);
}

bool MapLoader::saveToMapFile(
    const MapDefinition& map,
    const std::filesystem::path& outputPath,
    const TrenchBroomConfig& config) {
    std::ofstream file(outputPath, std::ios::out | std::ios::trunc | std::ios::binary);
    if (!file.is_open()) {
        return false;
    }
    const auto content = saveToMapString(map, config);
    file.write(content.data(), static_cast<std::streamsize>(content.size()));
    return file.good();
}

} // namespace nimbo::world
