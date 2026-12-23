#pragma once

#include "nimbo/physics/Physics.h"
#include "nimbo/renderer/ISceneNode.h"

#include <algorithm>
#include <cmath>

namespace nimbo::gameplay::fps {

/// Configurações ajustáveis de dinâmica física e procedural de arma em primeira pessoa.
///
/// ### Conceitos Físicos e Links de Estudo:
/// - **Oscilador Harmônico Amortecido (Damped Harmonic Oscillator)**:
///   O retorno da arma à posição de repouso após o disparo (recuo) ou após virar a câmera (sway)
///   é governado por uma equação de mola de amortecimento crítico ou sub-amortecido.
///   Wikis:
///   - https://en.wikipedia.org/wiki/Harmonic_oscillator
///   - https://en.wikipedia.org/wiki/Damping
/// - **Animação Procedural de Viewmodels**:
///   Técnica utilizada em jogos modernos (Half-Life, Titanfall, DOOM) para dar sensação de peso e inércia
///   à arma sem depender exclusivamente de animações pré-gravadas por artistas.
///   Wiki: https://en.wikipedia.org/wiki/Procedural_animation
struct FpsWeaponMotionConfig {
    float swaySensitivityX{0.0009F};
    float swaySensitivityY{0.0007F};
    float maxSwayX{0.035F};
    float maxSwayY{0.025F};
    float swayRecoverySpeed{12.0F};

    float bobbingFrequency{9.5F};
    float bobbingDecaySpeed{4.0F};
    float bobbingAmountX{0.016F};
    float bobbingAmountY{0.014F};

    float recoilRecoverySpeed{6.5F};
    float recoilOffsetZ{0.065F};
    float recoilOffsetY{0.025F};
    float recoilPitchAmount{0.10F};

    float swayPitchMultiplier{1.8F};
    float swayYawMultiplier{1.4F};
    float swayRollMultiplier{2.0F};
};

/// Motor agnóstico para cálculo de oscilação inercial (sway), balanço de passos (bobbing)
/// e amortecimento de recuo (recoil spring) de armas de FPS.
///
/// ### Componentes Matemáticos do Movimento:
/// 1. **Sway (Inércia Angular)**: Deflexão proporcional à aceleração angular do mouse (\f$ \Delta \theta \f$).
/// 2. **Bobbing (Oscilação Cicloidal de Passos)**: Ondas senoidais acopladas à velocidade de locomoção:
///    \f$ x(t) = A_x \sin(\omega t) \f$, \f$ y(t) = A_y |\sin(2 \omega t)| \f$.
/// 3. **Recoil Spring**: Impulso impulsivo exponencialmente amortecido por \f$ e^{-\gamma t} \f$.
class FpsWeaponMotion {
public:
    explicit FpsWeaponMotion(FpsWeaponMotionConfig config = {}) noexcept
        : config_(config) {}

    /// Adiciona impulso de mira derivado da movimentação angular do mouse / olhar.
    void addLookDelta(float horizontalDelta, float verticalDelta) noexcept {
        swayX_ = std::clamp(
            swayX_ - horizontalDelta * config_.swaySensitivityX,
            -config_.maxSwayX,
            config_.maxSwayX);
        swayY_ = std::clamp(
            swayY_ + verticalDelta * config_.swaySensitivityY,
            -config_.maxSwayY,
            config_.maxSwayY);
    }

    /// Dispara impulso instantâneo de recuo físico da arma.
    void addRecoilImpulse(float impulse = 1.0F) noexcept {
        recoil_ = std::clamp(recoil_ + impulse, 0.0F, 2.0F);
    }

