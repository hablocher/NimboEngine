/** @file
 * @brief Contratos de simulação FPS, snapshots e configuração de arena. */
#pragma once

#include "nimbo/gameplay/Destruction.h"
#include "nimbo/gameplay/GameplayEventBuffer.h"
#include "nimbo/gameplay/Traversal.h"
#include "nimbo/gameplay/fps/FpsWeapons.h"
#include "nimbo/gameplay/fps/InputSnapshot.h"
#include "nimbo/gameplay/fps/PlayerState.h"
#include "nimbo/physics/Physics.h"

#include <array>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace nimbo::gameplay::fps {

/// Estado inicial ou em execução de um alvo/NPC na arena FPS.
struct FpsTargetInitialState {
    physics::Vector3 position{0.0F, 0.0F, -8.0F};
    float health{100.0F};
    bool alive{true};
    MaterialKind material{MaterialKind::Concrete};
    float collisionRadius{0.75F};
};

using TrainingNpcState = FpsTargetInitialState;

/// Estado de um projétil lógico; a apresentação visual fica em outro módulo.
struct ProjectileState {
    physics::Vector3 position{};
    physics::Vector3 velocity{};
    bool active{false};
};

/// Estado serializável de destruição e detritos de um alvo.
struct DestructibleSnapshot {
    float health{0.0F};
    DestructionState state{DestructionState::Intact};
    std::uint32_t fragmentsCreated{0};
    float debrisTimeRemaining{0.0F};
    float debrisElapsedSeconds{0.0F};
};

/// Estado serializável de voo e teletransporte.
struct TraversalSnapshot {
    bool flightActive{false};
    float flightEnergy{0.0F};
    float teleportCooldown{0.0F};
};

/// Snapshot completo usado por persistência e restauração de sessão.
struct FpsGameSnapshot {
    PlayerState player{};
    std::array<DestructibleSnapshot, 4> targets{};
    WeaponKind weapon{WeaponKind::Hitscan};
    bool paused{false};
    TraversalSnapshot traversal{};
};

/// Configuração parametrizável de uma sessão de arena FPS.
struct FpsGameConfig {
    float gravity{18.0F};
    float moveSpeed{6.0F};
    float sprintSpeedMultiplier{1.65F};
    float maxStamina{100.0F};
    float staminaDrainPerSecond{25.0F};
    float staminaRechargePerSecond{18.0F};
    float pitchLimitRadians{1.5707963F};
    float playerRadius{0.4F};
    float playerHeight{1.8F};
    float npcHeight{2.0F};
    FlightProfile flightProfile{3.0F, 1.0F, 0.5F, 4.0F};
    TeleportProfile teleportProfile{10.0F, 1.0F, 0.25F, 1.5F};
    std::vector<FpsTargetInitialState> targets{};
};

/// Perfis de voo e teletransporte usados por padrão na engine.
inline const FlightProfile& demoFlightProfile() {
    static const FlightProfile kProfile{3.0F, 1.0F, 0.5F, 4.0F};
    return kProfile;
}
inline const TeleportProfile& demoTeleportProfile() {
    static const TeleportProfile kProfile{10.0F, 1.0F, 0.25F, 1.5F};
    return kProfile;
}

/**
 * @brief Sessão agnóstica e autoritativa da simulação FPS.
 * Mantém jogador, alvos, arma e projétil sem depender de renderizador ou áudio.
 * @see https://en.wikipedia.org/wiki/First-person_shooter
 */
class FpsGame {
public:
    static constexpr std::size_t kNpcCount = 4;

    FpsGame();
    explicit FpsGame(const FpsGameConfig& config);

    /// Avança movimento, combate e timers pelo intervalo em segundos.
    void update(float deltaSeconds, const InputSnapshot& input);
    /// Dispara a arma ativa e registra a sequência de tiro.
    void fire(WeaponKind weapon);
    /// Seleciona a arma ativa.
    void setWeapon(WeaponKind weapon);
    /// Define yaw e pitch da visão.
    void setViewAngles(float yaw, float pitch);
    /// Define os limites de movimento da arena.
    void setMovementBounds(physics::Vector3 minimum, physics::Vector3 maximum);
    /// Delegará a colisão do projétil ao backend externo quando habilitado.
    void setExternalProjectilePhysics(bool enabled);
    /// Resolve impacto do projétil contra o alvo informado.
    void resolveProjectileHit(std::size_t targetIndex);
    /// Expira o projétil atual.
    void expireProjectile();
    /// Restaura a sessão ao estado inicial.
    void reset();
    /// Define posição e orientação inicial do jogador.
    void setPlayerSpawn(physics::Vector3 position, float yaw = 3.14159265F);
    /// Define posição inicial de um alvo.
    void setNpcSpawn(std::size_t index, physics::Vector3 position);

    /// Aplica dano ao jogador.
    void damagePlayer(float amount);
    /// Indica se a saúde do jogador chegou a zero.
    bool isPlayerDead() const noexcept;

