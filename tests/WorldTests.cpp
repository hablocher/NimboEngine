#include "nimbo/core/AssetManager.h"
#include "nimbo/world/MapDefinition.h"
#include "nimbo/world/MapLoader.h"
#include "nimbo/world/MapSceneBuilder.h"
#include "nimbo/world/EntityFactoryRegistry.h"
#include "nimbo/renderer/IScene.h"

#include <filesystem>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

void testMapJsonParsing() {
    constexpr std::string_view kJson = R"({
        "name": "GenericTestMap",
        "bounds": {
            "min": [-30.0, 0.0, -30.0],
            "max": [30.0, 10.0, 30.0]
        },
        "customProperties": {
            "theme": "industrial",
            "gravity": "-9.81"
        },
        "staticBoxes": [
            {
                "name": "floor",
                "position": [0.0, -0.2, 0.0],
                "halfExtent": [30.0, 0.2, 30.0],
                "rotation": [0.0, 0.0, 0.0, 1.0],
                "material": "BasicFloor",
                "color": [0.1, 0.2, 0.3]
            }
        ],
        "ramps": [
            {
                "name": "ramp1",
                "baseCenter": [5.0, 0.0, 0.0],
                "width": 3.0,
                "length": 6.0,
                "height": 2.0,
                "direction": [0.0, 0.0, -1.0],
                "material": "RampMat",
                "color": [0.8, 0.4, 0.1]
            }
        ],
        "staircases": [
            {
                "name": "stair1",
                "bottomStart": [-5.0, 0.0, 0.0],
                "stepWidth": 2.5,
                "stepHeight": 0.2,
                "stepDepth": 0.3,
                "stepCount": 5,
                "direction": [0.0, 0.0, -1.0],
                "material": "StairMat",
                "color": [0.5, 0.5, 0.5]
            }
        ],
        "ladders": [
            {
                "name": "ladder1",
                "bottomCenter": [0.0, 0.0, -10.0],
                "height": 5.0,
                "width": 1.0,
                "triggerDepth": 0.6,
                "outwardNormal": [0.0, 0.0, 1.0],
                "material": "LadderMat",
                "color": [0.9, 0.8, 0.2]
            }
        ],
        "entities": [
            {
                "name": "SpawnPointA",
                "type": "player_spawn",
                "position": [0.0, 1.0, 4.0],
                "rotation": [0.0, 0.0, 0.0, 1.0],
                "properties": {
                    "team": "red"
                }
            },
            {
                "name": "TargetDummy",
                "type": "npc_spawner",
                "position": [2.0, 0.0, -5.0],
                "rotation": [0.0, 0.0, 0.0, 1.0],
                "properties": {
                    "health": "100"
                }
            }
        ]
    })";

    const auto map = nimbo::world::MapLoader::loadFromJsonString(kJson);

    expect(map.name == "GenericTestMap", "map name must match");
    expect(map.bounds.minimum.x == -30.0F, "bounds min.x must match");
    expect(map.bounds.maximum.z == 30.0F, "bounds max.z must match");
    expect(map.customProperties.at("theme") == "industrial", "custom property theme must match");

    expect(map.staticBoxes.size() == 1, "staticBoxes size must be 1");
    expect(map.staticBoxes[0].name == "floor", "box name must match");
    expect(map.staticBoxes[0].materialName == "BasicFloor", "material must match");
    expect(map.staticBoxes[0].red == 0.1F, "color red must match");

    expect(map.ramps.size() == 1, "ramps size must be 1");
    expect(map.ramps[0].length == 6.0F, "ramp length must match");

    expect(map.staircases.size() == 1, "staircases size must be 1");
    expect(map.staircases[0].stepCount == 5, "stepCount must match");
    const auto steps = map.staircases[0].generateStepBoxes();
    expect(steps.size() == 5, "staircase must generate 5 step boxes");

    expect(map.ladders.size() == 1, "ladders size must be 1");
    expect(map.ladders[0].height == 5.0F, "ladder height must match");

    expect(map.entities.size() == 2, "entities size must be 2");
    expect(map.entities[0].type == "player_spawn", "first entity type must match");
    expect(map.entities[0].properties.at("team") == "red", "entity property must match");
    expect(map.entities[1].type == "npc_spawner", "second entity type must match");

    // Test round-trip serialization
    const std::string serialized = nimbo::world::MapLoader::saveToJsonString(map);
    const auto reloaded = nimbo::world::MapLoader::loadFromJsonString(serialized);
    expect(reloaded.name == map.name, "round-trip map name must match");
    expect(reloaded.staticBoxes.size() == map.staticBoxes.size(), "round-trip staticBoxes count must match");
    expect(reloaded.ramps.size() == map.ramps.size(), "round-trip ramps count must match");
    expect(reloaded.ladders.size() == map.ladders.size(), "round-trip ladders count must match");
    expect(reloaded.entities.size() == map.entities.size(), "round-trip entities count must match");
    expect(reloaded.customProperties.at("theme") == "industrial", "round-trip custom property must match");
}