    /// Atualiza oscilações temporais, decaimento inercial e amortecimento de molas.
    void update(float dt, float horizontalSpeed, bool grounded) noexcept {
        if (dt <= 0.0F) {
            return;
        }

        const bool isMoving = grounded && (horizontalSpeed > 0.05F);
        if (isMoving) {
            bobbingTime_ += dt * config_.bobbingFrequency;
        } else {
            bobbingTime_ = std::max(0.0F, bobbingTime_ - dt * config_.bobbingDecaySpeed);
        }

        // Amortecimento exponencial suave
        recoil_ = std::max(0.0F, recoil_ - dt * config_.recoilRecoverySpeed);
        swayX_ *= std::exp(-dt * config_.swayRecoverySpeed);
        swayY_ *= std::exp(-dt * config_.swayRecoverySpeed);
    }

    /// Atualiza a dinâmica da arma recebendo a posição tridimensional atual do jogador,
    /// derivando a velocidade planar horizontal automaticamente a partir do histórico de deslocamento.
    void updateWithPosition(float dt, const physics::Vector3& currentPosition, bool grounded) noexcept {
        const float frameTime = std::max(dt, 0.0F);
        float speed = 0.0F;
        if (hasPreviousPosition_ && frameTime > 0.0F) {
            const float deltaX = currentPosition.x - previousPosition_.x;
            const float deltaZ = currentPosition.z - previousPosition_.z;
            speed = std::sqrt(deltaX * deltaX + deltaZ * deltaZ) / frameTime;
        }
        previousPosition_ = currentPosition;
        hasPreviousPosition_ = true;

        update(frameTime, speed, grounded);
    }

    /// Reseta todas as oscilações e impulsos para o estado de repouso.
    void reset() noexcept {
        swayX_ = 0.0F;
        swayY_ = 0.0F;
        recoil_ = 0.0F;
        bobbingTime_ = 0.0F;
        hasPreviousPosition_ = false;
        previousPosition_ = {};
    }

    /// Calcula o vetor de deslocamento local relativo (X, Y, Z).
    physics::Vector3 calculateLocalOffset() const noexcept {
        const float bobX = std::sin(bobbingTime_ * 0.5F) * config_.bobbingAmountX;
        const float bobY = std::abs(std::sin(bobbingTime_)) * config_.bobbingAmountY;
        const float recoilZ = recoil_ * config_.recoilOffsetZ;
        const float recoilY = recoil_ * config_.recoilOffsetY;

        return {
            bobX + swayX_,
            -bobY - swayY_ + recoilY,
            recoilZ
        };
    }

    /// Combina a posição de repouso com os offsets calculados.
    physics::Vector3 calculateCombinedPosition(const physics::Vector3& basePosition) const noexcept {
        const auto offset = calculateLocalOffset();
        return {
            basePosition.x + offset.x,
            basePosition.y + offset.y,
            basePosition.z + offset.z
        };
    }

    /// Retorna os ângulos de rotação de orientação de arma (pitch, yaw, roll) em radianos.
    physics::Vector3 calculateOrientationAngles() const noexcept {
        return {
            -swayY_ * config_.swayPitchMultiplier - recoil_ * config_.recoilPitchAmount,
            swayX_ * config_.swayYawMultiplier,
            -swayX_ * config_.swayRollMultiplier
        };
    }

    /// Aplica a posição combinada e os ângulos de rotação diretamente a um nó de cena da arma.
    void applyToNode(renderer::ISceneNode& node, const physics::Vector3& basePosition) const noexcept {
        node.setPosition(calculateCombinedPosition(basePosition));
        const auto angles = calculateOrientationAngles();
        node.setOrientation(angles.x, angles.y, angles.z);
    }

    float swayX() const noexcept { return swayX_; }
    float swayY() const noexcept { return swayY_; }
    float recoil() const noexcept { return recoil_; }
    float bobbingTime() const noexcept { return bobbingTime_; }

    const FpsWeaponMotionConfig& config() const noexcept { return config_; }
    void setConfig(const FpsWeaponMotionConfig& config) noexcept { config_ = config; }

private:
    FpsWeaponMotionConfig config_{};
    float swayX_{0.0F};
    float swayY_{0.0F};
    float recoil_{0.0F};
    float bobbingTime_{0.0F};
    physics::Vector3 previousPosition_{};
    bool hasPreviousPosition_{false};
};

} // namespace nimbo::gameplay::fps
