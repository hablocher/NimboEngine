/** @file
 * @brief Orquestração FPS, configuração injetável e extensões de cena e combate. */
#pragma once

#include "nimbo/audio/DestructionAudioRouter.h"
#include "nimbo/audio/Audio.h"
#include "nimbo/core/AssetManager.h"
#include "nimbo/core/Logger.h"
#include "nimbo/gameplay/fps/FpsCameraController.h"
#include "nimbo/gameplay/fps/FpsGame.h"
#include "nimbo/gameplay/fps/FpsHudPresenter.h"
#include "nimbo/gameplay/fps/FpsInputBridge.h"
#include "nimbo/gameplay/fps/MapTriggers.h"
#include "nimbo/gameplay/fps/FpsProjectileController.h"
#include "nimbo/gameplay/fps/FpsProjectilePresenter.h"
#include "nimbo/gameplay/fps/FpsTargetPresenter.h"
#include "nimbo/gameplay/fps/FpsWeaponPresenter.h"
#include "nimbo/persistence/Persistence.h"
#include "nimbo/persistence/FpsGameSave.h"
#include "nimbo/persistence/FpsSaveCoordinator.h"
#include "nimbo/physics/RigidBodyWorld.h"
#include "nimbo/renderer/IGameApp.h"
#include "nimbo/renderer/IHud.h"
#include "nimbo/renderer/IInputListener.h"
#include "nimbo/renderer/IScene.h"
#include "nimbo/renderer/RendererTypes.h"
#include "nimbo/renderer/StandardMaterials.h"
#include "nimbo/world/MapDefinition.h"
#include "nimbo/world/MapLoader.h"
#include "nimbo/world/MapSceneBuilder.h"

#include <algorithm>
#include <array>
#include <cmath>
#include "nimbo/ai/AI.h"
#include "nimbo/ai/ITacticalBotAi.h"
#include "nimbo/ai/neural/PlayerBehaviorModel.h"
#include "nimbo/ai/neural/PlayerTelemetry.h"
#include "nimbo/ai/neural/TacticalBanditPolicy.h"
#include "nimbo/persistence/NeuralBrainSave.h"
#include "nimbo/gameplay/Traversal.h"
#include "nimbo/gameplay/BotDefense.h"
#include "nimbo/gameplay/DayNightCycle.h"
#include "nimbo/gameplay/fps/MonsterPowers.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>
#include <unordered_map>
#include <vector>

namespace nimbo::gameplay::fps {

class FpsAppBase;

/**
 * @brief Estado completo de uma criatura dinâmica da aplicação FPS.
 * A engine mantém posição, física, IA e timers; a demo pode preencher perfis e callbacks.
 * @see https://en.wikipedia.org/wiki/Entity_component_system
 */
struct DynamicMonsterInstance {
    std::string name;
    std::string type;
    std::uint64_t scriptHandle{0}; ///< Identificador opaco registrado no runtime de scripts.
    physics::Vector3 basePosition{};
    physics::Vector3 currentPosition{};
    physics::Vector3 boxHalfExtent{0.45F, 1.0F, 0.45F};
    float baseYaw{0.0F};
    float currentYaw{0.0F};
    float health{300.0F};
    float maxHealth{300.0F};
    bool alive{true};
    float idlePhase{0.0F};
    MonsterPowerProfile power{};
    MonsterSpellProfile spell{};
    MonsterNightLightProfile nightLight{};
    std::string hitSound{"audio/player_hit.wav"};
    std::string defeatSound{"audio/monster_defeat.wav"};
    std::string meshFile{"monster.mesh"};
    float hitReactionTimer{0.0F};
    physics::Vector3 hitImpulse{};
    float defeatTimer{0.0F};
    float shootCooldown{0.0F};
    float shootInterval{2.2F};
    gameplay::BotDefenseProfile defense{};
    float defenseReactionTimer{0.0F};
    std::unique_ptr<ai::ITacticalBotAi> aiController{};
    renderer::ISceneNode* node{nullptr};
    renderer::ISceneObject* visualObject{nullptr};
    physics::IRigidBodyWorld::BodyHandle physicsBody{0};
    bool isBoss{false};
    int bossPhase{1};
    bool enrageAnnounced{false};
    float bossSpecialCooldown{6.0F};
    float telegraphTimer{0.0F};
    int pendingBossSpecial{0};
    std::string spriteMaterial{};
    float spriteWidth{1.6F};
    float spriteHeight{2.3F};
    bool isSprite{true};

    /// Retorna true somente quando há material de sprite e o modo sprite está ativo.
    bool usesSprite() const { return isSprite && !spriteMaterial.empty(); }
};

/// Cria sprite ou malha conforme a configuração; sprites sem material caem para malha.
inline renderer::ISceneObject* createMonsterVisual(DynamicMonsterInstance& inst, renderer::IScene& scene) {
    const std::string nome = inst.name + "Visual";
    if (inst.usesSprite()) {
        if (auto* objeto = scene.createSpriteQuad(nome, inst.spriteMaterial, inst.spriteWidth, inst.spriteHeight)) {
            return objeto;
        }
    }
    return inst.meshFile.empty() ? nullptr : scene.createMeshObject(nome, inst.meshFile);
}

/// Projétil de magia elemental disparado por criaturas contra o jogador.
struct MonsterSpellProjectile {
    physics::Vector3 position{};
    physics::Vector3 velocity{};
    float lifetime{0.0F};
    float maxLifetime{3.5F};
    float damage{20.0F};
    float radius{0.35F};
    std::string spellName{};
    renderer::ISceneNode* node{nullptr};
    renderer::ISceneObject* visualObject{nullptr};
    bool active{false};
};

/**
 * @brief Configuração injetável da aplicação FPS.
 * Fábricas substituem backends; callbacks adicionam regras da demo sem acoplar a engine.
 * @see https://en.wikipedia.org/wiki/Dependency_injection
 */
struct FpsAppEnvironmentConfig {
    std::string helpText; ///< Texto do guia exibido no menu de ajuda.
    std::string mapAssetPath; ///< URI de mapa; vazio usa fallbackMapCreator.
    std::string saveDirectory{"saves"};
    std::string saveSlot{"default"};
    std::string saveTag{"game-fps"};
    renderer::Color backgroundColor{0.08F, 0.16F, 0.32F, 1.0F};
    renderer::Color ambientLightColor{0.35F, 0.35F, 0.35F, 1.0F};
    physics::Vector3 directionalLightDir{-0.3F, -1.0F, -0.2F};
    renderer::Color directionalLightColor{1.0F, 1.0F, 1.0F, 1.0F};
    float masterVolume{0.8F};
    float cameraEyeHeight{1.5F}; ///< Altura da câmera em relação à base do jogador.
    float hitscanRayLength{30.0F}; ///< Alcance visual e físico da arma instantânea.
    float projectileRadius{0.20F};
    std::string projectileName{"Projectile"};
    std::string projectileMaterial{"NimboProjectileMaterial"};
    renderer::Color projectileColor{1.0F, 0.7F, 0.05F, 1.0F};
    std::size_t defaultFragmentBudget{24}; ///< Máximo padrão de detritos visíveis.
    std::function<world::MapDefinition()> fallbackMapCreator{}; ///< Mapa em memória quando o asset não está disponível.
    std::array<FpsTargetConfig, 4> targetConfigs{};
    std::string walkModeName{"WALK"};
    std::string sprintModeName{"SPRINT [SHIFT]"};
    std::string ladderModeName{"LADDER (W/S climb, Space jump)"};
    std::string flightModeName{"FLY"};
    std::string primaryAliveStatus{"ALIVE"};
    std::string primaryDefeatedStatus{"DEFEATED"};
    std::string hitscanWeaponName{"HITSCAN (blue)"};
    std::string projectileWeaponName{"PROJECTILE (green)"};
    std::string musicAssetPath{};
    ai::AiBackendKind defaultAiBackend{ai::AiBackendKind::BehaviorTreeCpp};
    std::string behaviorTreeAssetPath{"assets://ai/tactical_monster_tree.xml"};
    std::vector<std::string> spawnableMonsterTypes{}; ///< Tipos disponíveis para invocação aleatória.
    std::string mainMenuTitle{"MENU INICIAL"};
    std::string mainMenuText{"=== MENU INICIAL ===\n[1] NOVO JOGO\n[2] SAIR"};
    std::string pauseMenuText{"=== JOGO PAUSADO ===\n[1] CONTINUAR\n[2] NOVO JOGO\n[3] SAIR"};
    std::string gameOverMenuText{"=== FIM DE JOGO ===\n[1] NOVO JOGO\n[2] SAIR"};
    std::string newGameMessage{"NOVO JOGO INICIADO!"};
    std::string musicOnMessage{"MÚSICA: ATIVADA (M)"};
    std::string musicOffMessage{"MÚSICA: DESATIVADA (M)"};
    std::function<std::unique_ptr<audio::IAudio>()> audioFactory{};
    std::function<std::unique_ptr<persistence::ISaveStore>(const std::string&)> saveFactory{};
    std::function<std::unique_ptr<physics::IRigidBodyWorld>()> physicsFactory{};
    std::function<std::unique_ptr<input::IGamepadBackend>()> gamepadFactory{};
    std::function<std::unique_ptr<ai::ITacticalBotAi>(ai::TacticalBotConfig, std::uint64_t)> aiFactory{};
    std::function<void(renderer::IScene&)> onConfigureLighting{}; ///< Iluminação personalizada da demo.
    std::function<void(renderer::IScene&)> onRegisterMaterials{}; ///< Registro de materiais adicionais.
    /// Configura perfis e atributos antes da criação visual/física.
    std::function<void(DynamicMonsterInstance&, std::uint64_t)> onConfigureMonster{};
    /// Notifica a criação após a instância receber nó e objeto visual.
    std::function<void(DynamicMonsterInstance&)> onMonsterCreated{};
    /// Notifica cada atualização de criatura, inclusive derrota.
    std::function<void(DynamicMonsterInstance&, float)> onMonsterUpdated{};
    /// Notifica remoção ao limpar criaturas de uma partida.
    std::function<void(DynamicMonsterInstance&)> onMonsterRemoved{};
    /// Encaminha gatilhos de mapa à aplicação; a engine não conhece o evento temático.
    std::function<void(const world::EntitySpawnDefinition&, FpsAppBase&)> onMapTrigger{};
    /// Avalia se o chefe deve iniciar a telegrafia de um especial.
    std::function<void(DynamicMonsterInstance&, float, FpsAppBase&)> onBossEvaluateSpecial{};
    /// Executa o especial após a telegrafia.
    std::function<void(DynamicMonsterInstance&, const physics::Vector3&, FpsAppBase&)> onBossSpecialAttack{};
    /// Callback opcional para teclas extras tratadas pelo jogo durante a partida (ex.: armas 3/4).
    std::function<bool(int, FpsAppBase&)> onExtraKeyPressed{};
    /// Callback opcional que informa o nome da arma ativa para o HUD.
    std::function<std::string()> onActiveWeaponName{};
    /// Callback opcional que acrescenta uma linha de status/missão ao HUD.
    std::function<std::string()> onExtraHudStatus{};
    /// Callback opcional executado a cada frame para polling/broadcast de rede.
    std::function<void(float, FpsAppBase&)> onNetworkTick{};
    DayNightConfig dayNightConfig{};
    std::string defaultSkyMaterial{};
    bool enableShadows{true};
    renderer::Color shadowColor{0.25F, 0.25F, 0.25F, 1.0F};
    float shadowFarDistance{65.0F};
    bool showStaticTargetsInScene{true}; ///< Exibe alvos fixos da arena.
    bool spawnMonstersFromMap{false}; ///< Habilita criação automática dos NPCs do mapa.
};


/// Estados do fluxo principal da aplicação (Menu Inicial, Partida Ativa, Pausa, Derrota/Game Over).
enum class GameFlowState {
    MainMenu,     ///< Menu inicial principal exibido ao abrir o jogo ou ao selecionar 'Sair para o Menu'.
    Playing,      ///< Partida em andamento com simulação física, combate e captura de câmera ativos.
    PausedMenu,   ///< Simulação suspensa temporariamente via tecla ESC com opções de continuar, reiniciar ou sair.
    GameOverMenu  ///< Tela de derrota exibida após o esgotamento dos pontos de vida do jogador.
};

/**
 * @brief Classe base agnóstica que orquestra o ciclo de vida completo de uma aplicação FPS.
 * Une cena, HUD, entrada, save, IA e física por contratos; regras temáticas vêm da configuração.
 * @see https://gameprogrammingpatterns.com/game-loop.html
 */
class FpsAppBase : public renderer::IGameApp, public renderer::IInputListener {
public:
    /// Injeta configuração e simulação; os backends padrão são criados quando não há fábricas.
    explicit FpsAppBase(FpsAppEnvironmentConfig config, FpsGame game = FpsGame())
        : config_(std::move(config)),
          game_(std::move(game)),
          audioOwner_(requireService(config_.audioFactory ? config_.audioFactory() : audio::createDefaultAudio(), "áudio")),
          audio_(*audioOwner_),
          saveOwner_(requireService(config_.saveFactory ? config_.saveFactory(config_.saveDirectory) : persistence::createDefaultSaveStore(config_.saveDirectory), "persistência")),
          saveStore_(*saveOwner_),
          inputBridge_(input::InputMap::createDefaultFpsMap(), config_.gamepadFactory ? config_.gamepadFactory() : nullptr),
          currentAiBackend_(config_.defaultAiBackend),
          dayNightCycle_(config_.dayNightConfig) {
        smokeSeconds_ = smokeOption("NIMBO_SMOKE_SECONDS");
        smokeSpawns_ = static_cast<int>(smokeOption("NIMBO_SMOKE_SPAWN"));
    }

    ~FpsAppBase() override = default;

    /// Retorna referência mutável ao subsistema de ciclo de dia e noite.
    DayNightCycle& dayNightCycle() noexcept { return dayNightCycle_; }
    /// Retorna referência constante ao subsistema de ciclo de dia e noite.
    [[nodiscard]] const DayNightCycle& dayNightCycle() const noexcept { return dayNightCycle_; }

    /// Callback virtual invocado a cada frame com o estado interpolado de iluminação.
    virtual void onDayNightUpdated(const EnvironmentLightingState& state) { (void)state; }