    const PlayerState& player() const noexcept; ///< Estado atual do jogador.
    const TrainingNpcState& trainingNpc() const noexcept; ///< Primeiro alvo da arena.
    const std::array<TrainingNpcState, 4>& npcs() const noexcept; ///< Quatro alvos de treino.
    const ProjectileState& projectile() const noexcept; ///< Estado lógico do projétil.
    WeaponKind weapon() const noexcept; ///< Arma selecionada.
    JumpStrength jumpStrength() const noexcept; ///< Perfil atual de salto.
    bool paused() const noexcept; ///< Indica se a simulação está suspensa.
    DestructionState targetDestructionState() const; ///< Estado de destruição do primeiro alvo.
    std::uint32_t targetFragmentsCreated() const; ///< Fragmentos gerados pelo primeiro alvo.
    DestructionState targetDestructionState(std::size_t targetIndex) const; ///< Estado do alvo pelo índice.
    std::uint32_t targetFragmentsCreated(std::size_t targetIndex) const; ///< Fragmentos gerados pelo alvo.
    float targetDebrisElapsedSeconds(std::size_t targetIndex) const; ///< Tempo de vida dos detritos do alvo.
    const std::optional<DestructionEvent>& lastDestructionEvent() const noexcept; ///< Último evento, se existir.
    const std::deque<DestructionEvent>& destructionEvents() const noexcept; ///< Histórico limitado de eventos.
    /// Retorna somente eventos posteriores à sequência informada; permite replicação incremental.
    std::vector<DestructionEvent> destructionEventsSince(std::uint64_t sequence) const;
    std::uint64_t shotSequence() const noexcept; ///< Sequência monotônica de disparos.
    std::size_t lastHitscanTarget() const noexcept; ///< Índice do último acerto ou kNpcCount se não houve alvo.
    const FlightController& flight() const noexcept; ///< Controlador de voo e energia.
    const TeleportController& teleport() const noexcept; ///< Controlador e cooldown de teletransporte.
    const TeleportResult& lastTeleport() const noexcept; ///< Resultado da última tentativa.
    std::uint64_t teleportSequence() const noexcept; ///< Sequência de tentativas de teletransporte.
    float flightCeiling() const; ///< Altura máxima de voo autorizada no ambiente.
    void addFlightZone(FlightZone zone); ///< Registra região de voo.
    void clearFlightZones(); ///< Remove todas as regiões registradas.
    std::span<const FlightZone> flightZones() const noexcept; ///< Regiões sem cópia.
    bool isFlightAllowedAt(physics::Vector3 position) const; ///< Consulta permissão no ponto.
    /// Substitui geometrias estáticas usadas para colisão e travessia cinemática.
    void setStaticEnvironment(
        std::vector<TraversalBox> boxes,
        std::vector<TraversalRamp> ramps,
        std::vector<LadderZone> ladders);
    const LadderController& ladder() const noexcept; ///< Controlador de escadas, somente leitura.
    LadderController& ladder() noexcept; ///< Controlador de escadas, mutável.
    const std::vector<TraversalBox>& worldBoxes() const noexcept; ///< Caixas de colisão.
    const std::vector<TraversalRamp>& worldRamps() const noexcept; ///< Rampas do mapa.
    const std::vector<LadderZone>& worldLadders() const noexcept; ///< Escadas do mapa.
    /// Captura estado serializável da sessão.
    FpsGameSnapshot snapshot() const;
    /// Restaura estado capturado por snapshot.
    bool restore(const FpsGameSnapshot& snapshot);

private:
    void updateMovement(float deltaSeconds, const InputSnapshot& input);
    void requestTeleport();
    void updateProjectile(float deltaSeconds);
    void applyDamage(std::size_t targetIndex, const WeaponProfile& weapon);
    std::size_t selectTarget() const;
    void syncTarget(std::size_t targetIndex);

    FpsGameConfig config_{};
    PlayerState player_{};
    std::array<TrainingNpcState, 4> npcs_{};
    ProjectileState projectile_{};
    WeaponKind weapon_{WeaponKind::Hitscan};
    bool paused_{false};
    bool previousFire_{false};
    bool previousPause_{false};
    bool previousToggleBodyFollow_{false};
    bool previousToggleJumpStrength_{false};
    bool previousToggleFlight_{false};
    bool previousTeleport_{false};
    bool externalProjectilePhysics_{false};
    physics::Vector3 movementMinimum_{-20.0F, 0.0F, -20.0F};
    physics::Vector3 movementMaximum_{20.0F, 8.0F, 20.0F};
    FlightController flight_{demoFlightProfile()};
    TeleportController teleport_{demoTeleportProfile()};
    TeleportResult lastTeleport_{};
    std::uint64_t teleportSequence_{0};
    std::vector<FlightZone> flightZones_{};
    LadderController ladder_{};
    std::vector<TraversalBox> worldBoxes_{};
    std::vector<TraversalRamp> worldRamps_{};
    std::vector<LadderZone> worldLadders_{};
    float fireCooldown_{0.0F};
    std::uint64_t shotSequence_{0};
    std::size_t lastHitscanTarget_{4};
    std::uint64_t destructionEventSequence_{0};
    GameplayEventBuffer<DestructionEvent, 64> destructionEventBuffer_{};
    std::array<DestructibleObject, 4> targets_{
        DestructibleObject(materialProfile(MaterialKind::Concrete)),
        DestructibleObject(materialProfile(MaterialKind::Wood)),
        DestructibleObject(materialProfile(MaterialKind::Metal)),
        DestructibleObject(materialProfile(MaterialKind::Glass))};
};

} // namespace nimbo::gameplay::fps