void testErrorHandling() {
    bool caughtParseError = false;
    try {
        nimbo::world::MapLoader::loadFromJsonString("invalid json content { [");
    } catch (const std::exception&) {
        caughtParseError = true;
    }
    expect(caughtParseError, "must throw exception on malformed json");

    bool caughtNonObjectError = false;
    try {
        nimbo::world::MapLoader::loadFromJsonString("[1, 2, 3]");
    } catch (const std::exception&) {
        caughtNonObjectError = true;
    }
    expect(caughtNonObjectError, "must throw exception when json root is not an object");
}

void testFileSaveAndLoad() {
    const auto tempFile = std::filesystem::temp_directory_path() / "nimbo_test_map.json";

    nimbo::world::MapDefinition original;
    original.name = "FileSaveTest";
    original.staticBoxes.push_back({
        "BoxA", {1.0F, 2.0F, 3.0F}, {0.5F, 0.5F, 0.5F}
    });

    const bool saved = nimbo::world::MapLoader::saveToFile(original, tempFile);
    expect(saved, "MapLoader::saveToFile should return true");

    const auto loaded = nimbo::world::MapLoader::loadFromFile(tempFile);
    expect(loaded.name == "FileSaveTest", "loaded map name must match");
    expect(loaded.staticBoxes.size() == 1, "loaded staticBoxes count must match");

    std::filesystem::remove(tempFile);
}

void testEntityFactoryRegistry() {
    using namespace nimbo::world;

    EntityFactoryRegistry registry;
    expect(!registry.hasFactory("player_spawn"), "must start without factories");

    int playerSpawns = 0;
    int npcSpawns = 0;

    registry.registerFactory("player_spawn", [&](const EntitySpawnDefinition& def) {
        expect(def.type == "player_spawn", "spawned entity type must match");
        ++playerSpawns;
    });

    registry.registerFactory("npc", [&](const EntitySpawnDefinition& def) {
        expect(def.type == "npc", "spawned entity type must match");
        ++npcSpawns;
    });

    expect(registry.hasFactory("player_spawn"), "player_spawn factory must be registered");
    expect(registry.hasFactory("npc"), "npc factory must be registered");
    expect(!registry.hasFactory("pickup"), "pickup factory must not be registered");

    MapDefinition map;
    map.entities.push_back({"Player1", "player_spawn", {0.0F, 0.0F, 0.0F}});
    map.entities.push_back({"Enemy1", "npc", {5.0F, 0.0F, -10.0F}});
    map.entities.push_back({"Enemy2", "npc", {-5.0F, 0.0F, -10.0F}});
    map.entities.push_back({"HealthPack", "pickup", {0.0F, 0.0F, 0.0F}}); // Sem fábrica

    const std::size_t spawned = registry.spawnAll(map);
    expect(spawned == 3, "must spawn 3 entities with registered factories");
    expect(playerSpawns == 1, "must invoke player_spawn factory once");
    expect(npcSpawns == 2, "must invoke npc factory twice");

    registry.unregisterFactory("npc");
    expect(!registry.hasFactory("npc"), "npc factory must be unregistered");

    registry.clear();
    expect(!registry.hasFactory("player_spawn"), "registry clear must remove all factories");
}

class DummySceneObject final : public nimbo::renderer::ISceneObject {
public:
    void setMaterialName(std::string_view) override {}
    void setCastShadows(bool) override {}
    void setVisible(bool) override {}
};

class DummySceneNode final : public nimbo::renderer::ISceneNode {
public:
    void setPosition(nimbo::physics::Vector3 pos) override { pos_ = pos; }
    void setPosition(float x, float y, float z) override { pos_ = {x, y, z}; }
    nimbo::physics::Vector3 position() const override { return pos_; }

    void setOrientation(nimbo::physics::Quaternion) override {}
    void setOrientation(float, float, float) override {}

    void setScale(nimbo::physics::Vector3 s) override { scale_ = s; }
    void setScale(float x, float y, float z) override { scale_ = {x, y, z}; }