    /// Carrega mapa, monta cena/HUD e inicializa os serviços antes do primeiro quadro.
    void onInit(renderer::IScene& scene, renderer::IHud& hud) override {
        scene_ = &scene;
        hud_ = &hud;

        if (config_.onConfigureLighting) config_.onConfigureLighting(scene);

        // Registra paleta padrão de materiais
        renderer::StandardMaterials::registerFpsMaterials(scene);

        camera_ = scene.createCamera("MainCamera");
        cameraNode_ = camera_->node();

        if (config_.enableShadows) {
            scene.lighting().setShadowsEnabled(true, config_.shadowColor, config_.shadowFarDistance);
        }

        if (config_.dayNightConfig.enabled) {
            const auto& env = dayNightCycle_.currentState();
            scene.setBackgroundColor(env.skyColor);
            scene.lighting().setAmbientLight(env.ambientLight);
            scene.lighting().createDirectionalLight("MainLight", env.sunDirection);
            scene.lighting().setLightColor("MainLight", env.sunColor, env.sunColor * 0.25F);
            if (env.fogDensity > 0.0F) {
                scene.lighting().setFog(env.fogColor, env.fogDensity);
            }
            if (!env.skyMaterialName.empty()) {
                scene.setSkyDome(env.skyMaterialName);
            } else if (!config_.defaultSkyMaterial.empty()) {
                scene.setSkyDome(config_.defaultSkyMaterial);
            }
        } else {
            scene.setBackgroundColor(config_.backgroundColor);
            scene.lighting().setAmbientLight(config_.ambientLightColor);
            scene.lighting().createDirectionalLight("MainLight", config_.directionalLightDir);
            scene.lighting().setLightColor("MainLight", config_.directionalLightColor, config_.directionalLightColor * 0.25F);
        }

        hud.setHelpText(config_.helpText);

        debrisWorld_ = requireService(config_.physicsFactory ? config_.physicsFactory() : physics::createDefaultRigidBodyWorld(), "física");

        // Carregamento de mapa com suporte a fallback
        try {
            map_ = world::MapLoader::loadFromFile(config_.mapAssetPath);
            core::logInfo("Mapa carregado com sucesso: " + map_.name);
        } catch (const std::exception& e) {
            core::logError(std::string("Falha ao carregar mapa: ") + e.what() + " - utilizando geometria de fallback");
            if (config_.fallbackMapCreator) {
                map_ = config_.fallbackMapCreator();
            }
        }

        if (auto it = map_.customProperties.find("visibleFragmentBudget"); it != map_.customProperties.end()) {
            try {
                visibleFragmentBudget_ = static_cast<std::size_t>(std::stoul(it->second));
            } catch (...) {
                visibleFragmentBudget_ = config_.defaultFragmentBudget;
            }
        } else {
            visibleFragmentBudget_ = config_.defaultFragmentBudget;
        }

        game_.setExternalProjectilePhysics(true);

        // Sincroniza posições de entidades (player_spawn e NPCs) vindas do mapa
        for (const auto& ent : map_.entities) {
            if (ent.type == "player_spawn" || ent.type == "info_player_start") {
                float yaw = 3.14159265F;
                if (auto it = ent.properties.find("angle"); it != ent.properties.end()) {
                    try {
                        float deg = std::stof(it->second);
                        yaw = (90.0F - deg) * (3.14159265F / 180.0F);
                    } catch (...) {}
                }
                game_.setPlayerSpawn(ent.position, yaw);
                playerSpawnPos_ = ent.position;
                playerSpawnYaw_ = yaw;
            } else if (ent.type.ends_with("_npc") || ent.type.starts_with("npc_")) {
                std::size_t idx = 0;
                if (auto it = ent.properties.find("index"); it != ent.properties.end()) {
                    try {
                        idx = static_cast<std::size_t>(std::stoul(it->second));
                        if (idx < 4) {
                            game_.setNpcSpawn(idx, ent.position);
                        }
                    } catch (...) {}
                }
            }
        }

        if (camera_) {
            FpsCameraController::update(*camera_, game_.player().position, config_.cameraEyeHeight, game_.player().pitch, game_.player().yaw);
        }

        game_.setMovementBounds(map_.bounds.minimum, map_.bounds.maximum);

        // Constrói cenários visual, físico, volumes de travessia, vegetação e tochas via MapSceneBuilder
        auto builtScene = world::MapSceneBuilder::build(map_, scene, debrisWorld_.get());
        indestructibleBodies_ = std::move(builtScene.collisionBodies);
        arenaObjectNodes_ = std::move(builtScene.nodes);
        arenaManualObjects_ = std::move(builtScene.objects);
        mapTorches_ = std::move(builtScene.torches);

        traversalBoxes_ = std::move(builtScene.traversalBoxes);
        traversalRamps_ = std::move(builtScene.traversalRamps);
        traversalLadders_ = std::move(builtScene.traversalLadders);

        game_.setStaticEnvironment(traversalBoxes_, traversalRamps_, traversalLadders_);

        if (config_.dayNightConfig.enabled) {
            initCelestialBodies(scene);
        }

        // Inicializa apresentadores agnósticos
        const auto& npcs = game_.npcs();
        std::array<physics::Vector3, 4> initialPositions{
            npcs[0].position, npcs[1].position, npcs[2].position, npcs[3].position};
        targetPresenter_.init(
            scene,
            config_.showStaticTargetsInScene ? debrisWorld_.get() : nullptr,
            config_.targetConfigs,
            initialPositions);
        targetPresenter_.setSceneVisible(config_.showStaticTargetsInScene);

        weaponPresenter_.init(scene, *cameraNode_);
        projectilePresenter_.init(
            scene, config_.projectileName, config_.projectileMaterial, config_.projectileColor);

        // Permite à aplicação/jogo registrar materiais customizados de poderes ou efeitos
        if (config_.onRegisterMaterials) {
            config_.onRegisterMaterials(scene);
        }

        // Instancia entidades do mapa apenas se spawnMonstersFromMap estiver ativo
        if (config_.spawnMonstersFromMap) {
            for (const auto& ent : map_.entities) {
                if (ent.type.rfind("monster_", 0) == 0 && !ent.properties.contains("index")) {
                    const std::uint64_t idx = static_cast<std::uint64_t>(dynamicMonsters_.size() + 1);
                    DynamicMonsterInstance inst;
                    inst.name = ent.name.empty() ? (ent.type + "_" + std::to_string(dynamicMonsters_.size())) : ent.name;
                    inst.type = ent.type;
                    inst.scriptHandle = ++nextScriptHandle_;
                    inst.basePosition = ent.position;
                    inst.baseYaw = 3.14159265F;

                    ai::TacticalBotConfig aiCfg;
                    aiCfg.backend = currentAiBackend_;
                    aiCfg.behaviorTreeXmlPath = config_.behaviorTreeAssetPath;
                    const std::uint64_t monsterSeed = 0x5A1C9000ULL + idx * 7919ULL;
                    inst.aiController = createBotAi(aiCfg, monsterSeed);

                    if (config_.onConfigureMonster) {
                        config_.onConfigureMonster(inst, idx);
                    }

                    if (auto it = ent.properties.find("angle"); it != ent.properties.end()) {
                        try {
                            float deg = std::stof(it->second);
                            inst.baseYaw = (90.0F - deg) * (3.14159265F / 180.0F);
                        } catch (...) {}
                    }
                    if (auto it = ent.properties.find("health"); it != ent.properties.end()) {
                        try {
                            inst.health = std::stof(it->second);
                            inst.maxHealth = inst.health;
                        } catch (...) {}
                    }

                    inst.currentPosition = inst.basePosition;
                    inst.currentYaw = inst.baseYaw;

                    if (inst.aiController) {
                        inst.aiController->setBackend(currentAiBackend_);
                        inst.aiController->setCallForHelpCallback([this](const physics::Vector3& alertPos) {
                            for (auto& other : dynamicMonsters_) {
                                if (other.alive && other.aiController) {
                                    other.aiController->receiveCallForHelp(alertPos);
                                }
                            }
                        });
                    }

                    inst.node = scene.rootNode()->createChildNode("DynamicMonsterNode_" + std::to_string(dynamicMonsters_.size()));
                    inst.visualObject = createMonsterVisual(inst, scene);
                    if (inst.visualObject && inst.node) {
                        inst.node->attachObject(inst.visualObject);
                        inst.node->setPosition(inst.basePosition.x, inst.basePosition.y, inst.basePosition.z);
                        inst.node->setOrientation(0.0F, inst.baseYaw, 0.0F);

                        if (debrisWorld_) {
                            debrisWorld_->createBox(
                                inst.physicsBody,
                                {inst.basePosition.x, inst.basePosition.y + inst.boxHalfExtent.y, inst.basePosition.z},
                                inst.boxHalfExtent,
                                false,
                                0.0F,
                                0.8F);
                        }

                        inst.idlePhase = static_cast<float>(dynamicMonsters_.size()) * 1.73F;
                        if (config_.onMonsterCreated) {
                            config_.onMonsterCreated(inst);
                        }
                        dynamicMonsters_.push_back(std::move(inst));
                    }
                }
            }
        }

        audio_.setMasterVolume(config_.masterVolume);
        if (!config_.musicAssetPath.empty()) audio_.playMusic(config_.musicAssetPath, true);

        // Inicializa o sistema visual de bordas de flash de dano e barra 3D de estamina no HUD
        initDamageBorders(scene);
        initStaminaBar(scene);

        // Garante armas invisíveis no menu inicial
        weaponPresenter_.setVisible(false);

        // Inicia exibindo o Menu Principal
        openMainMenu();
    }

    /// Abre a tela do Menu Principal, suspendendo a simulação e liberando o cursor do mouse.
    /// Abre o menu principal e pausa a simulação.
    /// Abre o menu inicial e suspende a simulação.
    void openMainMenu() {
        flowState_ = GameFlowState::MainMenu;
        inputBridge_.stopRumble();
        weaponPresenter_.setVisible(false);
        if (hud_) {
            hud_->setMenuContent(config_.mainMenuTitle, config_.mainMenuText, false);
            hud_->setMenuVisible(true);
            hud_->setMouseCaptured(false);
            hud_->showCursor();
        }
        core::logInfo("Menu Principal aberto na inicializacao.");
    }

    /// Abre o Menu de Pausa via tecla ESC ou gatilho de interface, mantendo o progresso atual.
    /// Abre o menu de pausa sem descartar o estado da partida.
    /// Suspende a simulação e apresenta opções de retomada e reinício.
    void openPauseMenu() {
        flowState_ = GameFlowState::PausedMenu;
        inputBridge_.stopRumble();
        weaponPresenter_.setVisible(false);
        if (hud_) {
            hud_->setMenuContent("JOGO PAUSADO", config_.pauseMenuText, true);
            hud_->setMenuVisible(true);
            hud_->setMouseCaptured(false);
            hud_->showCursor();
        }
        core::logInfo("Menu de Pausa aberto via ESC.");
    }

    /// Exibe a tela de derrota/Game Over com a opção de reiniciar ou sair do jogo.
    /// Abre a tela de derrota após o fim da vida do jogador.
    /// Abre a tela de derrota sem permitir a continuação da partida.
    void openGameOverMenu() {
        flowState_ = GameFlowState::GameOverMenu;
        inputBridge_.stopRumble();
        weaponPresenter_.setVisible(false);
        if (hud_) {
            hud_->setMenuContent("FIM DE JOGO - DERROTA", config_.gameOverMenuText, false);
            hud_->setMenuVisible(true);
            hud_->setMouseCaptured(false);
            hud_->showCursor();
        }
        core::logInfo("Jogador derrotado: retornando ao menu.");
    }

    /// Inicia ou reinicia uma partida do zero, restaurando a vida do jogador, monstros e telemetria de dano.
    /// Reinicia jogador, criaturas dinâmicas, timers e telemetria da partida.
    /// Reinicia a sessão, remove criaturas e restaura spawn e telemetria.
    void startNewGame() {
        game_.reset();
        mapTriggers_.reset();
        game_.setPlayerSpawn(playerSpawnPos_, playerSpawnYaw_);
        if (camera_) {
            FpsCameraController::update(*camera_, game_.player().position, config_.cameraEyeHeight, game_.player().pitch, game_.player().yaw);
        }

        // Restaura as criaturas dinâmicas (ou limpa os bots invocados se o mapa iniciar vazio)
        if (!config_.spawnMonstersFromMap) {
            for (auto& monster : dynamicMonsters_) {
                if (config_.onMonsterRemoved) config_.onMonsterRemoved(monster);
                if (monster.node) {
                    monster.node->setVisible(false);
                }
                if (debrisWorld_ && monster.physicsBody != 0) {
                    debrisWorld_->destroyBody(monster.physicsBody);
                    monster.physicsBody = 0;
                }
                if (scene_) {
                    scene_->lighting().destroyPointLight("NpcNightLight_" + monster.name);
                }
            }
            dynamicMonsters_.clear();
        } else {
            for (auto& monster : dynamicMonsters_) {
                monster.currentPosition = monster.basePosition;
                monster.currentYaw = monster.baseYaw;
                monster.health = monster.maxHealth;
                monster.alive = true;
                monster.hitReactionTimer = 0.0F;
                monster.defeatTimer = 0.0F;
                monster.shootCooldown = 0.5F;
                if (monster.node) {
                    monster.node->setPosition(monster.basePosition.x, monster.basePosition.y, monster.basePosition.z);
                    monster.node->setVisible(true);
                }
            }
        }

        // Limpa projéteis de feitiços de monstros
        for (auto& p : spellProjectiles_) {
            p.active = false;
            if (p.node) p.node->setVisible(false);
        }

        // Reseta contadores e telemetria de dano
        totalDamageTaken_ = 0.0F;
        lastDamageTaken_ = 0.0F;
        lastDamageSource_.clear();
        lastDamageTimer_ = 0.0F;
        damageFlashTimer_ = 0.0F;
        damageBordersActive_ = false;
        if (damageBorderTopNode_) damageBorderTopNode_->setVisible(false);
        if (damageBorderBottomNode_) damageBorderBottomNode_->setVisible(false);
        if (damageBorderLeftNode_) damageBorderLeftNode_->setVisible(false);
        if (damageBorderRightNode_) damageBorderRightNode_->setVisible(false);

        weaponPresenter_.setVisible(true);

        if (hud_) {
            hud_->setMenuVisible(false);
            hud_->setMouseCaptured(true);
            hud_->hideCursor();
        }
        flowState_ = GameFlowState::Playing;
        lastCombatHitText_ = config_.newGameMessage;
        lastCombatHitTimer_ = 3.0F;
        core::logInfo("Novo jogo iniciado com sucesso.");
    }

    /// Retoma a partida em pausa, reativando a captura de mouse e armas em primeira pessoa.
    /// Retoma a simulação e recaptura o mouse.
    /// Fecha o menu e retoma o loop de simulação.
    void resumeGame() {
        if (flowState_ != GameFlowState::PausedMenu) return;
        weaponPresenter_.setVisible(true);
        if (hud_) {
            hud_->setMenuVisible(false);
            hud_->setMouseCaptured(true);
            hud_->hideCursor();
        }
        flowState_ = GameFlowState::Playing;
        lastCombatHitText_ = "PARTIDA RETOMADA";
        lastCombatHitTimer_ = 2.0F;
        core::logInfo("Partida retomada.");
    }

    /// Sinaliza solicitação de encerramento da aplicação.
    /// Solicita encerramento do loop principal.
    /// Solicita a saída no próximo ciclo do renderizador.
    void quitApp() {
        shouldQuit_ = true;
        core::logInfo("Encerrando aplicativo a pedido do usuario.");
    }

    /// Inicializa os nós geométricos acoplados à câmera para projeção de flash vermelho nas bordas da tela.
    /// Cria a borda visual que sinaliza dano recente recebido.
    void initDamageBorders(renderer::IScene& scene) {
        if (!cameraNode_) return;
        damageBorderTopNode_ = cameraNode_->createChildNode("DamageBorderTopNode");
        damageBorderTopMesh_ = scene.createCubeMesh("DamageBorderTopMesh", "NimboDamageBorderMaterial", {1.0F, 0.08F, 0.08F, 1.0F});
        if (damageBorderTopNode_ && damageBorderTopMesh_) {
            damageBorderTopNode_->attachObject(damageBorderTopMesh_);
            damageBorderTopNode_->setPosition(0.0F, 0.22F, -0.32F);
            damageBorderTopNode_->setScale(0.72F, 0.035F, 0.01F);
            damageBorderTopNode_->setVisible(false);
        }

        damageBorderBottomNode_ = cameraNode_->createChildNode("DamageBorderBottomNode");
        damageBorderBottomMesh_ = scene.createCubeMesh("DamageBorderBottomMesh", "NimboDamageBorderMaterial", {1.0F, 0.08F, 0.08F, 1.0F});
        if (damageBorderBottomNode_ && damageBorderBottomMesh_) {
            damageBorderBottomNode_->attachObject(damageBorderBottomMesh_);
            damageBorderBottomNode_->setPosition(0.0F, -0.22F, -0.32F);
            damageBorderBottomNode_->setScale(0.72F, 0.035F, 0.01F);
            damageBorderBottomNode_->setVisible(false);
        }

        damageBorderLeftNode_ = cameraNode_->createChildNode("DamageBorderLeftNode");
        damageBorderLeftMesh_ = scene.createCubeMesh("DamageBorderLeftMesh", "NimboDamageBorderMaterial", {1.0F, 0.08F, 0.08F, 1.0F});
        if (damageBorderLeftNode_ && damageBorderLeftMesh_) {
            damageBorderLeftNode_->attachObject(damageBorderLeftMesh_);
            damageBorderLeftNode_->setPosition(-0.30F, 0.0F, -0.32F);
            damageBorderLeftNode_->setScale(0.035F, 0.48F, 0.01F);
            damageBorderLeftNode_->setVisible(false);
        }

        damageBorderRightNode_ = cameraNode_->createChildNode("DamageBorderRightNode");
        damageBorderRightMesh_ = scene.createCubeMesh("DamageBorderRightMesh", "NimboDamageBorderMaterial", {1.0F, 0.08F, 0.08F, 1.0F});
        if (damageBorderRightNode_ && damageBorderRightMesh_) {
            damageBorderRightNode_->attachObject(damageBorderRightMesh_);
            damageBorderRightNode_->setPosition(0.30F, 0.0F, -0.32F);
            damageBorderRightNode_->setScale(0.035F, 0.48F, 0.01F);
            damageBorderRightNode_->setVisible(false);
        }
    }

