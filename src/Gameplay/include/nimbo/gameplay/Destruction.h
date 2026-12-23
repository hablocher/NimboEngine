#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace nimbo::gameplay {

/// Categoria de ataque usada para consultar resistências do material.
enum class DamageType : std::uint8_t {
    Kinetic,
    Explosive,
    Energy,
    Count
};

/// Materiais com perfis de resistência e geração de detritos próprios.
enum class MaterialKind : std::uint8_t {
    Concrete,
    Wood,
    Metal,
    Glass
};

/// Estados progressivos do alvo; detritos são o estágio final após destruição.
enum class DestructionState : std::uint8_t {
    Intact,
    Damaged,
    Fractured,
    Destroyed,
    Debris
};

/// Parâmetros de resistência, limiares de dano e efeitos visuais/sonoros de um material.
struct MaterialProfile {
    MaterialKind kind{MaterialKind::Concrete};
    float maximumHealth{100.0F};
    std::array<float, static_cast<std::size_t>(DamageType::Count)> resistance{};
    float damagedThreshold{0.75F};
    float fracturedThreshold{0.35F};
    std::uint32_t maximumFragments{0};
    float fragmentLifetimeSeconds{0.0F};
    float fragmentScale{0.22F};
    float fragmentRestitution{0.0F};
    std::string_view impactSound{};
    std::string_view destructionSound{};
    std::string_view impactEffect{};
    std::string_view destructionEffect{};
};

/// Energia e características de penetração/área de uma arma.
struct WeaponProfile {
    DamageType damageType{DamageType::Kinetic};
    float energy{0.0F};
    float area{0.0F};
    float penetration{0.0F};
};

/// Resultado de uma tentativa de dano, incluindo transição de estado e fragmentos.
struct DamageResult {
    bool accepted{false};
    float damage{0.0F};
    DestructionState previousState{DestructionState::Intact};
    DestructionState state{DestructionState::Intact};
    std::uint32_t fragmentsCreated{0};
};

/// Evento serializável para áudio, efeitos e replicação de destruição.
struct DestructionEvent {
    std::uint64_t sequence{0};
    std::uint32_t targetId{0};
    MaterialKind material{MaterialKind::Concrete};
    DamageType damageType{DamageType::Kinetic};
    DestructionState previousState{DestructionState::Intact};
    DestructionState state{DestructionState::Intact};
    std::uint32_t fragmentsCreated{0};
    std::string_view impactSound{};
    std::string_view destructionSound{};
    std::string_view impactEffect{};
    std::string_view destructionEffect{};
};

/// Retorna o perfil padrão do material solicitado.
MaterialProfile materialProfile(MaterialKind material);

/**
 * @brief Máquina de estados de destruição de um alvo.
 * Dano, transições e vida dos detritos são independentes da renderização e da física.
 * @see https://en.wikipedia.org/wiki/Finite-state_machine
 */
class DestructibleObject {
public:
    explicit DestructibleObject(MaterialProfile profile);

    /// Calcula dano efetivo e pode avançar o estado de destruição.
    DamageResult applyDamage(const WeaponProfile& weapon);
    /// Atualiza temporizadores de detritos sem depender de frames por segundo.
    void update(float deltaSeconds);
    /// Restaura o alvo ao estado inicial do perfil.
    void reset();
    /// Reconstitui saúde e temporizadores a partir de um save.
    bool restore(
        float health,
        DestructionState state,
        std::uint32_t fragmentsCreated,
        float debrisTimeRemaining,
        float debrisElapsedSeconds);

    /// Retorna o perfil de material usado pelo alvo.
    const MaterialProfile& material() const;
    /// Retorna a saúde atual.
    float health() const;
    /// Retorna o estado atual da máquina de destruição.
    DestructionState state() const;
    /// Retorna o total de fragmentos criados.
    std::uint32_t fragmentsCreated() const;
    /// Retorna o tempo restante dos detritos.
    float debrisTimeRemaining() const;
    /// Retorna o tempo já decorrido desde a criação dos detritos.
    float debrisElapsedSeconds() const;

private:
    MaterialProfile profile_{};
    float health_{0.0F};
    DestructionState state_{DestructionState::Intact};
    std::uint32_t fragmentsCreated_{0};
    float debrisTimeRemaining_{0.0F};
    float debrisElapsedSeconds_{0.0F};
};

} // namespace nimbo::gameplay
