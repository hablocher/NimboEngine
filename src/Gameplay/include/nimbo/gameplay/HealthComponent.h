#pragma once

#include "nimbo/gameplay/Destruction.h"

#include <algorithm>
#include <cstdint>
#include <functional>

namespace nimbo::gameplay {

/// Configurações de integridade e blindagem de uma entidade.
struct HealthConfig {
    float maxHealth{100.0F};
    float armor{0.0F}; // Percentual de redução de dano (0.0 a 1.0)
    bool invincible{false};
};

/// Componente agnóstico de gerenciamento de pontos de vida, blindagem e ciclo de morte.
class HealthComponent {
public:
    explicit HealthComponent(HealthConfig config = {}) noexcept
        : config_(config), currentHealth_(config.maxHealth) {}

    /// Aplica dano à entidade considerando redução por armadura.
    /// Retorna o valor real de dano absorvido pela vida.
    float applyDamage(float damageAmount, DamageType damageType = DamageType::Kinetic) {
        if (config_.invincible || currentHealth_ <= 0.0F || damageAmount <= 0.0F) {
            return 0.0F;
        }

        const float effectiveDamage = damageAmount * (1.0F - std::clamp(config_.armor, 0.0F, 0.95F));
        const float previousHealth = currentHealth_;
        currentHealth_ = std::max(0.0F, currentHealth_ - effectiveDamage);
        const float damageInflicted = previousHealth - currentHealth_;

        if (onDamagedCallback_) {
            onDamagedCallback_(damageInflicted, damageType);
        }

        if (previousHealth > 0.0F && currentHealth_ <= 0.0F && onDeathCallback_) {
            onDeathCallback_();
        }

        return damageInflicted;
    }

    /// Restaura pontos de vida limitados ao máximo configurado.
    float heal(float amount) noexcept {
        if (amount <= 0.0F || currentHealth_ <= 0.0F) {
            return 0.0F;
        }
        const float before = currentHealth_;
        currentHealth_ = std::min(config_.maxHealth, currentHealth_ + amount);
        return currentHealth_ - before;
    }

    /// Reinicia a vida para o valor máximo.
    void reset() noexcept {
        currentHealth_ = config_.maxHealth;
    }

    bool isAlive() const noexcept { return currentHealth_ > 0.0F; }
    bool isDead() const noexcept { return currentHealth_ <= 0.0F; }

    float currentHealth() const noexcept { return currentHealth_; }
    float maxHealth() const noexcept { return config_.maxHealth; }
    float healthRatio() const noexcept {
        if (config_.maxHealth <= 0.0001F) return 0.0F;
        return std::clamp(currentHealth_ / config_.maxHealth, 0.0F, 1.0F);
    }

    const HealthConfig& config() const noexcept { return config_; }
    void setConfig(const HealthConfig& config) noexcept {
        config_ = config;
        currentHealth_ = std::min(currentHealth_, config_.maxHealth);
    }

    void setOnDamaged(std::function<void(float, DamageType)> callback) {
        onDamagedCallback_ = std::move(callback);
    }

    void setOnDeath(std::function<void()> callback) {
        onDeathCallback_ = std::move(callback);
    }

private:
    HealthConfig config_{};
    float currentHealth_{100.0F};
    std::function<void(float, DamageType)> onDamagedCallback_{};
    std::function<void()> onDeathCallback_{};
};

} // namespace nimbo::gameplay