    /// Inicializa a barra visual de estamina acoplada na parte inferior da câmera (sempre visível em partida).
    /// Cria os elementos visuais da barra de estamina.
    void initStaminaBar(renderer::IScene& scene) {
        if (!cameraNode_) return;
        staminaBarBgNode_ = cameraNode_->createChildNode("HudStaminaBarBgNode");
        staminaBarBgMesh_ = scene.createCubeMesh("HudStaminaBarBgMesh", "NimboStaminaBarBgMaterial", {0.10F, 0.12F, 0.16F, 1.0F});
        if (staminaBarBgNode_ && staminaBarBgMesh_) {
            staminaBarBgMesh_->setCastShadows(false);
            staminaBarBgNode_->attachObject(staminaBarBgMesh_);
            staminaBarBgNode_->setPosition(0.0F, -0.185F, -0.32F);
            staminaBarBgNode_->setScale(0.24F, 0.009F, 0.002F);
            staminaBarBgNode_->setVisible(false);
        }

        staminaBarFillNode_ = cameraNode_->createChildNode("HudStaminaBarFillNode");
        staminaBarFillMesh_ = scene.createCubeMesh("HudStaminaBarFillMesh", "NimboStaminaBarFillMaterial", {0.12F, 0.92F, 0.38F, 1.0F});
        if (staminaBarFillNode_ && staminaBarFillMesh_) {
            staminaBarFillMesh_->setCastShadows(false);
            staminaBarFillNode_->attachObject(staminaBarFillMesh_);
            staminaBarFillNode_->setPosition(0.0F, -0.185F, -0.318F);
            staminaBarFillNode_->setScale(0.236F, 0.0065F, 0.002F);
            staminaBarFillNode_->setVisible(false);
        }
    }

    /// Aplica dano ao jogador, acionando som, feedback háptico, telemetria detalhada e flash de bordas.
    /// Aplica dano ao jogador e atualiza telemetria, feedback e efeitos.
    /// Aplica dano e atualiza o feedback; uma morte abre o menu de derrota.
    void applyPlayerDamage(float damage, const std::string& sourceName) {
        if (damage <= 0.0F || flowState_ != GameFlowState::Playing) return;
        game_.damagePlayer(damage);
        totalDamageTaken_ += damage;
        lastDamageTaken_ = damage;
        lastDamageSource_ = sourceName;
        lastDamageTimer_ = 3.5F;
        damageFlashTimer_ = 0.55F;
        damageFlashIntensity_ = std::min(1.0F, 0.45F + (damage / 45.0F) * 0.55F);

        audio_.play("audio/player_hit.wav", {});
        inputBridge_.inputManager().setGamepadRumble(0.6F, 0.8F, 120);

        lastCombatHitText_ = "ATINGIDO POR " + sourceName + "! -" + std::to_string(static_cast<int>(damage)) +
                             " HP (RESTANTE: " + std::to_string(static_cast<int>(game_.player().health)) + ")";
        lastCombatHitTimer_ = 2.5F;

        playerTelemetry_.recordEvent({
            .kind = ai::neural::CombatEventKind::BotDamagedPlayer,
            .timestamp = dynamicIdleTimer_,
            .damage = damage
        });
        playerBehaviorModel_.notifyBotHitPlayer(damage);
        if (neuralAiEnabled_) {
            tacticalPolicy_.recordReward(lastBanditAction_, lastBanditContext_, 1.0F);
        }

        if (game_.isPlayerDead()) {
            inputBridge_.stopRumble();
            audio_.play("audio/player_death.wav", {});
            core::logInfo("JOGADOR DERROTADO! Retornando ao menu.");
            openGameOverMenu();
        }
    }

    /// Libera recursos de cena, áudio e física antes do encerramento.
    /// Libera recursos e encerra a aplicação antes de destruir o backend.
    void onShutdown() override {
        inputBridge_.stopRumble();
        audio_.stopMusic();
        debrisWorld_.reset();
    }

    /// Invoca o próximo tipo configurado em uma posição segura aleatória.
    /// Invoca um tipo aleatório entre os configurados pela demo.
    void spawnRandomBot() { spawnMonster({}, std::nullopt); }

    /// Invoca um tipo explícito em posição informada ou usa a seleção aleatória padrão.
    /// Cria criatura com posição solicitada ou busca um ponto seguro no mapa.
    bool spawnMonster(std::string_view requestedType, std::optional<physics::Vector3> requestedPosition = std::nullopt) {
        if (!scene_ || !debrisWorld_ || (requestedType.empty() && config_.spawnableMonsterTypes.empty())) return false;

        static std::uint64_t spawnCounter = 0;
        spawnCounter++;

        const std::size_t choice = config_.spawnableMonsterTypes.empty() ? 0 :
            static_cast<std::size_t>((spawnCounter - 1) % config_.spawnableMonsterTypes.size());
        const std::string entType = requestedType.empty() ? config_.spawnableMonsterTypes[choice] : std::string(requestedType);

        DynamicMonsterInstance inst;
        inst.type = entType;
        inst.scriptHandle = ++nextScriptHandle_;
        inst.name = (entType.rfind("monster_", 0) == 0 ? entType.substr(8) : entType) + "_bot_" + std::to_string(spawnCounter);

        ai::TacticalBotConfig aiCfg;
        aiCfg.backend = currentAiBackend_;
        aiCfg.behaviorTreeXmlPath = config_.behaviorTreeAssetPath;
        const std::uint64_t monsterSeed = 0x5A1C9000ULL + spawnCounter * 7919ULL;
        inst.aiController = createBotAi(aiCfg, monsterSeed);

        if (config_.onConfigureMonster) {
            config_.onConfigureMonster(inst, spawnCounter);
        }

        const auto& player = game_.player();

        // Limites da arena com margem de segurança contra quinas e paredes externas
        const float margin = 5.0F;
        const float minArenaX = map_.bounds.minimum.x + margin;
        const float maxArenaX = map_.bounds.maximum.x - margin;
        const float minArenaZ = map_.bounds.minimum.z + margin;
        const float maxArenaZ = map_.bounds.maximum.z - margin;

        // Distância mínima de segurança estritamente maior que o alcance de detecção (<= 15m),
        // evitando que o bot inicie o combate imediatamente ao ser invocado.
        const float detectionR = inst.aiController ? inst.aiController->config().detectionRange : 15.0F;
        const float minSafeDist = std::max(detectionR + 3.0F, 18.0F);

        // Gerador pseudoaleatório determinístico para sorteio randômico em qualquer lugar do mapa
        static std::mt19937 mapRng(0xB0759A1C + static_cast<unsigned int>(spawnCounter * 7919));
        std::uniform_real_distribution<float> distX(minArenaX, maxArenaX);
        std::uniform_real_distribution<float> distZ(minArenaZ, maxArenaZ);
        std::uniform_real_distribution<float> distYaw(-3.14159F, 3.14159F);

        float bestSpawnX = (minArenaX + maxArenaX) * 0.5F;
        float bestSpawnZ = (minArenaZ + maxArenaZ) * 0.5F;
        float maxCandidateDist = 0.0F;
        bool foundSafePosition = false;

        // Sorteia posições em qualquer lugar do mapa aleatoriamente (e não na direção da mira)
        for (int attempt = 0; attempt < 80; ++attempt) {
            const float candX = distX(mapRng);
            const float candZ = distZ(mapRng);
            const float distToPlayer = std::hypot(candX - player.position.x, candZ - player.position.z);

            if (distToPlayer > maxCandidateDist) {
                maxCandidateDist = distToPlayer;
                bestSpawnX = candX;
                bestSpawnZ = candZ;
            }

            if (distToPlayer >= minSafeDist) {
                bestSpawnX = candX;
                bestSpawnZ = candZ;
                foundSafePosition = true;
                break;
            }
        }
        (void)foundSafePosition;

        const float spawnX = requestedPosition ? requestedPosition->x : bestSpawnX;
        const float spawnZ = requestedPosition ? requestedPosition->z : bestSpawnZ;

        gameplay::KinematicEnvironment env{
            .bounds = {
                .minimum = {map_.bounds.minimum.x, map_.bounds.minimum.y, map_.bounds.minimum.z},
                .maximum = {map_.bounds.maximum.x, map_.bounds.maximum.y, map_.bounds.maximum.z}
            },
            .obstacles = traversalBoxes_,
            .ramps = traversalRamps_,
            .maxStepHeight = 0.45F,
            .playerRadius = std::max(inst.boxHalfExtent.x, inst.boxHalfExtent.z),
            .playerHeight = inst.boxHalfExtent.y * 2.0F
        };
        const float groundY = gameplay::findGroundHeight({spawnX, player.position.y + 0.5F, spawnZ}, player.position.y + 0.5F, env);

        inst.basePosition = {spawnX, groundY, spawnZ};
        inst.currentPosition = inst.basePosition;
        inst.baseYaw = distYaw(mapRng);
        inst.currentYaw = inst.baseYaw;

        if (inst.aiController) {
            inst.aiController->setBackend(currentAiBackend_);
            inst.aiController->setCallForHelpCallback([this](const physics::Vector3& alertPos) {
                for (auto& other : dynamicMonsters_) {
                    if (other.alive && other.aiController) {
                        other.aiController->receiveCallForHelp(alertPos);
                    }
                }
            });
        }

        inst.node = scene_->rootNode()->createChildNode("DynamicMonsterNode_" + std::to_string(spawnCounter));
        inst.visualObject = createMonsterVisual(inst, *scene_);
        if (inst.visualObject && inst.node) {
            inst.node->attachObject(inst.visualObject);
            inst.node->setPosition(inst.basePosition.x, inst.basePosition.y, inst.basePosition.z);
            inst.node->setOrientation(0.0F, inst.baseYaw, 0.0F);

            if (debrisWorld_) {
                debrisWorld_->createBox(
                    inst.physicsBody,
                    {inst.basePosition.x, inst.basePosition.y + inst.boxHalfExtent.y, inst.basePosition.z},
                    inst.boxHalfExtent,
                    false,
                    0.0F,
                    0.8F);
            }

            inst.alive = true;
            inst.idlePhase = static_cast<float>(spawnCounter) * 1.73F;
            if (config_.onMonsterCreated) {
                config_.onMonsterCreated(inst);
            }
            dynamicMonsters_.push_back(std::move(inst));

            const float distSpawned = std::hypot(spawnX - player.position.x, spawnZ - player.position.z);
            lastCombatHitText_ = "BOT INVOCADO: " + dynamicMonsters_.back().name + " [" + dynamicMonsters_.back().power.elementName + "] (" + std::to_string(static_cast<int>(distSpawned)) + "m)";
            lastCombatHitTimer_ = 3.5F;
            const auto& criado = dynamicMonsters_.back();
            std::string assetInfo;
            if (!criado.usesSprite() && !criado.meshFile.empty()) {
                const auto caminho = core::AssetManager::defaultManager().resolve("assets://models/" + criado.meshFile);
                assetInfo = "; asset=" + caminho.string();
                std::error_code erro;
                const auto tamanho = std::filesystem::file_size(caminho, erro);
                if (!erro) assetInfo += " (" + std::to_string(tamanho) + " bytes)";
            }
            core::logInfo("Bot invocado distante do jogador: " + criado.name + " (" + criado.type + ") a " + std::to_string(static_cast<int>(distSpawned)) + "m; visual=" +
                          (criado.usesSprite() ? "sprite:" + criado.spriteMaterial : "malha:" + criado.meshFile) + assetInfo);
            return true;
        }
        return false;
    }

    /// Indica se existe uma criatura viva do tipo informado.
    /// Verifica se há uma criatura viva do tipo solicitado.
    bool hasActiveMonster(std::string_view type) const {
        return std::any_of(dynamicMonsters_.begin(), dynamicMonsters_.end(),
                           [type](const auto& monster) { return monster.alive && monster.type == type; });
    }

    /// Lança um projétil visual/físico de criatura com dano, raio e material definidos.
    void launchMonsterProjectile(
        const physics::Vector3& spawnPos,
        const physics::Vector3& dir,
        float speed,
        float damage,
        float radius,
        std::string_view spellName,
        std::string_view materialName,
        const renderer::Color& color) {
        if (!scene_) return;

        MonsterSpellProjectile* proj = nullptr;
        for (auto& p : spellProjectiles_) {
            if (!p.active) {
                proj = &p;
                break;
            }
        }

        if (!proj) {
            if (spellProjectiles_.size() < 48) {
                spellProjectiles_.emplace_back();
                proj = &spellProjectiles_.back();
                const std::string name = "MonsterSpell_" + std::to_string(spellProjectiles_.size());
                proj->node = scene_->rootNode()->createChildNode(name + "Node");
                proj->visualObject = scene_->createCubeMesh(name + "Visual", std::string(materialName), color);
                if (proj->node && proj->visualObject) {
                    proj->node->attachObject(proj->visualObject);
                    proj->node->setScale(0.24F, 0.24F, 0.24F);
                }
            } else {
                return;
            }
        }

        proj->position = spawnPos;
        proj->velocity = dir * speed;
        proj->lifetime = 0.0F;
        proj->maxLifetime = 3.5F;
        proj->damage = damage;
        proj->radius = radius;
        proj->spellName = std::string(spellName);
        proj->active = true;

        if (proj->node) {
            proj->node->setPosition(spawnPos.x, spawnPos.y, spawnPos.z);
            proj->node->setVisible(true);
        }
    }

    /// Aplica lentidão temporária ao jogador.
    /// Reduz temporariamente o movimento do jogador por segundos.
    void setPlayerSlowdown(float seconds) noexcept {
        playerSlowdownTimer_ = std::max(playerSlowdownTimer_, seconds);
    }

    /// Exibe mensagem temporária de combate no HUD.
    /// Exibe uma mensagem de combate por tempo limitado.
    void setCombatFeedback(std::string text, float duration = 2.5F) {
        lastCombatHitText_ = std::move(text);
        lastCombatHitTimer_ = duration;
    }

    /// Exibe um painel informativo/lobby no HUD (ex.: lista de sessões multiplayer).
    void showOverlayPanel(std::string_view title, std::string_view body) {
        if (!hud_) return;
        hud_->setMenuContent(title, body, false);
        hud_->setMenuVisible(true);
        hud_->setMouseCaptured(false);
        hud_->showCursor();
    }

    /// Fecha o painel informativo/lobby e devolve o foco ao jogo.
    void hideOverlayPanel() {
        if (!hud_) return;
        hud_->setMenuVisible(false);
        if (flowState_ == GameFlowState::Playing) {
            hud_->setMouseCaptured(true);
            hud_->hideCursor();
        }
    }

    /// Indica se a câmera em terceira pessoa está ativa.
    bool isThirdPerson() const noexcept { return thirdPersonCamera_; }