    void setVisible(bool) override {}
    void attachObject(nimbo::renderer::ISceneObject*) override {}
    void lookAt(nimbo::physics::Vector3) override {}

    nimbo::renderer::ISceneNode* createChildNode(std::string_view) override {
        children_.push_back(std::make_unique<DummySceneNode>());
        return children_.back().get();
    }

private:
    nimbo::physics::Vector3 pos_{};
    nimbo::physics::Vector3 scale_{1.0F, 1.0F, 1.0F};
    std::vector<std::unique_ptr<DummySceneNode>> children_;
};

class DummyScene final : public nimbo::renderer::IScene {
public:
    DummyScene() : root_(std::make_unique<DummySceneNode>()) {}

    nimbo::renderer::ISceneNode* rootNode() override { return root_.get(); }
    nimbo::renderer::ICamera* createCamera(std::string_view) override { return nullptr; }

    void createMaterial(std::string_view, nimbo::renderer::Color, bool) override {}
    nimbo::renderer::ISceneObject* createCubeMesh(std::string_view, std::string_view, nimbo::renderer::Color) override {
        objects_.push_back(std::make_unique<DummySceneObject>());
        return objects_.back().get();
    }

    nimbo::renderer::IParticleSystem* createParticleSystem(
        std::string_view, std::size_t, std::string_view, float, float, float, float, float, float, float, nimbo::renderer::Color) override {
        return nullptr;
    }

    void setAmbientLight(nimbo::renderer::Color) override {}
    void createDirectionalLight(std::string_view, nimbo::physics::Vector3) override {}
    void setBackgroundColor(nimbo::renderer::Color) override {}

private:
    std::unique_ptr<DummySceneNode> root_;
    std::vector<std::unique_ptr<DummySceneObject>> objects_;
};

void testMapSceneBuilder() {
    using namespace nimbo::world;

    MapDefinition testMap;
    testMap.name = "TestSceneBuilderMap";
    testMap.bounds = {{-20.0F, 0.0F, -20.0F}, {20.0F, 10.0F, 20.0F}};
    testMap.staticBoxes.push_back({
        "floor", {0.0F, -0.2F, 0.0F}, {20.0F, 0.2F, 20.0F},
        nimbo::physics::Quaternion::identity(), "FloorMat", 0.1F, 0.1F, 0.1F
    });
    testMap.staticBoxes.push_back({
        "obstacle", {0.0F, 1.5F, -10.0F}, {5.0F, 1.5F, 0.5F},
        nimbo::physics::Quaternion::identity(), "WallMat", 0.2F, 0.2F, 0.2F
    });
    testMap.ramps.push_back({
        "ramp", {0.0F, 0.0F, 0.0F}, 3.0F, 6.0F, 2.0F, {0.0F, 0.0F, -1.0F}
    });
    testMap.ladders.push_back({
        "ladder", {0.0F, 0.0F, -5.0F}, 5.0F, 1.2F, 0.6F, {0.0F, 0.0F, 1.0F}
    });

    DummyScene dummyScene;
    auto built = MapSceneBuilder::build(testMap, dummyScene, nullptr);
    expect(!built.nodes.empty(), "MapSceneBuilder must produce scene nodes");
    expect(!built.objects.empty(), "MapSceneBuilder must produce scene objects");
    expect(!built.traversalBoxes.empty(), "MapSceneBuilder must produce traversal boxes");
    expect(!built.traversalRamps.empty(), "MapSceneBuilder must produce traversal ramps");
    expect(!built.traversalLadders.empty(), "MapSceneBuilder must produce traversal ladders");
}

