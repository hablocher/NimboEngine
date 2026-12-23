/**
 * @file
 * @brief Estrutura de configuração injetável da aplicação FPS (`FpsAppEnvironmentConfig`).
 */
#pragma once

#include "nimbo/ai/AI.h"
#include "nimbo/ai/ITacticalBotAi.h"
#include "nimbo/audio/Audio.h"
#include "nimbo/gameplay/DayNightCycle.h"
#include "nimbo/gameplay/fps/FpsAppTypes.h"
#include "nimbo/gameplay/fps/FpsTargetPresenter.h"
#include "nimbo/gameplay/fps/FpsWeapons.h"
#include "nimbo/input/IGamepadBackend.h"
#include "nimbo/persistence/Persistence.h"
#include "nimbo/physics/Physics.h"
#include "nimbo/physics/RigidBodyWorld.h"
#include "nimbo/renderer/IScene.h"
#include "nimbo/renderer/RendererTypes.h"
#include "nimbo/world/MapDefinition.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace nimbo::gameplay::fps {

class FpsAppBase;

/**
 * @brief Configuração injetável da aplicação FPS.
 * Fábricas substituem backends; callbacks adicionam regras do jogo sem acoplar a engine.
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
    std::function<void(renderer::IScene&)> onConfigureLighting{}; ///< Iluminação personalizada do jogo.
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
    /// Callback opcional para teclas extras tratadas pelo jogo (ex.: armas 3/4, multiplayer).
    std::function<bool(int, FpsAppBase&)> onExtraKeyPressed{};
    /// Callback opcional que informa o nome da arma ativa para o HUD.
    std::function<std::string()> onActiveWeaponName{};
    /// Callback opcional que acrescenta uma linha de status/missão ao HUD.
    std::function<std::string()> onExtraHudStatus{};
    /// Callback opcional executado a cada frame para polling/broadcast de rede.
    std::function<void(float, FpsAppBase&)> onNetworkTick{};
    /// Callback opcional que autoriza ou bloqueia invocação de criatura (ex.: só host usa B).
    std::function<bool(std::string_view, FpsAppBase&)> onBeforeSpawnMonster{};
    /// Callback opcional notificado após criação bem-sucedida de uma criatura (para broadcast).
    std::function<void(const DynamicMonsterInstance&, FpsAppBase&)> onMonsterSpawned{};
    /// Callback opcional notificado quando o jogador local dispara (para replicar efeitos na sala).
    std::function<void(WeaponKind, const physics::Vector3&, const physics::Vector3&, FpsAppBase&)> onPlayerFired{};
    /// Callback opcional notificado quando uma magia/projétil de NPC é disparada pelo host.
    std::function<void(const physics::Vector3&, const physics::Vector3&, float, float, float, std::string_view, std::string_view, const renderer::Color&)> onMonsterSpellFired{};
    /// Arquivo .mesh opcional do avatar do jogador (se vazio ou ausente, usa avatar articulado protótipo).
    std::string playerMeshFile{};
    DayNightConfig dayNightConfig{};
    std::string defaultSkyMaterial{};
    bool enableShadows{true};
    renderer::Color shadowColor{0.25F, 0.25F, 0.25F, 1.0F};
    float shadowFarDistance{65.0F};
    bool showStaticTargetsInScene{true}; ///< Exibe alvos fixos da arena.
    bool spawnMonstersFromMap{false}; ///< Habilita criação automática dos NPCs do mapa.
};

} // namespace nimbo::gameplay::fps