    /// Cria ou atualiza o avatar visual de um jogador remoto conectado na mesma sessão.
    void upsertRemotePlayer(std::uint32_t peerId, const physics::Vector3& pos, float yaw) {
        if (!scene_ || peerId == 0) return;
        auto it = remoteAvatars_.find(peerId);
        if (it == remoteAvatars_.end()) {
            scene_->createMaterial("NimboRemoteAvatarBody", {0.18F, 0.62F, 0.95F, 1.0F});
            scene_->createMaterial("NimboRemoteAvatarHead", {0.95F, 0.80F, 0.62F, 1.0F});
            const std::string prefix = "RemotePlayer_" + std::to_string(peerId);
            AvatarVisual visual;
            auto* rootParent = scene_->rootNode();
            if (!rootParent) return;
            visual.root = rootParent->createChildNode(prefix + "_Root");
            if (visual.root) {
                visual.bodyNode = visual.root->createChildNode(prefix + "_BodyNode");
                visual.headNode = visual.root->createChildNode(prefix + "_HeadNode");
                if (visual.bodyNode) {
                    if (auto* bodyObj = scene_->createCubeMesh(prefix + "_Body", "NimboRemoteAvatarBody", {0.18F, 0.62F, 0.95F, 1.0F})) {
                        visual.bodyNode->attachObject(bodyObj);
                    }
                    visual.bodyNode->setScale(0.58F, 1.15F, 0.36F);
                    visual.bodyNode->setPosition(0.0F, 0.72F, 0.0F);
                }
                if (visual.headNode) {
                    if (auto* headObj = scene_->createCubeMesh(prefix + "_Head", "NimboRemoteAvatarHead", {0.95F, 0.80F, 0.62F, 1.0F})) {
                        visual.headNode->attachObject(headObj);
                    }
                    visual.headNode->setScale(0.42F, 0.42F, 0.42F);
                    visual.headNode->setPosition(0.0F, 1.52F, 0.0F);
                }
            }
            it = remoteAvatars_.emplace(peerId, visual).first;
            core::logInfo("Avatar remoto criado para PeerId=" + std::to_string(peerId));
        }
        if (it->second.root) {
            it->second.root->setPosition(pos.x, pos.y, pos.z);
            it->second.root->setOrientation(0.0F, yaw, 0.0F);
            it->second.root->setVisible(true);
        }
    }

    /// Remove ou oculta o avatar de um jogador remoto que saiu da sessão.
    void removeRemotePlayer(std::uint32_t peerId) {
        auto it = remoteAvatars_.find(peerId);
        if (it == remoteAvatars_.end()) return;
        if (it->second.root) {
            it->second.root->setVisible(false);
        }
        remoteAvatars_.erase(it);
    }

    /// Oculta e limpa todos os avatares de jogadores remotos.
    void clearRemotePlayers() {
        for (auto& [_, visual] : remoteAvatars_) {
            if (visual.root) visual.root->setVisible(false);
        }
        remoteAvatars_.clear();
    }

    /// Reproduz um asset de áudio pela URI da aplicação.
    /// Reproduz efeito sonoro usando a URI de um asset.
    void playSound(std::string_view assetPath) {
        if (!assetPath.empty()) {
            audio_.play(std::string(assetPath), {});
        }
    }

    [[nodiscard]] const world::MapDefinition& map() const noexcept { return map_; }
    [[nodiscard]] const FpsGame& game() const noexcept { return game_; }
    /// Seleciona a arma ativa na simulação FPS (usado por callbacks de teclado do jogo).
    void selectWeapon(WeaponKind weapon) { game_.setWeapon(weapon); }

    /// Alterna o chefe para fase 2 ao atingir metade da vida e anuncia a mudança.
    /// Avalia a transição de fase e o anúncio de fúria do chefe.
    void checkBossEnrage(DynamicMonsterInstance& monster) {
        if (!monster.isBoss || !monster.alive || monster.enrageAnnounced) {
            return;
        }
        if (monster.health <= (monster.maxHealth * 0.5F)) {
            monster.enrageAnnounced = true;
            monster.bossPhase = 2;
            triggerCameraShake(1.4F, 2.0F);
            audio_.play("audio/player_damage.wav", {});
            lastCombatHitText_ = "ALERTA DE CHEFE: " + monster.name + " ENTROU EM FURIA ANCESTRAL (FASE 2)!";
            lastCombatHitTimer_ = 4.5F;
            if (monster.aiController) {
                monster.aiController->config().maxSpeed *= 1.35F;
            }
            core::logInfo("CHEFE ENTROU EM FURIA (FASE 2): " + monster.name + " (" + monster.type + ")");
        }
    }

    /// Executa o callback temático após a telegrafia do chefe.
    /// Encaminha o especial telegrafado ao callback da demo.
    void executeBossSpecialAttack(DynamicMonsterInstance& monster, const physics::Vector3& playerPos) {
        if (!monster.alive) return;
        if (config_.onBossSpecialAttack) {
            config_.onBossSpecialAttack(monster, playerPos, *this);
        }
    }

    /// Dispara a magia padrão da criatura usando seu perfil temático.
    /// Dispara magia na direção do jogador e respeita o cooldown da criatura.
    void fireMonsterSpell(DynamicMonsterInstance& monster, const physics::Vector3& playerPos) {
        if (!scene_) return;

        const physics::Vector3 spawnPos{
            monster.currentPosition.x,
            monster.currentPosition.y + monster.boxHalfExtent.y,
            monster.currentPosition.z
        };

        physics::Vector3 targetPos{
            playerPos.x,
            playerPos.y + 1.1F,
            playerPos.z
        };

        if (neuralAiEnabled_ && lastPlayerEval_.motionConfidence > 0.15F) {
            targetPos.x = lastPlayerEval_.predictedPosition.x;
            targetPos.y = lastPlayerEval_.predictedPosition.y + 1.1F;
            targetPos.z = lastPlayerEval_.predictedPosition.z;
        }

        physics::Vector3 toTarget = targetPos - spawnPos;
        const float dist = toTarget.length();
        if (dist < 0.1F) return;
        const physics::Vector3 dir = toTarget * (1.0F / dist);

        const std::string& materialName = monster.spell.materialName.empty()
            ? monster.power.powerMaterialName
            : monster.spell.materialName;

        launchMonsterProjectile(
            spawnPos,
            dir,
            monster.spell.speed,
            monster.spell.damage,
            monster.spell.radius,
            monster.spell.spellName,
            materialName,
            monster.spell.color);
    }

    void playMonsterHitSound(const DynamicMonsterInstance& monster) {
        if (!monster.hitSound.empty()) {
            audio_.play(monster.hitSound, {});
        }
    }

    /// Animações ficam suspensas fora do estado de partida.
    bool animationsEnabled() const override { return flowState_ == GameFlowState::Playing; }

    /// Processa entrada, menus e simulação; false encerra o loop do backend.
    /// Processa menus e entrada e avança simulação e apresentação do quadro.
    bool onFrame(float dt) override {
        if (shouldQuit_) {
            return false;
        }
        if (smokeSeconds_ > 0.0F && !smokeStarted_) {
            smokeStarted_ = true;
            startNewGame();
            core::logInfo("Smoke: partida iniciada automaticamente.");
            if (const char* gatilho = std::getenv("NIMBO_SMOKE_TRIGGER"); gatilho && *gatilho && config_.onMapTrigger) {
                for (const auto& entidade : map_.entities) {
                    const auto evento = entidade.properties.find("event");
                    if (entidade.type == "trigger_script" &&
                        (entidade.name == gatilho || evento != entidade.properties.end() && evento->second == gatilho)) {
                        config_.onMapTrigger(entidade, *this);
                        break;
                    }
                }
            }
        }
        if (smokeStarted_ && smokeSpawns_ > 0) {
            spawnRandomBot();
            --smokeSpawns_;
            if (smokeSpawns_ == 0) smokeSeconds_ = std::max(smokeSeconds_, 2.0F);
        }
        if (smokeStarted_) {
            smokeSeconds_ -= dt;
            if (smokeSeconds_ <= 0.0F) {
                core::logInfo("Smoke: execução concluída sem falha.");
                return false;
            }
        }

        // Processa escolhas de menu acionadas pelo mouse ou botoes no HUD
        if (hud_) {
            const auto action = hud_->pollMenuAction();
            if (action == renderer::IHud::MenuAction::NewGame) {
                startNewGame();
            } else if (action == renderer::IHud::MenuAction::Resume) {
                resumeGame();
            } else if (action == renderer::IHud::MenuAction::Quit) {
                quitApp();
            } else {
                const int choice = hud_->pollMenuChoice();
                if (choice == 1) {
                    if (flowState_ == GameFlowState::PausedMenu) {
                        resumeGame();
                    } else {
                        startNewGame();
                    }
                } else if (choice == 2) {
                    if (flowState_ == GameFlowState::PausedMenu) {
                        startNewGame();
                    } else {
                        quitApp();
                    }
                } else if (choice == 3) {
                    quitApp();
                }
            }
        }

        if (flowState_ != GameFlowState::Playing) {
            inputBridge_.stopRumble();
            updateScene(0.0F);
            return !shouldQuit_;
        }

        const auto& player = game_.player();
        const auto actions = inputBridge_.processFrame(player.yaw, player.pitch, hud_, dt);

        if (actions.shouldQuit) {
            return false;
        }

        if (game_.isPlayerDead()) {
            inputBridge_.stopRumble();
            openGameOverMenu();
            updateScene(dt);
            updateStatus(dt);
            return true;
        }

        if (actions.spawnBot) {
            spawnRandomBot();
        }
        if (actions.toggleMusic) {
            audio_.toggleMusic();
            lastCombatHitText_ = audio_.isMusicPlaying() ? config_.musicOnMessage : config_.musicOffMessage;
            lastCombatHitTimer_ = 3.0F;
            core::logInfo(audio_.isMusicPlaying() ? "Música ativada." : "Música desativada.");
        }
        if (actions.toggleNeuralAi) {
            neuralAiEnabled_ = !neuralAiEnabled_;
            lastCombatHitText_ = neuralAiEnabled_ ? "IA NEURAL ADAPTATIVA: ATIVADA [F9]" : "IA NEURAL ADAPTATIVA: DESATIVADA [F9]";
            lastCombatHitTimer_ = 3.0F;
            core::logInfo(neuralAiEnabled_ ? "IA Neural adaptativa dos bots ativada (F9)." : "IA Neural adaptativa dos bots desativada (F9).");
        }
        if (actions.gamepadToggled) {
            core::logInfo(actions.gamepadEnabled ? "Gamepad / Joystick ATIVADO (F8)" : "Gamepad / Joystick DESATIVADO (F8)");
        }
        if (actions.quickSave) {
            saveGame();
        }
        if (actions.quickLoad) {
            loadGame();
        }
        if (actions.selectWeapon.has_value()) {
            game_.setWeapon(*actions.selectWeapon);
        }
        if (actions.lookDeltaX != 0.0F || actions.lookDeltaY != 0.0F) {
            game_.setViewAngles(actions.newYaw, actions.newPitch);
            weaponPresenter_.addLookDelta(actions.lookDeltaX, actions.lookDeltaY);
        }

        const float effectiveDt = (playerSlowdownTimer_ > 0.0F) ? (dt * 0.50F) : dt;
        if (playerSlowdownTimer_ > 0.0F) {
            playerSlowdownTimer_ = std::max(0.0F, playerSlowdownTimer_ - dt);
        }
        const auto weaponBefore = game_.weapon();
        const std::uint64_t shotSequenceBefore = game_.shotSequence();
        const auto playerPositionBefore = game_.player().position;
        const std::uint64_t teleportSequenceBefore = game_.teleportSequence();

        game_.update(effectiveDt, actions.locomotion);

        if (debrisWorld_) {
            const auto& proj = game_.projectile();
            if (!projectilePresenter_.sync(*debrisWorld_, proj.active, proj.position, proj.velocity)) {
                game_.expireProjectile();
            }
        }

        audioSequence_ = audioRouter_.consume(
            game_.destructionEventsSince(audioSequence_), audioSequence_, audio_);

        if (game_.shotSequence() != shotSequenceBefore) {
            playerTelemetry_.recordEvent({
                .kind = (game_.weapon() == WeaponKind::Projectile)
                    ? ai::neural::CombatEventKind::PlayerFiredProjectile
                    : ai::neural::CombatEventKind::PlayerFiredHitscan,
                .timestamp = dynamicIdleTimer_
            });
            physics::Vector3 start{player.position.x, player.position.y + 1.3F, player.position.z};
            const physics::Vector3 rayDir{
                std::sin(player.yaw) * std::cos(player.pitch),
                std::sin(player.pitch),
                std::cos(player.yaw) * std::cos(player.pitch)};

            physics::Vector3 end = debrisWorld_ ? FpsProjectileController::calculateRaycastEnd(
                *debrisWorld_, start, player.pitch, player.yaw, config_.hitscanRayLength) : start;

            // Testa interseção do raio hitscan com as criaturas
            float closestMonsterDist = config_.hitscanRayLength;
            DynamicMonsterInstance* hitMonster = nullptr;

            for (auto& monster : dynamicMonsters_) {
                if (!monster.alive) continue;
                const physics::Vector3 bMin{
                    monster.currentPosition.x - monster.boxHalfExtent.x - 0.20F,
                    monster.currentPosition.y,
                    monster.currentPosition.z - monster.boxHalfExtent.z - 0.20F
                };
                const physics::Vector3 bMax{
                    monster.currentPosition.x + monster.boxHalfExtent.x + 0.20F,
                    monster.currentPosition.y + monster.boxHalfExtent.y * 2.0F + 0.25F,
                    monster.currentPosition.z + monster.boxHalfExtent.z + 0.20F
                };

                float tMin = 0.0F;
                float tMax = closestMonsterDist;
                bool hitBox = true;

                for (int axis = 0; axis < 3; ++axis) {
                    float orig = (axis == 0) ? start.x : (axis == 1 ? start.y : start.z);
                    float dir  = (axis == 0) ? rayDir.x : (axis == 1 ? rayDir.y : rayDir.z);
                    float b0   = (axis == 0) ? bMin.x : (axis == 1 ? bMin.y : bMin.z);
                    float b1   = (axis == 0) ? bMax.x : (axis == 1 ? bMax.y : bMax.z);

                    if (std::abs(dir) < 1e-5F) {
                        if (orig < b0 || orig > b1) {
                            hitBox = false;
                            break;
                        }
                    } else {
                        float ood = 1.0F / dir;
                        float t1 = (b0 - orig) * ood;
                        float t2 = (b1 - orig) * ood;
                        if (t1 > t2) std::swap(t1, t2);
                        tMin = std::max(tMin, t1);
                        tMax = std::min(tMax, t2);
                        if (tMin > tMax) {
                            hitBox = false;
                            break;
                        }
                    }
                }

                if (hitBox && tMin > 0.0F && tMin < closestMonsterDist) {
                    closestMonsterDist = tMin;
                    hitMonster = &monster;
                }
            }

            if (hitMonster != nullptr) {
                end = {start.x + rayDir.x * closestMonsterDist,
                       start.y + rayDir.y * closestMonsterDist,
                       start.z + rayDir.z * closestMonsterDist};

                // Avalia defesa tática esporádica do bot contra o ataque
                gameplay::AttackContext attackCtx;
                attackCtx.attackerPosition = start;
                attackCtx.targetPosition = hitMonster->currentPosition;
                attackCtx.attackDirection = rayDir;
                attackCtx.isHitscan = true;
                attackCtx.rawDamage = 35.0F;

                static std::mt19937_64 hitscanDefRng(1337ULL);
                std::uniform_real_distribution<float> defDist(0.0F, 1.0F);
                const float roll = defDist(hitscanDefRng);

                auto defResult = hitMonster->defense.tryDefend(attackCtx, roll);
                if (defResult.defended) {
                    hitMonster->defenseReactionTimer = 0.6F;
                    if (!defResult.soundEffect.empty()) {
                        audio_.play(defResult.soundEffect, {});
                    }

                    if (defResult.reaction == gameplay::DefenseReactionKind::Dodge) {
                        // Monstro esquiva: desloca-se lateralmente/em retirada e o tiro erra
                        hitMonster->currentPosition += defResult.dodgeOffset;
                        const float botR = std::max(hitMonster->boxHalfExtent.x, hitMonster->boxHalfExtent.z);
                        hitMonster->currentPosition.x = std::clamp(hitMonster->currentPosition.x, map_.bounds.minimum.x + botR, map_.bounds.maximum.x - botR);
                        hitMonster->currentPosition.z = std::clamp(hitMonster->currentPosition.z, map_.bounds.minimum.z + botR, map_.bounds.maximum.z - botR);
                        if (hitMonster->node) {
                            hitMonster->node->setPosition(hitMonster->currentPosition.x, hitMonster->currentPosition.y, hitMonster->currentPosition.z);
                        }

                        // O feixe traçador passa direto atingindo o cenário atrás
                        end = debrisWorld_ ? FpsProjectileController::calculateRaycastEnd(
                            *debrisWorld_, start, player.pitch, player.yaw, config_.hitscanRayLength) : (start + rayDir * config_.hitscanRayLength);

                        lastCombatHitText_ = defResult.feedbackMessage;
                        lastCombatHitTimer_ = 2.5F;
                        core::logInfo("Bot se esquivou do tiro: " + hitMonster->name + " via " + defResult.abilityName);
                    } else if (defResult.reaction == gameplay::DefenseReactionKind::Block) {
                        // Monstro bloqueia: absorve dano massivamente
                        const float damage = 35.0F * defResult.damageMultiplier * (1.0F - hitMonster->power.damageResistance);
                        hitMonster->health -= damage;
                        hitMonster->hitReactionTimer = 0.30F;
                        hitMonster->hitImpulse = rayDir * 0.08F;

                        lastCombatHitText_ = defResult.feedbackMessage + " [HP: " +
                                             std::to_string(static_cast<int>(hitMonster->health)) + "/" +
                                             std::to_string(static_cast<int>(hitMonster->maxHealth)) + "]";
                        lastCombatHitTimer_ = 2.5F;
                        core::logInfo("Bot bloqueou o ataque: " + hitMonster->name + " via " + defResult.abilityName);

                        if (hitMonster->aiController) {
                            hitMonster->aiController->onDamagedByPlayer(game_.player().position);
                        }
                    }
                } else {
                    // Dano pleno se a defesa não foi acionada
                    float damage = 35.0F * (1.0F - hitMonster->power.damageResistance);
                    hitMonster->health -= damage;
                    hitMonster->hitReactionTimer = 0.45F;
                    hitMonster->hitImpulse = rayDir * 0.15F;
                    playMonsterHitSound(*hitMonster);
                    if (hitMonster->aiController) {
                        hitMonster->aiController->onDamagedByPlayer(game_.player().position);
                    }
                    playerTelemetry_.recordEvent({
                        .kind = ai::neural::CombatEventKind::PlayerDamagedBot,
                        .timestamp = dynamicIdleTimer_,
                        .damage = damage
                    });
                    playerBehaviorModel_.notifyBotTookDamage(damage);
                    if (neuralAiEnabled_) {
                        tacticalPolicy_.recordReward(lastBanditAction_, lastBanditContext_, -0.3F);
                    }

                    lastCombatHitText_ = "GOLPE HITSCAN: " + hitMonster->name + " [" + hitMonster->power.elementName + "] HP: " +
                                         std::to_string(static_cast<int>(hitMonster->health)) + "/" +
                                         std::to_string(static_cast<int>(hitMonster->maxHealth));
                    lastCombatHitTimer_ = 2.5F;
                }

                checkBossEnrage(*hitMonster);

                if (hitMonster->health <= 0.0F) {
                    hitMonster->health = 0.0F;
                    hitMonster->alive = false;
                    hitMonster->defeatTimer = 0.01F;
                    if (debrisWorld_ && hitMonster->physicsBody != 0) {
                        debrisWorld_->destroyBody(hitMonster->physicsBody);
                        hitMonster->physicsBody = 0;
                    }
                    if (!hitMonster->defeatSound.empty()) {
                        audio_.play(hitMonster->defeatSound, {});
                    }
                    core::logInfo("CRIATURA DERROTADA: " + hitMonster->name + " (" + hitMonster->power.name + ")");
                }
            } else {
                const std::size_t targetIndex = game_.lastHitscanTarget();
                if (targetIndex < game_.npcs().size()) {
                    const auto& npc = game_.npcs()[targetIndex];
                    end = physics::Vector3{npc.position.x, npc.position.y + 1.0F, npc.position.z};
                }
            }
            weaponPresenter_.triggerShot(weaponBefore, start, end);
            inputBridge_.inputManager().setGamepadRumble(0.4F, 0.7F, 80);
        }

        if (game_.teleportSequence() != teleportSequenceBefore) {
            weaponPresenter_.triggerTeleport(playerPositionBefore, game_.player().position);
            inputBridge_.inputManager().setGamepadRumble(0.2F, 0.9F, 120);
        }

        updateScene(dt);
        weaponPresenter_.update(dt, game_.player().position, game_.player().grounded, game_.weapon());

        inputBridge_.endFrame();
        return true;
    }