void testTrenchBroomRoundtrip() {
    using namespace nimbo::world;
    using namespace nimbo::physics;

    // 1. Teste de coordenadas
    const Vector3 originalPos{10.0F, 2.5F, -15.0F};
    const Vector3 tbPos = MapFormatTrenchBroom::toTrenchBroomCoords(originalPos, 32.0F);
    expect(tbPos.x == 320.0F, "TB X must be x * 32");
    expect(tbPos.y == 480.0F, "TB Y must be -z * 32");
    expect(tbPos.z == 80.0F, "TB Z must be y * 32");

    const Vector3 restoredPos = MapFormatTrenchBroom::toNimboCoords(tbPos, 32.0F);
    expect(std::abs(restoredPos.x - originalPos.x) < 0.001F, "Restored X matches");
    expect(std::abs(restoredPos.y - originalPos.y) < 0.001F, "Restored Y matches");
    expect(std::abs(restoredPos.z - originalPos.z) < 0.001F, "Restored Z matches");

    // 2. Teste de export/import de mapa completo
    MapDefinition map;
    map.name = "TrenchBroomArena";
    map.customProperties["arena_mode"] = "deathmatch";

    StaticBox floorBox;
    floorBox.name = "main-floor";
    floorBox.position = {0.0F, -0.5F, 0.0F};
    floorBox.halfExtent = {20.0F, 0.5F, 20.0F};
    floorBox.materialName = "NimboFloorMaterial";
    floorBox.red = 0.06F;
    floorBox.green = 0.07F;
    floorBox.blue = 0.09F;
    map.staticBoxes.push_back(floorBox);

    StaticBox wallBox;
    wallBox.name = "north-wall";
    wallBox.position = {0.0F, 2.0F, -20.0F};
    wallBox.halfExtent = {20.0F, 2.0F, 0.5F};
    wallBox.materialName = "NimboWallMaterial";
    wallBox.red = 0.15F;
    wallBox.green = 0.18F;
    wallBox.blue = 0.22F;
    map.staticBoxes.push_back(wallBox);

    StaticRamp ramp;
    ramp.name = "access-ramp";
    ramp.baseCenter = {5.0F, 0.0F, 2.0F};
    ramp.width = 3.0F;
    ramp.length = 8.0F;
    ramp.height = 2.0F;
    ramp.direction = {0.0F, 0.0F, -1.0F};
    ramp.materialName = "NimboRampMaterial";
    ramp.red = 0.85F;
    ramp.green = 0.45F;
    ramp.blue = 0.10F;
    map.ramps.push_back(ramp);

    LadderDefinition ladder;
    ladder.name = "wall-ladder";
    ladder.bottomCenter = {0.0F, 0.0F, -19.5F};
    ladder.height = 4.0F;
    ladder.width = 1.2F;
    ladder.triggerDepth = 0.6F;
    ladder.outwardNormal = {0.0F, 0.0F, 1.0F};
    ladder.materialName = "NimboLadderMaterial";
    ladder.red = 0.95F;
    ladder.green = 0.85F;
    ladder.blue = 0.15F;
    map.ladders.push_back(ladder);

    EntitySpawnDefinition playerSpawn;
    playerSpawn.name = "PlayerStart1";
    playerSpawn.type = "player_spawn";
    playerSpawn.position = {0.0F, 0.0F, 10.0F};
    map.entities.push_back(playerSpawn);

    EntitySpawnDefinition npcSpawn;
    npcSpawn.name = "NpcTarget1";
    npcSpawn.type = "training_npc";
    npcSpawn.position = {4.0F, 0.0F, -8.0F};
    npcSpawn.properties["materialKind"] = "wood";
    npcSpawn.properties["health"] = "100";
    map.entities.push_back(npcSpawn);

    // Exportar para string TrenchBroom .map (Valve 220)
    const std::string mapText = MapLoader::saveToMapString(map);
    expect(mapText.find("worldspawn") != std::string::npos, "Map export must contain worldspawn");
    expect(mapText.find("NimboFloorMaterial") != std::string::npos, "Map export must contain floor material");
    expect(mapText.find("func_ladder") != std::string::npos, "Map export must contain func_ladder");
    expect(mapText.find("info_player_start") != std::string::npos, "Map export must contain info_player_start");
    expect(mapText.find("npc_training") != std::string::npos, "Map export must contain npc_training");

    // Importar de volta
    const MapDefinition imported = MapLoader::loadFromMapString(mapText);
    expect(imported.name == "TrenchBroomArena", "Imported map name matches");
    expect(imported.customProperties.contains("arena_mode"), "Custom properties preserved");
    expect(imported.staticBoxes.size() == 2, "Imported static box count matches");
    expect(!imported.ramps.empty(), "Imported ramps not empty");
    expect(!imported.ladders.empty(), "Imported ladders not empty");
    expect(imported.entities.size() == 2, "Imported entity count matches");

    // Validar dimensões e posições aproximadas
    expect(std::abs(imported.staticBoxes[0].position.y - (-0.5F)) < 0.1F, "Floor Y position accurate");
    expect(std::abs(imported.staticBoxes[0].halfExtent.x - 20.0F) < 0.1F, "Floor extent X accurate");
    expect(std::abs(imported.ladders[0].height - 4.0F) < 0.1F, "Ladder height accurate");

    // 3. Teste de arquivo com auto-detecção por extensão .map
    const auto tempMapPath = std::filesystem::temp_directory_path() / "nimbo_test_roundtrip.map";
    expect(MapLoader::saveToMapFile(map, tempMapPath), "saveToMapFile succeeded");
    const auto loadedFromFile = MapLoader::loadFromFile(tempMapPath);
    expect(loadedFromFile.name == "TrenchBroomArena", "loadFromFile correctly auto-detected and loaded .map");
    std::filesystem::remove(tempMapPath);
}

