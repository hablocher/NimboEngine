#pragma once

#include "nimbo/physics/Physics.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nimbo::gameplay {

/// Consulta de disparo instantâneo em linha de visão (Hitscan).
///
/// ### Conceito Hitscan vs Projétil Balístico:
/// Em jogos de tiro (FPS), "Hitscan" refere-se a armas cujo projétil tem velocidade infinita na simulação:
/// a detecção de acerto é calculada no mesmo instante do disparo através de um raycast geométrico.
/// Em contrapartida, projéteis balísticos têm velocidade finita, massa, arrasto e arco de queda.
/// Wikis:
/// - Ray casting / Hitscan: https://en.wikipedia.org/wiki/Ray_casting
/// - Balística externa: https://en.wikipedia.org/wiki/External_ballistics
struct HitscanQuery {
    physics::Vector3 origin{};
    physics::Vector3 direction{0.0F, 0.0F, -1.0F};
    float maxRange{100.0F};
    float spreadRadians{0.0F};
};

/// Resultado do teste de colisão de um raio balístico.
struct HitscanHitResult {
    bool hit{false};
    physics::Vector3 point{};
    physics::Vector3 normal{0.0F, 1.0F, 0.0F};
    float distance{0.0F};
    std::uint64_t entityId{0};
};

/// Estado cinemático de um projétil balístico em voo com arco e arrasto gravitacional.
///
/// ### Integração Numérica (Método de Euler):
/// A equação diferencial de movimento \f$ \frac{d\vec{v}}{dt} = \vec{g} - \gamma \vec{v} \f$
/// é integrada numericamente a cada passo \f$ \Delta t \f$:
/// \f$ \vec{v}_{t+1} = \vec{v}_t (1 - \gamma \Delta t) + \vec{g} \Delta t \f$
/// \f$ \vec{p}_{t+1} = \vec{p}_t + \vec{v}_{t+1} \Delta t \f$
///
/// Wikis:
/// - Trajetória de projétil: https://en.wikipedia.org/wiki/Trajectory_of_a_projectile
/// - Método de Euler: https://en.wikipedia.org/wiki/Euler_method
/// - Arrasto linear aerodinâmico: https://en.wikipedia.org/wiki/Drag_(physics)
struct BallisticProjectile {
    physics::Vector3 position{};
    physics::Vector3 velocity{};
    float gravity{-9.81F};
    float linearDrag{0.0F};
    float lifetimeRemaining{5.0F};
    bool active{false};

    /// Avança a simulação física do projétil por um delta de tempo em segundos.
    void update(float dt) noexcept {
        if (!active || dt <= 0.0F) return;

        lifetimeRemaining -= dt;
        if (lifetimeRemaining <= 0.0F) {
            active = false;
            return;
        }

        // Aplica arrasto linear se configurado
        if (linearDrag > 0.0F) {
            const float dragFactor = std::max(0.0F, 1.0F - linearDrag * dt);
            velocity.x *= dragFactor;
            velocity.y *= dragFactor;
            velocity.z *= dragFactor;
        }

        // Gravidade no eixo Y
        velocity.y += gravity * dt;

        // Integração de posição
        position.x += velocity.x * dt;
        position.y += velocity.y * dt;
        position.z += velocity.z * dt;
    }

    /// Calcula a posição teórica no tempo futuro t sem modificar o estado atual.
    physics::Vector3 predictPosition(float futureTime) const noexcept {
        return {
            position.x + velocity.x * futureTime,
            position.y + velocity.y * futureTime + 0.5F * gravity * futureTime * futureTime,
            position.z + velocity.z * futureTime
        };
    }
};

/// Utilitários matemáticos para cálculos balísticos de armas FPS.
class Ballistics {
public:
    /// Aplica dispersão angular (*spread / bloom*) cônica a um vetor diretor normalizado.
    static physics::Vector3 applySpread(
        const physics::Vector3& forward,
        float spreadRadians,
        float unitSampleX,
        float unitSampleY) noexcept {
        if (spreadRadians <= 0.0001F) {
            return forward;
        }

        // Base ortonormal arbitrária
        physics::Vector3 up{0.0F, 1.0F, 0.0F};
        if (std::abs(forward.y) > 0.99F) {
            up = {1.0F, 0.0F, 0.0F};
        }
        const physics::Vector3 right{
            forward.y * up.z - forward.z * up.y,
            forward.z * up.x - forward.x * up.z,
            forward.x * up.y - forward.y * up.x
        };

        const float spreadRadius = std::tan(spreadRadians);
        physics::Vector3 dispersed{
            forward.x + (right.x * unitSampleX + up.x * unitSampleY) * spreadRadius,
            forward.y + (right.y * unitSampleX + up.y * unitSampleY) * spreadRadius,
            forward.z + (right.z * unitSampleX + up.z * unitSampleY) * spreadRadius
        };

        const float len = std::sqrt(dispersed.x * dispersed.x + dispersed.y * dispersed.y + dispersed.z * dispersed.z);
        if (len > 0.0001F) {
            dispersed.x /= len;
            dispersed.y /= len;
            dispersed.z /= len;
        }
        return dispersed;
    }

    /// Calcula atenuação de dano por distância em explosões radiais (*radial damage falloff*).
    static float calculateRadialDamage(
        float distance,
        float explosionRadius,
        float maxDamage,
        float minDamageRatio = 0.0F) noexcept {
        if (distance >= explosionRadius || explosionRadius <= 0.0001F) {
            return 0.0F;
        }
        const float fraction = std::clamp(distance / explosionRadius, 0.0F, 1.0F);
        const float multiplier = (1.0F - fraction) + fraction * minDamageRatio;
        return maxDamage * multiplier;
    }
};

} // namespace nimbo::gameplay