    bool onKeyPressed(const renderer::KeyEvent& event) override {
        // Permite acionar atalhos de rede (F2/F3/F4) também a partir dos menus.
        if ((event.key == renderer::Key::F2 || event.key == renderer::Key::F3 || event.key == renderer::Key::F4) &&
            config_.onExtraKeyPressed && config_.onExtraKeyPressed(event.key, *this)) {
            return true;
        }

        // Se estiver em Menu de Pausa:
        if (flowState_ == GameFlowState::PausedMenu) {
            // Teclar ESC ou 1 despausa e volta pro jogo
            if (event.key == 27 || event.key == renderer::Key::Escape || event.key == '1' ||
                event.key == 'c' || event.key == 'C' || event.key == 13 || event.key == ' ') {
                resumeGame();
                return true;
            }
            // Teclar 2 ou N inicia Novo Jogo
            if (event.key == '2' || event.key == 'n' || event.key == 'N') {
                startNewGame();
                return true;
            }
            // Teclar 3 ou Q sai do jogo
            if (event.key == '3' || event.key == 'q' || event.key == 'Q') {
                quitApp();
                return true;
            }
            return true;
        }

        // Se estiver em Menu Principal ou Game Over:
        if (flowState_ == GameFlowState::MainMenu || flowState_ == GameFlowState::GameOverMenu) {
            // Teclar 1, N, Enter ou Espaço inicia Novo Jogo
            if (event.key == '1' || event.key == 'n' || event.key == 'N' || event.key == ' ' || event.key == 13) {
                startNewGame();
                return true;
            }
            // Teclar 2, Q ou ESC sai do jogo
            if (event.key == '2' || event.key == 'q' || event.key == 'Q' || event.key == 27 || event.key == renderer::Key::Escape) {
                quitApp();
                return true;
            }
            return true;
        }

        // Se estiver jogando, a tecla ESC pausa o jogo e abre o menu
        if (event.key == 27 || event.key == renderer::Key::Escape) {
            openPauseMenu();
            return true;
        }

        if (event.key == 'v' || event.key == 'V') {
            thirdPersonCamera_ = !thirdPersonCamera_;
            if (localAvatar_.root) localAvatar_.root->setVisible(thirdPersonCamera_);
            lastCombatHitText_ = thirdPersonCamera_ ? "CAMERA: 3a PESSOA [V]" : "CAMERA: 1a PESSOA [V]";
            lastCombatHitTimer_ = 2.5F;
            core::logInfo(thirdPersonCamera_ ? "Câmera alternada para 3ª pessoa." : "Câmera alternada para 1ª pessoa.");
            return true;
        }

        if (event.key == 'k' || event.key == 'K') {
            currentAiBackend_ = (currentAiBackend_ == ai::AiBackendKind::BehaviorTreeCpp)
                ? ai::AiBackendKind::TacticalFsm
                : ai::AiBackendKind::BehaviorTreeCpp;
            for (auto& monster : dynamicMonsters_) {
                if (monster.aiController) {
                    monster.aiController->setBackend(currentAiBackend_);
                }
            }
            lastCombatHitText_ = (currentAiBackend_ == ai::AiBackendKind::BehaviorTreeCpp)
                ? "IA DOS BOTS: BEHAVIOR TREE (BT.CPP V4) [K]"
                : "IA DOS BOTS: TACTICAL FSM ORIGINAL [K]";
            lastCombatHitTimer_ = 3.5F;
            core::logInfo(std::string("IA dos bots alternada para: ") + std::string(ai::aiBackendName(currentAiBackend_)));
            return true;
        }

        if (event.key == 120 || event.key == 1073741890) {
            neuralAiEnabled_ = !neuralAiEnabled_;
            lastCombatHitText_ = neuralAiEnabled_ ? "IA NEURAL ADAPTATIVA: ATIVADA [F9]" : "IA NEURAL ADAPTATIVA: DESATIVADA [F9]";
            lastCombatHitTimer_ = 3.5F;
            core::logInfo(neuralAiEnabled_ ? "IA Neural adaptativa dos bots ativada (F9)." : "IA Neural adaptativa dos bots desativada (F9).");
            return true;
        }

        // F7 (Keycode 118 / 1073741888): Alternar velocidade do ciclo de dia e noite
        if (event.key == 118 || event.key == 1073741888) {
            dayNightCycle_.cycleTimeScale();
            lastCombatHitText_ = "VELOCIDADE DO TEMPO: " + dayNightCycle_.formatStatus();
            lastCombatHitTimer_ = 3.0F;
            core::logInfo("Velocidade do ciclo de tempo alternada para: " + dayNightCycle_.formatStatus());
            return true;
        }

        if (event.key == '[' || event.key == '{' || event.key == 91 || event.key == 123) {
            if (event.shift || event.key == '{' || event.key == 123) {
                dayNightCycle_.advanceHours(-1.0F);
                lastCombatHitText_ = "HORARIO AJUSTADO: " + dayNightCycle_.formatStatus();
                core::logInfo("Horario do ambiente retrocedido 1h: " + dayNightCycle_.formatStatus());
            } else {
                dayNightCycle_.adjustTimeScale(-1);
                lastCombatHitText_ = "VELOCIDADE DO TEMPO REDUZIDA: " + dayNightCycle_.formatStatus();
                core::logInfo("Velocidade do ciclo reduzida: " + dayNightCycle_.formatStatus());
            }
            lastCombatHitTimer_ = 3.0F;
            return true;
        }

        if (event.key == ']' || event.key == '}' || event.key == 93 || event.key == 125) {
            if (event.shift || event.key == '}' || event.key == 125) {
                dayNightCycle_.advanceHours(1.0F);
                lastCombatHitText_ = "HORARIO AJUSTADO: " + dayNightCycle_.formatStatus();
                core::logInfo("Horario do ambiente avancado 1h: " + dayNightCycle_.formatStatus());
            } else {
                dayNightCycle_.adjustTimeScale(1);
                lastCombatHitText_ = "VELOCIDADE DO TEMPO AUMENTADA: " + dayNightCycle_.formatStatus();
                core::logInfo("Velocidade do ciclo aumentada: " + dayNightCycle_.formatStatus());
            }
            lastCombatHitTimer_ = 3.0F;
            return true;
        }

        if (event.key == renderer::Key::LeftAlt || event.key == renderer::Key::RightAlt || event.key == renderer::Key::Alt) {
            if (hud_) hud_->setAltCursorMode(true);
            return true;
        }

        if (config_.onExtraKeyPressed && config_.onExtraKeyPressed(event.key, *this)) {
            return true;
        }

        return inputBridge_.handleKeyPressed(event, hud_);
    }

    bool onKeyReleased(const renderer::KeyEvent& event) override {
        if (event.key == renderer::Key::LeftAlt || event.key == renderer::Key::RightAlt || event.key == renderer::Key::Alt) {
            if (hud_) hud_->setAltCursorMode(false);
            return true;
        }
        return inputBridge_.handleKeyReleased(event);
    }

    bool onMouseMoved(const renderer::MouseMoveEvent& event) override {
        return inputBridge_.handleMouseMoved(event, hud_);
    }

    bool onMousePressed(const renderer::MouseButtonEvent& event) override {
        return inputBridge_.handleMousePressed(event, hud_);
    }

    bool onMouseReleased(const renderer::MouseButtonEvent& event) override {
        return inputBridge_.handleMouseReleased(event, hud_);
    }

    /// Persiste jogador e estado da simulação no slot configurado.
    /// Salva snapshot no slot configurado e mostra o resultado no HUD.
    virtual void saveGame() {
        persistence::FpsSaveCoordinator::saveSession<FpsGame, persistence::FpsGameSave>(
            game_,
            saveStore_,
            config_.saveSlot,
            debrisWorld_.get(),
            targetPresenter_.debrisBodies(),
            targetPresenter_.debrisBodyActive(),
            config_.saveTag);
        persistence::NeuralBrainSave::save(playerBehaviorModel_, tacticalPolicy_, saveStore_, config_.saveSlot);
    }

    /// Restaura o slot configurado e sincroniza a cena e os serviços.
    /// Restaura snapshot e sincroniza o estado visual da cena.
    virtual void loadGame() {
        if (persistence::FpsSaveCoordinator::loadSession<FpsGame, persistence::FpsGameSave>(
                game_,
                saveStore_,
                config_.saveSlot,
                debrisWorld_.get(),
                targetPresenter_.debrisBodies(),
                targetPresenter_.debrisBodyActive(),
                targetPresenter_.debrisInitialized(),
                config_.saveTag)) {
            input_ = {};
        }
        persistence::NeuralBrainSave::load(playerBehaviorModel_, tacticalPolicy_, saveStore_, config_.saveSlot);
    }

