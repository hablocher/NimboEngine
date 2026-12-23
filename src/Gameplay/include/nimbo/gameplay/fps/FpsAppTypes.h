/**
 * @file
 * @brief Tipos fundamentais compartilhados pela orquestração FPS (monstros dinâmicos, projéteis e estados de fluxo).
 */
#pragma once

#include "nimbo/ai/ITacticalBotAi.h"
#include "nimbo/gameplay/BotDefense.h"
#include "nimbo/gameplay/fps/MonsterPowers.h"
#include "nimbo/physics/Physics.h"
#include "nimbo/physics/RigidBodyWorld.h"
#include "nimbo/renderer/IScene.h"
#include "nimbo/renderer/ISceneNode.h"
#include "nimbo/renderer/ISceneObject.h"

#include <cstdint>
#include <memory>
#include <string>

namespace nimbo::gameplay::fps {

/**
 * @brief Estado completo de uma criatura dinâmica da aplicação FPS.
 * A engine mantém posição, física, IA e timers; o jogo pode preencher perfis e callbacks.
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
    std::uint8_t lastAiAction{0}; ///< 0=Repouso, 1=Movimento, 2=Ataque, 3=Dano, 4=Derrota.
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

/// Estados do fluxo principal da aplicação (Menu Inicial, Partida Ativa, Pausa, Derrota/Game Over).
enum class GameFlowState {
    MainMenu,     ///< Menu inicial principal exibido ao abrir o jogo ou ao selecionar 'Sair para o Menu'.
    Playing,      ///< Partida em andamento com simulação física, combate e captura de câmera ativos.
    PausedMenu,   ///< Simulação suspensa temporariamente via tecla ESC com opções de continuar, reiniciar ou sair.
    GameOverMenu  ///< Tela de derrota exibida após o esgotamento dos pontos de vida do jogador.
};

} // namespace nimbo::gameplay::fps