void testTrenchBroomCustomMeshAndCuts() {
    constexpr std::string_view kMapWithAngledBrush = R"(// entity 0
{
"classname" "worldspawn"
"map_name" "CustomBrushMap"
// box: regular_floor
{
( -100 -100 -10 ) ( 100 -100 -10 ) ( -100 100 -10 ) NimboFloorMaterial 0 0 0 0.25 0.25
( 100 100 0 ) ( 100 -100 0 ) ( -100 100 0 ) NimboFloorMaterial 0 0 0 0.25 0.25
( 100 100 0 ) ( -100 100 0 ) ( 100 100 -10 ) NimboFloorMaterial 0 0 0 0.25 0.25
( -100 -100 -10 ) ( -100 100 -10 ) ( -100 -100 0 ) NimboFloorMaterial 0 0 0 0.25 0.25
( -100 -100 -10 ) ( -100 -100 0 ) ( 100 -100 -10 ) NimboFloorMaterial 0 0 0 0.25 0.25
( 100 100 0 ) ( 100 100 -10 ) ( 100 -100 0 ) NimboFloorMaterial 0 0 0 0.25 0.25
}
// cut_wall: angled_pillar
{
( 0 0 0 ) ( 100 0 0 ) ( 0 100 0 ) NimboWallMaterial 0 0 0 0.25 0.25
( 0 0 100 ) ( 0 100 100 ) ( 100 0 100 ) NimboWallMaterial 0 0 0 0.25 0.25
( 0 0 0 ) ( 0 100 0 ) ( 0 0 100 ) NimboWallMaterial 0 0 0 0.25 0.25
( 100 0 0 ) ( 0 0 0 ) ( 100 0 100 ) NimboWallMaterial 0 0 0 0.25 0.25
( 0 100 0 ) ( 100 0 0 ) ( 0 100 100 ) NimboWallMaterial 0 0 0 0.25 0.25
}
}
)";

    const auto map = nimbo::world::MapLoader::loadFromMapString(kMapWithAngledBrush);
    expect(map.name == "CustomBrushMap", "Map name parsed");
    expect(map.staticBoxes.size() == 1, "Floor parsed as static box");
    expect(map.customMeshes.size() == 1, "Angled triangular pillar parsed as custom mesh");
    if (!map.customMeshes.empty()) {
        const auto& m = map.customMeshes[0];
        expect(m.vertices.size() >= 3, "Custom mesh has vertices");
        expect(m.indices.size() >= 3, "Custom mesh has indices");
        expect(m.normals.size() == m.vertices.size(), "Custom mesh has normals for each vertex");
        expect(m.aabbMax.x > m.aabbMin.x, "Custom mesh valid AABB in X");
        expect(m.aabbMax.y > m.aabbMin.y, "Custom mesh valid AABB in Y");
        expect(m.aabbMax.z > m.aabbMin.z, "Custom mesh valid AABB in Z");
    }

    const auto colBoxes = map.allCollisionBoxes();
    expect(colBoxes.size() == 2, "allCollisionBoxes includes custom mesh bounding box");
}

void testMultipleMonsterEntities() {
    // Valida parser de mapa com múltiplas entidades genéricas de inimigos/bots
    constexpr std::string_view kMultiMonsterMap = R"(// entity 0
{
"classname" "worldspawn"
}
// entity 1
{
"classname" "monster_grunt"
"targetname" "GuardNorth"
"origin" "-128.0 512.0 0.0"
"angle" "0"
"health" "300"
}
// entity 2
{
"classname" "monster_grunt"
"targetname" "GuardEast"
"origin" "128.0 512.0 0.0"
"angle" "180"
"health" "300"
}
// entity 3
{
"classname" "monster_scout"
"targetname" "ScoutAlpha"
"origin" "0.0 512.0 0.0"
}
// entity 4
{
"classname" "monster_heavy"
"targetname" "HeavyBeta"
"origin" "10.0 512.0 0.0"
}
)";
    const auto parsedMap = nimbo::world::MapLoader::loadFromMapString(kMultiMonsterMap);
    int gruntCount = 0;
    int scoutCount = 0;
    int heavyCount = 0;
    for (const auto& entity : parsedMap.entities) {
        if (entity.type == "monster_grunt") {
            ++gruntCount;
        } else if (entity.type == "monster_scout") {
            ++scoutCount;
        } else if (entity.type == "monster_heavy") {
            ++heavyCount;
        }
    }
    expect(gruntCount == 2, "Mapa com multiplos monstros deve carregar 2 instancias de monster_grunt");
    expect(scoutCount == 1, "Mapa com multiplos monstros deve carregar monster_scout");
    expect(heavyCount == 1, "Mapa com multiplos monstros deve carregar monster_heavy");
}