    /// Atualiza iluminação, gatilhos de mapa, criaturas e efeitos visuais.
    /// Sincroniza apresentação visual e controla efeitos temporais da cena.
    virtual void updateScene(float dt) {
        if (dt > 0.0F && flowState_ == GameFlowState::Playing && config_.onMapTrigger) {
            for (const auto* entidade : mapTriggers_.update(map_, game_.player().position)) {
                config_.onMapTrigger(*entidade, *this);
            }
        }
        // Atualiza ciclo dinâmico de dia/noite, astros celestes, tochas do mapa e iluminação de ambiente
        if (config_.dayNightConfig.enabled && scene_) {
            dayNightCycle_.update(dt);
            const auto& env = dayNightCycle_.currentState();
            scene_->lighting().setAmbientLight(env.ambientLight);
            scene_->lighting().setLightColor("MainLight", env.sunColor, env.sunColor * 0.25F);
            scene_->lighting().setLightDirection("MainLight", env.sunDirection);
            scene_->setBackgroundColor(env.skyColor);
            if (env.fogDensity > 0.0F) {
                scene_->lighting().setFog(env.fogColor, env.fogDensity);
            }
            if (!env.skyMaterialName.empty() && env.skyMaterialName != currentSkyMaterial_) {
                currentSkyMaterial_ = env.skyMaterialName;
                scene_->setSkyDome(currentSkyMaterial_, 12.0F, 6.0F);
                core::logInfo("Ceu atualizado para a fase " + std::string(gameplay::dayPhaseToString(env.phase)) +
                              ": material '" + currentSkyMaterial_ + "'");
            }
            if (sunNode_) {
                if (env.sunVisibility > 0.005F) {
                    sunNode_->setPosition(env.sunPosition.x, env.sunPosition.y, env.sunPosition.z);
                    const float sScale = 5.4F * (0.75F + 0.25F * env.sunVisibility);
                    sunNode_->setScale(sScale, sScale, sScale);
                    sunNode_->setOrientation(0.18F, dynamicIdleTimer_ * 0.08F, 0.0F);
                    sunNode_->setVisible(true);
                } else {
                    sunNode_->setVisible(false);
                }
            }
            if (moonNode_) {
                if (env.moonVisibility > 0.005F) {
                    moonNode_->setPosition(env.moonPosition.x, env.moonPosition.y, env.moonPosition.z);
                    const float mScale = 4.6F * (0.75F + 0.25F * env.moonVisibility);
                    moonNode_->setScale(mScale, mScale, mScale);
                    moonNode_->setOrientation(0.12F, dynamicIdleTimer_ * 0.04F, 0.0F);
                    moonNode_->setVisible(true);
                } else {
                    moonNode_->setVisible(false);
                }
            }
            onDayNightUpdated(env);
        }

        // Anima tochas dinâmicas carregadas do mapa (.map) com chama vibrando e iluminação oscilante ao redor
        torchFlickerTimer_ += (dt > 0.0F ? dt : 0.016F);
        if (scene_ && !mapTorches_.empty()) {
            for (std::size_t i = 0; i < mapTorches_.size(); ++i) {
                const auto& torch = mapTorches_[i];
                const float phase = static_cast<float>(i) * 1.93F;
                const float wave1 = std::sin(torchFlickerTimer_ * 13.5F + phase);
                const float wave2 = std::cos(torchFlickerTimer_ * 23.0F + phase * 1.7F);
                const float wave3 = std::sin(torchFlickerTimer_ * 31.0F + phase * 0.6F);

                const float intensity = 0.92F + 0.22F * (0.5F * wave1 + 0.3F * wave2 + 0.2F * wave3);
                const float warmShift = 0.08F * wave2;
                const renderer::Color dynamicLightColor{
                    torch.baseColor.r * intensity,
                    torch.baseColor.g * (intensity + warmShift),
                    torch.baseColor.b * (intensity - warmShift * 0.5F),
                    1.0F
                };
                scene_->lighting().setPointLightColor(torch.name, dynamicLightColor, dynamicLightColor * 0.25F);

                const float lightSwayX = wave1 * 0.14F + wave3 * 0.05F;
                const float lightSwayY = 0.48F + std::abs(wave2) * 0.16F;
                const float lightSwayZ = wave2 * 0.14F - wave1 * 0.05F;
                scene_->lighting().setPointLightPosition(
                    torch.name,
                    {torch.position.x + lightSwayX, torch.position.y + lightSwayY, torch.position.z + lightSwayZ});

                if (torch.outerFlameNode) {
                    const float sx = 0.36F + wave2 * 0.07F;
                    const float sy = 0.68F + wave1 * 0.18F + std::abs(wave3) * 0.10F;
                    const float sz = 0.36F - wave2 * 0.06F;
                    torch.outerFlameNode->setScale(sx, sy, sz);
                    torch.outerFlameNode->setPosition(
                        torch.position.x + wave1 * 0.04F,
                        torch.position.y + 0.14F + sy * 0.45F,
                        torch.position.z + wave2 * 0.04F);
                    torch.outerFlameNode->setOrientation(wave2 * 0.15F, torchFlickerTimer_ * 3.5F + phase, wave1 * 0.15F);
                }
                if (torch.innerCoreNode) {
                    const float cx = 0.21F + wave3 * 0.04F;
                    const float cy = 0.48F + wave2 * 0.14F;
                    torch.innerCoreNode->setScale(cx, cy, cx);
                    torch.innerCoreNode->setPosition(
                        torch.position.x - wave2 * 0.025F,
                        torch.position.y + 0.12F + cy * 0.42F,
                        torch.position.z + wave1 * 0.025F);
                    torch.innerCoreNode->setOrientation(-wave1 * 0.12F, -torchFlickerTimer_ * 5.0F + phase, wave2 * 0.12F);
                }
                if (torch.emberNode1) {
                    const float cycle1 = std::fmod(torchFlickerTimer_ * 1.8F + phase, 1.0F);
                    const float eScale1 = (1.0F - cycle1) * 0.16F;
                    torch.emberNode1->setPosition(
                        torch.position.x + std::sin(cycle1 * 8.0F + phase) * 0.14F,
                        torch.position.y + 0.40F + cycle1 * 1.15F,
                        torch.position.z + std::cos(cycle1 * 8.0F + phase) * 0.14F);
                    torch.emberNode1->setScale(eScale1, eScale1 * 1.4F, eScale1);
                }
                if (torch.emberNode2) {
                    const float cycle2 = std::fmod(torchFlickerTimer_ * 2.3F + phase + 0.5F, 1.0F);
                    const float eScale2 = (1.0F - cycle2) * 0.13F;
                    torch.emberNode2->setPosition(
                        torch.position.x + std::cos(cycle2 * 9.0F + phase) * 0.16F,
                        torch.position.y + 0.45F + cycle2 * 1.30F,
                        torch.position.z - std::sin(cycle2 * 9.0F + phase) * 0.16F);
                    torch.emberNode2->setScale(eScale2, eScale2 * 1.4F, eScale2);
                }
            }
        }

        // Atualiza luzes pontuais de aura/noite dos monstros dinâmicos
        if (scene_) {
            const auto& env = dayNightCycle_.currentState();
            const float nightFactor = config_.dayNightConfig.enabled
                ? std::clamp(env.moonVisibility * 1.3F + (1.0F - env.sunVisibility) * 0.6F, 0.25F, 1.0F)
                : 0.65F;
            for (const auto& monster : dynamicMonsters_) {
                const std::string lightName = "NpcNightLight_" + monster.name;
                if (monster.alive && monster.nightLight.enabled) {
                    const physics::Vector3 pos{
                        monster.currentPosition.x,
                        monster.currentPosition.y + monster.nightLight.heightOffset,
                        monster.currentPosition.z
                    };
                    const float pulse = 0.88F + std::abs(std::sin(torchFlickerTimer_ * 5.0F + monster.idlePhase)) * 0.24F;
                    const renderer::Color effectiveColor = monster.nightLight.color * (nightFactor * pulse);
                    scene_->lighting().createPointLight(lightName, pos, effectiveColor, monster.nightLight.range);
                } else {
                    scene_->lighting().destroyPointLight(lightName);
                }
            }
        }

        const auto& player = game_.player();
        if (camera_) {
            const float eyeHeight = player.crouching ? (config_.cameraEyeHeight * 0.55F) : config_.cameraEyeHeight;
            float shakeX = 0.0F;
            float shakeY = 0.0F;
            if (cameraShakeTimer_ > 0.0F) {
                cameraShakeTimer_ = std::max(0.0F, cameraShakeTimer_ - dt);
                const float shakeFactor = cameraShakeTimer_ * cameraShakeIntensity_;
                shakeX = std::sin(dynamicIdleTimer_ * 35.0F) * 0.05F * shakeFactor;
                shakeY = std::cos(dynamicIdleTimer_ * 42.0F) * 0.05F * shakeFactor;
            }
            ensureLocalAvatar();
            if (localAvatar_.root) {
                localAvatar_.root->setPosition(player.position.x, player.position.y, player.position.z);
                localAvatar_.root->setOrientation(0.0F, player.yaw, 0.0F);
                localAvatar_.root->setVisible(thirdPersonCamera_);
            }
            if (thirdPersonCamera_) {
                FpsCameraController::updateThirdPerson(
                    *camera_,
                    {player.position.x + shakeX, player.position.y, player.position.z},
                    eyeHeight + shakeY,
                    player.pitch,
                    player.yaw,
                    4.2F,
                    1.0F,
                    &map_.bounds.minimum,
                    &map_.bounds.maximum);
            } else {
                FpsCameraController::update(*camera_, {player.position.x + shakeX, player.position.y, player.position.z}, eyeHeight + shakeY, player.pitch, player.yaw);
            }
        }
        if (config_.onNetworkTick) {
            config_.onNetworkTick(dt, *this);
        }

        const auto& npcs = game_.npcs();
        std::array<FpsTargetStateView, 4> targetViews{};
        for (std::size_t i = 0; i < 4; ++i) {
            targetViews[i] = {
                npcs[i].position,
                npcs[i].alive,
                npcs[i].material,
                game_.targetDestructionState(i),
                game_.targetFragmentsCreated(i)
            };
        }

        if (debrisWorld_) {
            debrisWorld_->step(dt);
            if (config_.showStaticTargetsInScene) {
                const auto targets = targetPresenter_.getCylinderTargets(debrisWorld_.get(), targetViews);
                const std::size_t hitIndex = projectilePresenter_.checkHits(
                    *debrisWorld_, game_.projectile().active, targets, config_.projectileRadius);
                if (hitIndex < targets.size()) {
                    game_.resolveProjectileHit(hitIndex);
                }
            }

            // Colisão de projétil balístico com as criaturas dinâmicas
            if (game_.projectile().active) {
                const auto& proj = game_.projectile();
                for (auto& monster : dynamicMonsters_) {
                    if (!monster.alive) continue;
                    const physics::Vector3 center{
                        monster.currentPosition.x,
                        monster.currentPosition.y + monster.boxHalfExtent.y,
                        monster.currentPosition.z
                    };
                    const float collRadius = std::max(monster.boxHalfExtent.x, monster.boxHalfExtent.z) + config_.projectileRadius + 0.25F;
                    if (proj.position.distanceSquared(center) <= collRadius * collRadius) {
                        const float pLen = proj.velocity.length();
                        const physics::Vector3 pDir = pLen > 0.01F ? (proj.velocity * (1.0F / pLen)) : physics::Vector3{0.0F, 0.0F, 1.0F};

                        // Avalia defesa tática esporádica do bot contra o projétil balístico
                        gameplay::AttackContext attackCtx;
                        attackCtx.attackerPosition = player.position;
                        attackCtx.targetPosition = monster.currentPosition;
                        attackCtx.attackDirection = pDir;
                        attackCtx.isHitscan = false;
                        attackCtx.rawDamage = 65.0F;

                        static std::mt19937_64 projDefRng(54321ULL);
                        std::uniform_real_distribution<float> defDist(0.0F, 1.0F);
                        const float roll = defDist(projDefRng);

                        auto defResult = monster.defense.tryDefend(attackCtx, roll);
                        if (defResult.defended) {
                            monster.defenseReactionTimer = 0.6F;
                            if (!defResult.soundEffect.empty()) {
                                audio_.play(defResult.soundEffect, {});
                            }

                            if (defResult.reaction == gameplay::DefenseReactionKind::Dodge) {
                                // Monstro desvia: o projétil continua em voo e atinge o chão/parede atrás
                                monster.currentPosition += defResult.dodgeOffset;
                                const float botR = std::max(monster.boxHalfExtent.x, monster.boxHalfExtent.z);
                                monster.currentPosition.x = std::clamp(monster.currentPosition.x, map_.bounds.minimum.x + botR, map_.bounds.maximum.x - botR);
                                monster.currentPosition.z = std::clamp(monster.currentPosition.z, map_.bounds.minimum.z + botR, map_.bounds.maximum.z - botR);
                                if (monster.node) {
                                    monster.node->setPosition(monster.currentPosition.x, monster.currentPosition.y, monster.currentPosition.z);
                                }

                                lastCombatHitText_ = defResult.feedbackMessage;
                                lastCombatHitTimer_ = 2.5F;
                                core::logInfo("Bot se esquivou do projetil balistico: " + monster.name + " via " + defResult.abilityName);
                                continue;
                            } else if (defResult.reaction == gameplay::DefenseReactionKind::Block) {
                                // Monstro bloqueia: explode na blindagem com dano massivamente absorvido
                                const float damage = 65.0F * defResult.damageMultiplier * (1.0F - monster.power.damageResistance);
                                monster.health -= damage;
                                monster.hitReactionTimer = 0.35F;
                                monster.hitImpulse = pDir * 0.10F;
                                game_.expireProjectile();

                                lastCombatHitText_ = defResult.feedbackMessage + " [HP: " +
                                                     std::to_string(static_cast<int>(monster.health)) + "/" +
                                                     std::to_string(static_cast<int>(monster.maxHealth)) + "]";
                                lastCombatHitTimer_ = 2.5F;
                                core::logInfo("Bot bloqueou o projetil: " + monster.name + " via " + defResult.abilityName);

                                if (monster.aiController) {
                                    monster.aiController->onDamagedByPlayer(game_.player().position);
                                }
                            }
                        } else {
                            // Dano pleno se a defesa não foi acionada
                            const float damage = 65.0F * (1.0F - monster.power.damageResistance);
                            monster.health -= damage;
                            monster.hitReactionTimer = 0.55F;
                            monster.hitImpulse = pDir * 0.22F;
                            game_.expireProjectile();
                            playMonsterHitSound(monster);
                            if (monster.aiController) {
                                monster.aiController->onDamagedByPlayer(game_.player().position);
                            }
                            playerTelemetry_.recordEvent({
                                .kind = ai::neural::CombatEventKind::PlayerDamagedBot,
                                .timestamp = dynamicIdleTimer_,
                                .damage = damage
                            });
                            playerBehaviorModel_.notifyBotTookDamage(damage);
                            if (neuralAiEnabled_) {
                                tacticalPolicy_.recordReward(lastBanditAction_, lastBanditContext_, -0.3F);
                            }

                            lastCombatHitText_ = "GOLPE PROJETIL: " + monster.name + " [" + monster.power.elementName + "] HP: " +
                                                 std::to_string(static_cast<int>(monster.health)) + "/" +
                                                 std::to_string(static_cast<int>(monster.maxHealth));
                            lastCombatHitTimer_ = 2.5F;
                        }

                        checkBossEnrage(monster);

                        if (monster.health <= 0.0F) {
                            monster.health = 0.0F;
                            monster.alive = false;
                            monster.defeatTimer = 0.01F;
                            if (debrisWorld_ && monster.physicsBody != 0) {
                                debrisWorld_->destroyBody(monster.physicsBody);
                                monster.physicsBody = 0;
                            }
                            if (!monster.defeatSound.empty()) {
                                audio_.play(monster.defeatSound, {});
                            }
                            core::logInfo("CRIATURA DERROTADA POR PROJETIL: " + monster.name);
                        }
                        break;
                    }
                }
            }

            projectilePresenter_.updateScene(*debrisWorld_, game_.projectile().active);
        }

        targetPresenter_.sync(
            config_.showStaticTargetsInScene ? debrisWorld_.get() : nullptr,
            targetViews,
            visibleFragmentBudget_,
            game_.lastDestructionEvent(),
            dt);

        // Atualiza projéteis de magia das criaturas contra o jogador
        const physics::Vector3 playerChest{player.position.x, player.position.y + 0.9F, player.position.z};
        for (auto& p : spellProjectiles_) {
            if (!p.active) continue;
            p.lifetime += dt;
            if (p.lifetime >= p.maxLifetime) {
                p.active = false;
                if (p.node) p.node->setVisible(false);
                continue;
            }

            p.position = p.position + (p.velocity * dt);
            if (p.node) {
                p.node->setPosition(p.position.x, p.position.y, p.position.z);
            }

            // Colisão do projétil de magia com o jogador
            const float hitDistSq = p.position.distanceSquared(playerChest);
            const float hitRadius = p.radius + 0.45F;
            if (hitDistSq <= hitRadius * hitRadius) {
                p.active = false;
                if (p.node) p.node->setVisible(false);
                applyPlayerDamage(p.damage, p.spellName);
                break;
            }

            // Verifica se o projétil saiu dos limites da arena
            if (p.position.x < map_.bounds.minimum.x - 1.0F || p.position.x > map_.bounds.maximum.x + 1.0F ||
                p.position.z < map_.bounds.minimum.z - 1.0F || p.position.z > map_.bounds.maximum.z + 1.0F) {
                p.active = false;
                if (p.node) p.node->setVisible(false);
            }
        }

        // Sincroniza monstros dinâmicos (IA tática com steering, respiração, reação a tiros e derrota mística)
        dynamicIdleTimer_ += dt;
        const float playerYaw = game_.player().yaw;
        const physics::Vector3 playerForward{std::sin(playerYaw), 0.0F, std::cos(playerYaw)};

        // Registra telemetria cinemática do jogador para aprendizado e predição autossupervisionada
        ai::neural::PlayerTelemetrySample sample;
        sample.timestamp = dynamicIdleTimer_;
        sample.position = player.position;
        sample.velocity = (dt > 0.0001F) ? ((player.position - lastPlayerPos_) * (1.0F / dt)) : physics::Vector3{};
        sample.forward = playerForward;
        sample.yaw = player.yaw;
        sample.pitch = player.pitch;
        sample.healthRatio = player.health / 100.0F;
        sample.grounded = player.grounded;
        sample.crouching = player.crouching;
        sample.isFiring = input_.fire;
        sample.isFlying = game_.flight().active();
        playerTelemetry_.recordSample(sample);
        lastPlayerPos_ = player.position;

        if (neuralAiEnabled_) {
            playerBehaviorModel_.update(dt, playerTelemetry_);
        }

        for (auto& monster : dynamicMonsters_) {
            if (!monster.node) continue;

            // Atualiza temporizadores do perfil defensivo e efeito de reação
            monster.defense.update(dt);
            if (monster.defenseReactionTimer > 0.0F) {
                monster.defenseReactionTimer = std::max(0.0F, monster.defenseReactionTimer - dt);
            }

            // Animação de derrota / afundamento suave no solo
            if (monster.defeatTimer > 0.0F) {
                if (config_.onMonsterUpdated) config_.onMonsterUpdated(monster, dt);
                monster.defeatTimer += dt;
                if (monster.isSprite) {
                    const float fall = std::min(1.4F, monster.defeatTimer * 1.2F);
                    const float shrink = std::max(0.01F, 1.0F - monster.defeatTimer * 0.45F);
                    monster.node->setPosition(monster.currentPosition.x, monster.currentPosition.y - fall, monster.currentPosition.z);
                    monster.node->setScale(shrink, shrink, shrink);
                }
                if (monster.defeatTimer > 2.5F) {
                    monster.node->setVisible(false);
                }
                continue;
            }

            if (monster.alive) {
                // Executa ciclo de decisão e locomoção da IA passando a posição de origem
                if (monster.aiController) {
                    if (neuralAiEnabled_ && playerTelemetry_.hasSamples()) {
                        const auto eval = playerBehaviorModel_.evaluate(monster.currentPosition, playerTelemetry_.latestSample());
                        lastPlayerEval_ = eval;

                        ai::neural::TacticalPolicyContext ctx;
                        ctx.distanceToPlayer = monster.currentPosition.distance(game_.player().position);
                        ctx.botHealthRatio = monster.maxHealth > 0.0F ? (monster.health / monster.maxHealth) : 1.0F;
                        ctx.playerVulnerability = eval.vulnerabilityScore;
                        ctx.playerThreat = eval.threatScore;
                        ctx.motionConfidence = eval.motionConfidence;
                        ctx.isPlayerGrounded = game_.player().grounded;
                        ctx.isPlayerAimingAtBot = eval.isAimingAtTarget;

                        ai::neural::BotImperfectionProfile profile;
                        const auto action = tacticalPolicy_.selectAction(ctx, profile, policyRng_);
                        lastBanditContext_ = ctx;
                        lastBanditAction_ = action;

                        monster.aiController->setNeuralEvaluation(
                            eval.vulnerabilityScore,
                            eval.threatScore,
                            eval.predictedPosition,
                            ai::neural::tacticalActionToString(action),
                            eval.motionConfidence
                        );
                    }

                    monster.aiController->setHealthRatio(monster.health / monster.maxHealth);
                    const auto steering = monster.aiController->tick(
                        monster.currentPosition,
                        monster.currentYaw,
                        game_.player().position,
                        playerForward,
                        dt,
                        monster.basePosition);
                    if (steering.hasGoal) {
                        // 1. Verificação de subida de escadas verticais (ladders)
                        bool climbingLadder = false;
                        for (const auto& ladder : traversalLadders_) {
                            const float dx = std::abs(monster.currentPosition.x - ladder.bottomCenter.x);
                            const float dz = std::abs(monster.currentPosition.z - ladder.bottomCenter.z);
                            const float halfW = ladder.width * 0.5F + 0.6F;
                            const float halfD = ladder.depth * 0.5F + 0.6F;
                            if (dx <= halfW && dz <= halfD) {
                                if (monster.currentPosition.y >= ladder.bottomCenter.y - 0.2F &&
                                    monster.currentPosition.y <= ladder.bottomCenter.y + ladder.height + 0.6F) {
                                    if (game_.player().position.y > monster.currentPosition.y + 0.3F) {
                                        monster.currentPosition.y += 3.4F * dt;
                                        if (monster.currentPosition.y >= ladder.bottomCenter.y + ladder.height) {
                                            monster.currentPosition.y = ladder.bottomCenter.y + ladder.height;
                                            monster.currentPosition.x += -ladder.outwardNormal.x * 0.8F;
                                            monster.currentPosition.z += -ladder.outwardNormal.z * 0.8F;
                                        }
                                        climbingLadder = true;
                                        break;
                                    } else if (game_.player().position.y < monster.currentPosition.y - 0.5F) {
                                        monster.currentPosition.y = std::max(ladder.bottomCenter.y, monster.currentPosition.y - 3.4F * dt);
                                        climbingLadder = true;
                                        break;
                                    }
                                }
                            }
                        }

                        // 2. Locomoção cinemática no solo: degraus (step-up até 0.45m), rampas e paredes
                        if (!climbingLadder) {
                            gameplay::KinematicEnvironment env{
                                .bounds = {
                                    .minimum = {map_.bounds.minimum.x, map_.bounds.minimum.y, map_.bounds.minimum.z},
                                    .maximum = {map_.bounds.maximum.x, map_.bounds.maximum.y, map_.bounds.maximum.z}
                                },
                                .obstacles = traversalBoxes_,
                                .ramps = traversalRamps_,
                                .maxStepHeight = 0.45F,
                                .playerRadius = std::max(monster.boxHalfExtent.x, monster.boxHalfExtent.z),
                                .playerHeight = monster.boxHalfExtent.y * 2.0F
                            };
                            gameplay::TraversalVector curPos{monster.currentPosition.x, monster.currentPosition.y, monster.currentPosition.z};
                            gameplay::TraversalVector desMove{steering.linearVelocity.x * dt, 0.0F, steering.linearVelocity.z * dt};
                            const auto stepRes = gameplay::resolveKinematicMovement(curPos, desMove, env);
                            monster.currentPosition.x = stepRes.newPosition.x;
                            monster.currentPosition.y = stepRes.newPosition.y;
                            monster.currentPosition.z = stepRes.newPosition.z;
                        }

                        // Garante que o bot NUNCA ultrapasse os limites da arena
                        const float botR = std::max(monster.boxHalfExtent.x, monster.boxHalfExtent.z);
                        monster.currentPosition.x = std::clamp(monster.currentPosition.x, map_.bounds.minimum.x + botR, map_.bounds.maximum.x - botR);
                        monster.currentPosition.z = std::clamp(monster.currentPosition.z, map_.bounds.minimum.z + botR, map_.bounds.maximum.z - botR);

                        monster.currentYaw = steering.desiredYaw;
                    }

                    // Disparo de magia da criatura ou golpe de proximidade
                    monster.shootCooldown = std::max(0.0F, monster.shootCooldown - dt);
                    const float distToPlayer = monster.currentPosition.distance(game_.player().position);

                    // Quando o jogador se aproxima, o monstro volta sua atenção diretamente para ele
                    if (distToPlayer <= 10.0F) {
                        const physics::Vector3 toPlayer = game_.player().position - monster.currentPosition;
                        if (toPlayer.x * toPlayer.x + toPlayer.z * toPlayer.z > 0.001F) {
                            monster.currentYaw = std::atan2(toPlayer.x, toPlayer.z);
                        }
                    }

                    const float meleeRange = std::max(2.5F, monster.aiController->config().engageDistance + 0.3F);
                    if (distToPlayer <= meleeRange && monster.shootCooldown <= 0.0F) {
                        applyPlayerDamage(14.0F, "Golpe de " + monster.name);
                        monster.shootCooldown = 1.4F;
                    } else if (monster.aiController->canShoot(distToPlayer) && monster.shootCooldown <= 0.0F) {
                        fireMonsterSpell(monster, game_.player().position);
                        monster.shootCooldown = monster.shootInterval;
                    }

                    // Lógica multifásica e telegrafia de habilidades de chefes
                    if (monster.isBoss && monster.alive) {
                        monster.bossSpecialCooldown = std::max(0.0F, monster.bossSpecialCooldown - dt);

                        if (monster.bossSpecialCooldown <= 0.0F && monster.pendingBossSpecial == 0) {
                            if (config_.onBossEvaluateSpecial) {
                                config_.onBossEvaluateSpecial(monster, distToPlayer, *this);
                            }
                        }

                        if (monster.telegraphTimer > 0.0F) {
                            monster.telegraphTimer = std::max(0.0F, monster.telegraphTimer - dt);
                            if (monster.telegraphTimer <= 0.0F && monster.pendingBossSpecial > 0) {
                                executeBossSpecialAttack(monster, game_.player().position);
                                monster.pendingBossSpecial = 0;
                            }
                        }
                    }
                }

                float hitFactor = 0.0F;
                if (monster.hitReactionTimer > 0.0F) {
                    monster.hitReactionTimer = std::max(0.0F, monster.hitReactionTimer - dt);
                    hitFactor = monster.hitReactionTimer / 0.45F;
                }

                // Orientação Cilíndrica 2.5D estilo Doom 1/2 e Warhammer 40k: Boltgun:
                // O plano do sprite sempre encara o jogador no plano horizontal (Y-axis billboard)
                const float toPlayerX = game_.player().position.x - monster.currentPosition.x;
                const float toPlayerZ = game_.player().position.z - monster.currentPosition.z;
                const float distToPlayerSq = toPlayerX * toPlayerX + toPlayerZ * toPlayerZ;
                float billboardYaw = monster.currentYaw;
                if (monster.isSprite && distToPlayerSq > 0.0001F) {
                    billboardYaw = std::atan2(toPlayerX, toPlayerZ);
                }

                // Efeito dinâmico de passada / bob rítmico e squash & stretch de dano retrô
                const bool isMoving = (distToPlayerSq <= 484.0F && distToPlayerSq >= 4.0F);
                const float bob = !monster.isSprite ? 0.0F : (isMoving ?
                    (std::abs(std::sin(dynamicIdleTimer_ * 10.0F + monster.idlePhase)) * 0.06F) :
                    (std::sin(dynamicIdleTimer_ * 2.2F + monster.idlePhase) * 0.02F));

                const float hitSquash = (monster.isSprite && hitFactor > 0.0F) ? (1.0F + hitFactor * 0.22F) : 1.0F;

                monster.node->setScale(1.0F * hitSquash, 1.0F / hitSquash, 1.0F);
                monster.node->setOrientation(0.0F, billboardYaw, 0.0F);
                monster.node->setPosition(monster.currentPosition.x + monster.hitImpulse.x * hitFactor,
                                          monster.currentPosition.y + bob,
                                          monster.currentPosition.z + monster.hitImpulse.z * hitFactor);
                if (config_.onMonsterUpdated) config_.onMonsterUpdated(monster, dt);
            }
        }

        // Atualiza animação de flash de dano nas 4 bordas da tela
        if (damageFlashTimer_ > 0.0F) {
            damageFlashTimer_ = std::max(0.0F, damageFlashTimer_ - dt);
            const float alpha = damageFlashTimer_ / 0.55F;
            const float thickness = 0.035F * alpha * damageFlashIntensity_;
            if (damageBorderTopNode_) {
                damageBorderTopNode_->setScale(0.72F, thickness, 0.01F);
                damageBorderTopNode_->setVisible(true);
            }
            if (damageBorderBottomNode_) {
                damageBorderBottomNode_->setScale(0.72F, thickness, 0.01F);
                damageBorderBottomNode_->setVisible(true);
            }
            if (damageBorderLeftNode_) {
                damageBorderLeftNode_->setScale(thickness, 0.48F, 0.01F);
                damageBorderLeftNode_->setVisible(true);
            }
            if (damageBorderRightNode_) {
                damageBorderRightNode_->setScale(thickness, 0.48F, 0.01F);
                damageBorderRightNode_->setVisible(true);
            }
            damageBordersActive_ = true;
        } else if (damageBordersActive_) {
            damageBordersActive_ = false;
            if (damageBorderTopNode_) damageBorderTopNode_->setVisible(false);
            if (damageBorderBottomNode_) damageBorderBottomNode_->setVisible(false);
            if (damageBorderLeftNode_) damageBorderLeftNode_->setVisible(false);
            if (damageBorderRightNode_) damageBorderRightNode_->setVisible(false);
        }

        // Atualiza a barra visual 3D de estamina na base da tela durante a partida
        if (staminaBarBgNode_ && staminaBarFillNode_) {
            if (flowState_ == GameFlowState::Playing) {
                const float maxStam = (player.maxStamina > 0.001F) ? player.maxStamina : 100.0F;
                const float stamRatio = std::clamp(player.stamina / maxStam, 0.0F, 1.0F);
                constexpr float kMaxBarWidth = 0.236F;
                const float fillWidth = std::max(0.002F, kMaxBarWidth * stamRatio);
                const float leftAlignOffset = -0.5F * (kMaxBarWidth - fillWidth);

                staminaBarBgNode_->setVisible(true);
                staminaBarFillNode_->setPosition(leftAlignOffset, -0.185F, -0.318F);
                staminaBarFillNode_->setScale(fillWidth, 0.0065F, 0.002F);
                staminaBarFillNode_->setVisible(stamRatio > 0.005F);

                if (staminaBarFillMesh_) {
                    if (player.staminaExhausted) {
                        staminaBarFillMesh_->setMaterialName("NimboStaminaBarExhaustedMaterial");
                    } else if (stamRatio < 0.35F) {
                        staminaBarFillMesh_->setMaterialName("NimboStaminaBarWarnMaterial");
                    } else {
                        staminaBarFillMesh_->setMaterialName("NimboStaminaBarFillMaterial");
                    }
                }
            } else {
                staminaBarBgNode_->setVisible(false);
                staminaBarFillNode_->setVisible(false);
            }
        }

        updateStatus(dt);
    }

    /// Atualiza telemetria e HUD com o estado atual da simulação.
    /// Atualiza mensagens e indicadores de telemetria no HUD.
    virtual void updateStatus(float dt = 0.0F) {
        if (!hud_) return;
        if (flowState_ != GameFlowState::Playing) {
            return;
        }

        if (lastCombatHitTimer_ > 0.0F) {
            lastCombatHitTimer_ = std::max(0.0F, lastCombatHitTimer_ - dt);
        }
        if (lastDamageTimer_ > 0.0F) {
            lastDamageTimer_ = std::max(0.0F, lastDamageTimer_ - dt);
        }

        const auto& player = game_.player();
        const bool projectileWeapon = game_.weapon() == WeaponKind::Projectile;
        const auto& flight = game_.flight();
        const auto& teleport = game_.teleport();

        std::string modeStr = config_.walkModeName;
        if (game_.ladder().onLadder()) {
            modeStr = config_.ladderModeName;
        } else if (flight.active()) {
            const int flightPercent = static_cast<int>(std::round(flight.energyRatio() * 100.0F));
            modeStr = config_.flightModeName + " (" + std::to_string(flightPercent) + "%)";
        } else if (player.sprinting) {
            modeStr = config_.sprintModeName;
        }

        const auto metrics = debrisWorld_ ? debrisWorld_->metrics() : physics::PhysicsMetrics{};
        const std::size_t visibleFragments = targetPresenter_.countActiveDebris();

        std::string targetStatus = game_.npcs()[0].alive ? config_.primaryAliveStatus : config_.primaryDefeatedStatus;
        if (lastCombatHitTimer_ > 0.0F && !lastCombatHitText_.empty()) {
            targetStatus = lastCombatHitText_;
        }

        std::string neuralIndicator;
        if (neuralAiEnabled_) {
            const int confPct = static_cast<int>(std::clamp(lastPlayerEval_.motionConfidence, 0.0F, 1.0F) * 100.0F);
            const int vulnPct = static_cast<int>(std::clamp(lastPlayerEval_.vulnerabilityScore, 0.0F, 1.0F) * 100.0F);
            const int threatPct = static_cast<int>(std::clamp(lastPlayerEval_.threatScore, 0.0F, 1.0F) * 100.0F);
            neuralIndicator = "[IA NEURAL F9: ON | Pred: " + std::to_string(confPct) +
                              "% | Vuln: " + std::to_string(vulnPct) +
                              "% | Ameaca: " + std::to_string(threatPct) + "%]";
        } else {
            neuralIndicator = "[IA NEURAL F9: OFF]";
        }

        const FpsHudState hudState{
            .modeDescription = modeStr,
            .playerElevationY = player.position.y,
            .playerHealth = player.health,
            .playerMaxHealth = 100.0F,
            .playerStamina = player.stamina,
            .playerMaxStamina = player.maxStamina,
            .playerSprinting = player.sprinting,
            .playerStaminaExhausted = player.staminaExhausted,
            .lastDamageTaken = (lastDamageTimer_ > 0.0F) ? lastDamageTaken_ : 0.0F,
            .lastDamageSource = (lastDamageTimer_ > 0.0F) ? lastDamageSource_ : "",
            .totalDamageTaken = totalDamageTaken_,
            .ammoText = "INF",
            .primaryTargetStatus = targetStatus,
            .activeWeaponName = (config_.onActiveWeaponName && !config_.onActiveWeaponName().empty())
                ? config_.onActiveWeaponName()
                : (projectileWeapon ? config_.projectileWeaponName : config_.hitscanWeaponName),
            .bodyFollowsView = player.bodyFollowsView,
            .jumpStrengthName = std::string(jumpStrengthName(player.jumpStrength)),
            .invertMouseX = inputBridge_.invertMouseX(),
            .invertMouseY = inputBridge_.invertMouseY(),
            .flightActive = flight.active(),
            .flightEnergyRatio = flight.energyRatio(),
            .teleportReady = teleport.ready(),
            .teleportCooldownRemaining = teleport.cooldownRemaining(),
            .physicsMetrics = metrics,
            .visibleFragments = visibleFragments,
            .visibleFragmentBudget = visibleFragmentBudget_,
            .neuralStatus = neuralIndicator,
            .timeStatus = config_.dayNightConfig.enabled ? dayNightCycle_.formatStatus() : "",
            .bossName = [&]() -> std::string {
                for (const auto& m : dynamicMonsters_) {
                    if (m.isBoss && m.alive) return m.name;
                }
                return "";
            }(),
            .bossHealth = [&]() -> float {
                for (const auto& m : dynamicMonsters_) {
                    if (m.isBoss && m.alive) return m.health;
                }
                return 0.0F;
            }(),
            .bossMaxHealth = [&]() -> float {
                for (const auto& m : dynamicMonsters_) {
                    if (m.isBoss && m.alive) return m.maxHealth;
                }
                return 0.0F;
            }(),
            .bossPhase = [&]() -> int {
                for (const auto& m : dynamicMonsters_) {
                    if (m.isBoss && m.alive) return m.bossPhase;
                }
                return 1;
            }(),
            .extraStatus = config_.onExtraHudStatus ? config_.onExtraHudStatus() : std::string{}
        };

        FpsHudPresenter::update(*hud_, hudState);
    }