void testTrenchBroomPropsAndTorchEntities() {
    using namespace nimbo::world;

    constexpr std::string_view kEnvMap = R"(// entity 0
{
"classname" "worldspawn"
}
// entity 1
{
"classname" "func_grass"
"targetname" "GrassPatchTest"
"material" "NimboGrassMaterial"
{
( -64 -64 0 ) ( -64 64 0 ) ( -64 -64 8 ) NimboGrassMaterial [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
( -64 -64 0 ) ( -64 -64 8 ) ( 64 -64 0 ) NimboGrassMaterial [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1
( -64 -64 0 ) ( 64 -64 0 ) ( -64 64 0 ) NimboGrassMaterial [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1
( 64 64 8 ) ( 64 -64 8 ) ( -64 64 8 ) NimboGrassMaterial [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1
( 64 64 8 ) ( -64 64 8 ) ( 64 64 0 ) NimboGrassMaterial [ 1 0 0 0 ] [ 0 0 -1 0 ] 0 1 1
( 64 64 8 ) ( 64 64 0 ) ( 64 -64 8 ) NimboGrassMaterial [ 0 1 0 0 ] [ 0 0 -1 0 ] 0 1 1
}
}
// entity 2
{
"classname" "prop_tree"
"origin" "128 128 0"
}
// entity 3
{
"classname" "prop_bush"
"origin" "-128 128 0"
}
// entity 4
{
"classname" "light_torch"
"origin" "0 128 32"
}
)";

    const auto map = MapLoader::loadFromMapString(kEnvMap);
    int grassBoxes = 0;
    for (const auto& box : map.staticBoxes) {
        if (box.name.rfind("grass_", 0) == 0 || box.materialName.find("Grass") != std::string::npos) {
            ++grassBoxes;
        }
    }
    int treeEntities = 0;
    int bushEntities = 0;
    int torchEntities = 0;
    for (const auto& ent : map.entities) {
        if (ent.type == "prop_tree") ++treeEntities;
        else if (ent.type == "prop_bush") ++bushEntities;
        else if (ent.type == "light_torch") ++torchEntities;
    }
    expect(grassBoxes >= 1, "Mapa de ambiente deve definir canteiro func_grass");
    expect(treeEntities == 1, "Mapa de ambiente deve definir entidade prop_tree");
    expect(bushEntities == 1, "Mapa de ambiente deve definir entidade prop_bush");
    expect(torchEntities == 1, "Mapa de ambiente deve definir entidade light_torch");

    DummyScene dummyScene;
    const auto built = MapSceneBuilder::build(map, dummyScene, nullptr);
    expect(built.torches.size() == 1U,
           "MapSceneBuilder::build deve instanciar BuiltTorchInstance para cada light_torch do .map");
    for (const auto& torch : built.torches) {
        expect(torch.outerFlameNode != nullptr, "BuiltTorchInstance deve possuir outerFlameNode");
        expect(torch.innerCoreNode != nullptr, "BuiltTorchInstance deve possuir innerCoreNode");
        expect(torch.emberNode1 != nullptr, "BuiltTorchInstance deve possuir emberNode1");
        expect(torch.emberNode2 != nullptr, "BuiltTorchInstance deve possuir emberNode2");
    }
}

} // namespace

int main() {
    testMapJsonParsing();
    testErrorHandling();
    testFileSaveAndLoad();
    testEntityFactoryRegistry();
    testMapSceneBuilder();
    testTrenchBroomRoundtrip();
    testTrenchBroomCustomMeshAndCuts();
    testMultipleMonsterEntities();
    testTrenchBroomPropsAndTorchEntities();

    if (failures != 0) {
        return 1;
    }

    std::cout << "All world tests passed\n";
    return 0;
}