    /// Inicia tremor de câmera por duração e intensidade em segundos.
    /// Inicia tremor de câmera com duração e intensidade configuráveis.
    void triggerCameraShake(float duration = 1.0F, float intensity = 1.5F) noexcept {
        cameraShakeTimer_ = duration;
        cameraShakeIntensity_ = intensity;
    }

protected:
    static float smokeOption(const char* name) {
        const char* valor = std::getenv(name);
        if (!valor || !*valor) return 0.0F;
        char* fim = nullptr;
        const float numero = std::strtof(valor, &fim);
        if (fim == valor || *fim || !std::isfinite(numero) || numero < 0.0F) {
            core::logError(std::string("Valor inválido para ") + name + ": " + valor);
            return 0.0F;
        }
        return numero;
    }

    template <typename Service>
    static std::unique_ptr<Service> requireService(std::unique_ptr<Service> service, const char* name) {
        if (!service) throw std::runtime_error(std::string("Subsistema não disponível: ") + name);
        return service;
    }

    std::unique_ptr<ai::ITacticalBotAi> createBotAi(ai::TacticalBotConfig config, std::uint64_t seed) const {
        return requireService(config_.aiFactory ? config_.aiFactory(std::move(config), seed) : ai::createDefaultTacticalBotAi(std::move(config), seed), "IA");
    }

    void initCelestialBodies(renderer::IScene& scene) {
        if (!scene.rootNode()) return;
        sunNode_ = scene.rootNode()->createChildNode("CelestialSunNode");
        sunMesh_ = scene.createSphereMesh("CelestialSunMesh", "NimboSunMaterial", renderer::Color{1.0F, 0.96F, 0.85F, 1.0F}, 1.0F, 36, 36);
        if (sunNode_ && sunMesh_) {
            sunNode_->attachObject(sunMesh_);
            sunNode_->setScale(5.4F, 5.4F, 5.4F);
            sunNode_->setVisible(false);
        }

        moonNode_ = scene.rootNode()->createChildNode("CelestialMoonNode");
        moonMesh_ = scene.createSphereMesh("CelestialMoonMesh", "NimboMoonMaterial", renderer::Color{0.95F, 0.97F, 1.0F, 1.0F}, 1.0F, 36, 36);
        if (moonNode_ && moonMesh_) {
            moonNode_->attachObject(moonMesh_);
            moonNode_->setScale(4.6F, 4.6F, 4.6F);
            moonNode_->setVisible(false);
        }
        const auto& estado = dayNightCycle_.currentState();
        if (sunNode_) {
            sunNode_->setPosition(estado.sunPosition.x, estado.sunPosition.y, estado.sunPosition.z);
            sunNode_->setVisible(estado.sunVisibility > 0.005F);
        }
        if (moonNode_) {
            moonNode_->setPosition(estado.moonPosition.x, estado.moonPosition.y, estado.moonPosition.z);
            moonNode_->setVisible(estado.moonVisibility > 0.005F);
        }
    }

    FpsAppEnvironmentConfig config_{};
    renderer::IScene* scene_{nullptr};
    renderer::IHud* hud_{nullptr};

    FpsGame game_{};
    std::unique_ptr<audio::IAudio> audioOwner_{};
    audio::IAudio& audio_;
    audio::DestructionAudioRouter audioRouter_{};
    std::unique_ptr<persistence::ISaveStore> saveOwner_{};
    persistence::ISaveStore& saveStore_;
    std::uint64_t audioSequence_{0};

    std::unique_ptr<physics::IRigidBodyWorld> debrisWorld_{};
    world::MapDefinition map_{};
    std::size_t visibleFragmentBudget_{24};

    renderer::ICamera* camera_{nullptr};
    renderer::ISceneNode* cameraNode_{nullptr};

    std::vector<physics::IRigidBodyWorld::BodyHandle> indestructibleBodies_{};
    std::vector<renderer::ISceneNode*> arenaObjectNodes_{};
    std::vector<renderer::ISceneObject*> arenaManualObjects_{};
    std::vector<world::BuiltTorchInstance> mapTorches_{};
    float torchFlickerTimer_{0.0F};
    std::string currentSkyMaterial_{};
    renderer::ISceneNode* sunNode_{nullptr};
    renderer::ISceneObject* sunMesh_{nullptr};
    renderer::ISceneNode* moonNode_{nullptr};
    renderer::ISceneObject* moonMesh_{nullptr};

    FpsInputBridge inputBridge_{};
    FpsWeaponPresenter weaponPresenter_{};
    FpsProjectilePresenter projectilePresenter_{};
    FpsTargetPresenter<4, 24> targetPresenter_{};

    std::vector<DynamicMonsterInstance> dynamicMonsters_{};
    std::uint64_t nextScriptHandle_{0};
    MapTriggers mapTriggers_;
    float dynamicIdleTimer_{0.0F};
    std::string lastCombatHitText_{};
    float lastCombatHitTimer_{0.0F};

    std::vector<gameplay::TraversalBox> traversalBoxes_{};
    std::vector<gameplay::TraversalRamp> traversalRamps_{};
    std::vector<gameplay::LadderZone> traversalLadders_{};

    std::vector<MonsterSpellProjectile> spellProjectiles_{};
    float playerDeathTimer_{0.0F};
    ai::AiBackendKind currentAiBackend_{ai::AiBackendKind::BehaviorTreeCpp};
    DayNightCycle dayNightCycle_{};

    GameFlowState flowState_{GameFlowState::MainMenu};
    struct AvatarVisual {
        renderer::ISceneNode* root{nullptr};
        renderer::ISceneNode* bodyNode{nullptr};
        renderer::ISceneNode* headNode{nullptr};
    };

    void ensureLocalAvatar() {
        if (localAvatar_.root || !scene_) return;
        scene_->createMaterial("NimboPlayerAvatarBody", {0.22F, 0.72F, 0.34F, 1.0F});
        scene_->createMaterial("NimboPlayerAvatarHead", {0.95F, 0.80F, 0.62F, 1.0F});
        auto* rootParent = scene_->rootNode();
        if (!rootParent) return;
        localAvatar_.root = rootParent->createChildNode("LocalPlayer_Root");
        if (!localAvatar_.root) return;
        localAvatar_.bodyNode = localAvatar_.root->createChildNode("LocalPlayer_BodyNode");
        localAvatar_.headNode = localAvatar_.root->createChildNode("LocalPlayer_HeadNode");
        if (localAvatar_.bodyNode) {
            if (auto* bodyObj = scene_->createCubeMesh("LocalPlayer_Body", "NimboPlayerAvatarBody", {0.22F, 0.72F, 0.34F, 1.0F})) {
                localAvatar_.bodyNode->attachObject(bodyObj);
            }
            localAvatar_.bodyNode->setScale(0.58F, 1.15F, 0.36F);
            localAvatar_.bodyNode->setPosition(0.0F, 0.72F, 0.0F);
        }
        if (localAvatar_.headNode) {
            if (auto* headObj = scene_->createCubeMesh("LocalPlayer_Head", "NimboPlayerAvatarHead", {0.95F, 0.80F, 0.62F, 1.0F})) {
                localAvatar_.headNode->attachObject(headObj);
            }
            localAvatar_.headNode->setScale(0.42F, 0.42F, 0.42F);
            localAvatar_.headNode->setPosition(0.0F, 1.52F, 0.0F);
        }
        localAvatar_.root->setVisible(thirdPersonCamera_);
    }

    bool thirdPersonCamera_{false};
    AvatarVisual localAvatar_{};
    std::unordered_map<std::uint32_t, AvatarVisual> remoteAvatars_{};

    physics::Vector3 playerSpawnPos_{0.0F, 1.5F, 0.0F};
    float playerSpawnYaw_{3.14159265F};
    bool shouldQuit_{false};
    float smokeSeconds_{0.0F};
    int smokeSpawns_{0};
    bool smokeStarted_{false};

    float lastDamageTaken_{0.0F};
    std::string lastDamageSource_{};
    float lastDamageTimer_{0.0F};
    float totalDamageTaken_{0.0F};
    float damageFlashTimer_{0.0F};
    float damageFlashIntensity_{1.0F};
    bool damageBordersActive_{false};
    float cameraShakeTimer_{0.0F};
    float cameraShakeIntensity_{0.0F};
    float playerSlowdownTimer_{0.0F};

    renderer::ISceneNode* damageBorderTopNode_{nullptr};
    renderer::ISceneNode* damageBorderBottomNode_{nullptr};
    renderer::ISceneNode* damageBorderLeftNode_{nullptr};
    renderer::ISceneNode* damageBorderRightNode_{nullptr};
    renderer::ISceneObject* damageBorderTopMesh_{nullptr};
    renderer::ISceneObject* damageBorderBottomMesh_{nullptr};
    renderer::ISceneObject* damageBorderLeftMesh_{nullptr};
    renderer::ISceneObject* damageBorderRightMesh_{nullptr};
    renderer::ISceneNode* staminaBarBgNode_{nullptr};
    renderer::ISceneNode* staminaBarFillNode_{nullptr};
    renderer::ISceneObject* staminaBarBgMesh_{nullptr};
    renderer::ISceneObject* staminaBarFillMesh_{nullptr};

    InputSnapshot input_{};
    /// Lista de todas as instâncias dinâmicas de monstros carregadas no mapa.
    const std::vector<DynamicMonsterInstance>& dynamicMonsters() const noexcept { return dynamicMonsters_; }

    /// Caminho do asset XML da árvore de comportamento atualmente configurado.
    [[nodiscard]] const std::string& behaviorTreeAssetPath() const noexcept {
        return config_.behaviorTreeAssetPath;
    }

    /**
     * @brief Troca a árvore de comportamento de todos os monstros ativos carregando um novo arquivo/asset XML externo (Groot2).
     * @param filePath Caminho para o arquivo XML da árvore.
     */
    void setGlobalBehaviorTreeFile(const std::string& filePath) {
        config_.behaviorTreeAssetPath = filePath;
        for (auto& monster : dynamicMonsters_) {
            if (monster.aiController) {
                monster.aiController->loadBehaviorTreeFile(filePath);
            }
        }
    }

    /**
     * @brief Troca a árvore de comportamento de todos os monstros ativos definindo uma nova string XML.
     * @param xml String contendo o XML no formato BehaviorTree.CPP v4.
     */
    void setGlobalBehaviorTreeXml(std::string_view xml) {
        for (auto& monster : dynamicMonsters_) {
            if (monster.aiController) {
                monster.aiController->setBehaviorTreeXml(xml);
            }
        }
    }

    /// Estado atual da máquina de fluxo de jogo (Menu, Playing, PausedMenu, GameOverMenu).

    [[nodiscard]] GameFlowState flowState() const noexcept { return flowState_; }

    /// Valor cumulativo total de dano sofrido pelo jogador durante a partida atual.
    [[nodiscard]] float totalDamageTaken() const noexcept { return totalDamageTaken_; }

    /// Quantidade de pontos de vida subtraídos no impacto mais recente sofrido.
    [[nodiscard]] float lastDamageTaken() const noexcept { return lastDamageTaken_; }

    /// Tempo restante [segundos] do efeito visual de flash avermelhado nas bordas da tela.
    [[nodiscard]] float damageFlashTimer() const noexcept { return damageFlashTimer_; }

    // --- Subsistema de IA Neural Adaptativa ---
    bool neuralAiEnabled_{true};
    ai::neural::PlayerTelemetryRecorder playerTelemetry_{};
    ai::neural::PlayerBehaviorModel playerBehaviorModel_{};
    ai::neural::TacticalBanditPolicy tacticalPolicy_{};
    ai::neural::PlayerTacticalEvaluation lastPlayerEval_{};
    ai::neural::TacticalPolicyContext lastBanditContext_{};
    ai::neural::TacticalActionKind lastBanditAction_{ai::neural::TacticalActionKind::AggressivePursue};
    ai::DeterministicRng policyRng_{4242ULL};
    physics::Vector3 lastPlayerPos_{};

    /// Consulta se a IA Neural Adaptativa dos bots está habilitada.
    [[nodiscard]] bool neuralAiEnabled() const noexcept { return neuralAiEnabled_; }

    /// Habilita ou desabilita a IA Neural Adaptativa dos bots.
    void setNeuralAiEnabled(bool enabled) noexcept { neuralAiEnabled_ = enabled; }

    /// Modelo comportamental neural compartilhado do jogador.
    [[nodiscard]] const ai::neural::PlayerBehaviorModel& playerBehaviorModel() const noexcept { return playerBehaviorModel_; }
    [[nodiscard]] ai::neural::PlayerBehaviorModel& playerBehaviorModel() noexcept { return playerBehaviorModel_; }

    /// Política contextual bandit adaptativa dos bots.
    [[nodiscard]] const ai::neural::TacticalBanditPolicy& tacticalPolicy() const noexcept { return tacticalPolicy_; }
    [[nodiscard]] ai::neural::TacticalBanditPolicy& tacticalPolicy() noexcept { return tacticalPolicy_; }

    /// Resultado da avaliação neural mais recente do jogador.
    [[nodiscard]] const ai::neural::PlayerTacticalEvaluation& lastPlayerEval() const noexcept { return lastPlayerEval_; }

    /// Gravador de telemetria cinemática e combate do jogador.
    [[nodiscard]] const ai::neural::PlayerTelemetryRecorder& playerTelemetry() const noexcept { return playerTelemetry_; }
};

} // namespace nimbo::gameplay::fps
