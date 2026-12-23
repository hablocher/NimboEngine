#pragma once

#include "nimbo/ai/DeterministicRng.h"
#include "nimbo/physics/Physics.h"

#include <algorithm>
#include <cmath>

namespace nimbo::ai {

/**
 * @brief Resultado do cálculo de locomoção e direção do agente (Steering).
 */
struct SteeringOutput {
    physics::Vector3 linearVelocity{};   ///< Velocidade planar calculada (X e Z)
    float desiredYaw{0.0F};              ///< Ângulo de rotação facial desejado em radianos
    bool hasGoal{false};                 ///< Indica se o agente tem um destino ativo
};

/**
 * @brief Algoritmos clássicos de locomoção e direção espacial (Steering Behaviors).
 */
class SteeringBehaviors {
public:
    /**
     * @brief Perseguição direta (Seek) em direção a um alvo com velocidade máxima.
     */
    static SteeringOutput seek(
        const physics::Vector3& currentPos,
        const physics::Vector3& targetPos,
        float maxSpeed) {
        physics::Vector3 toTarget{targetPos.x - currentPos.x, 0.0F, targetPos.z - currentPos.z};
        const float distSq = toTarget.lengthSquared();
        if (distSq < 0.0001F) {
            return {{0.0F, 0.0F, 0.0F}, 0.0F, false};
        }

        const float dist = std::sqrt(distSq);
        const physics::Vector3 dir = toTarget * (1.0F / dist);
        const float yaw = std::atan2(dir.x, dir.z);

        return {dir * maxSpeed, yaw, true};
    }

    /**
     * @brief Aproximação desacelerada suave (Arrive) ao se aproximar do raio de parada.
     */
    static SteeringOutput arrive(
        const physics::Vector3& currentPos,
        const physics::Vector3& targetPos,
        float maxSpeed,
        float slowingRadius,
        float stopRadius = 0.5F) {
        physics::Vector3 toTarget{targetPos.x - currentPos.x, 0.0F, targetPos.z - currentPos.z};
        const float distSq = toTarget.lengthSquared();
        if (distSq < (stopRadius * stopRadius)) {
            const float currentYaw = distSq > 0.0001F ? std::atan2(toTarget.x, toTarget.z) : 0.0F;
            return {{0.0F, 0.0F, 0.0F}, currentYaw, false};
        }

        const float dist = std::sqrt(distSq);
        const physics::Vector3 dir = toTarget * (1.0F / dist);
        const float yaw = std::atan2(dir.x, dir.z);

        // Desaceleração suave dentro do slowingRadius
        float speed = maxSpeed;
        if (dist < slowingRadius && slowingRadius > stopRadius) {
            speed = maxSpeed * ((dist - stopRadius) / (slowingRadius - stopRadius));
        }

        return {dir * speed, yaw, true};
    }

    /**
     * @brief Fuga rápida em direção oposta à ameaça (Flee).
     */
    static SteeringOutput flee(
        const physics::Vector3& currentPos,
        const physics::Vector3& threatPos,
        float maxSpeed) {
        physics::Vector3 away{currentPos.x - threatPos.x, 0.0F, currentPos.z - threatPos.z};
        const float distSq = away.lengthSquared();
        if (distSq < 0.0001F) {
            away = {0.0F, 0.0F, 1.0F};
        }

        const float dist = std::sqrt(away.lengthSquared());
        const physics::Vector3 dir = away * (1.0F / dist);
        const float yaw = std::atan2(dir.x, dir.z);

        return {dir * maxSpeed, yaw, true};
    }

    /**
     * @brief Flanqueamento tático angular ao redor do alvo.
     * @param currentPos Posição atual do agente.
     * @param targetPos Posição do alvo.
     * @param targetForward Direção frontal do alvo no plano horizontal.
     * @param flankSide -1.0F para flanquear pela esquerda, +1.0F pela direita.
     * @param desiredDistance Distância lateral desejada em relação ao alvo.
     * @param maxSpeed Velocidade máxima do agente.
     */
    static SteeringOutput flank(
        const physics::Vector3& currentPos,
        const physics::Vector3& targetPos,
        const physics::Vector3& targetForward,
        float flankSide,
        float desiredDistance,
        float maxSpeed) {
        // Vetor lateral perpendicular ao forward do alvo (+1.0 direita, -1.0 esquerda em espaco Y-up)
        const physics::Vector3 lateral{targetForward.z * flankSide, 0.0F, -targetForward.x * flankSide};
        const physics::Vector3 flankPoint = targetPos + (lateral * desiredDistance);

        return arrive(currentPos, flankPoint, maxSpeed, desiredDistance * 0.75F, 1.0F);
    }

    /**
     * @brief Exploração orgânica e aleatória suave (Wander).
     */
    static SteeringOutput wander(
        const physics::Vector3& currentPos,
        float currentYaw,
        float wanderRadius,
        float wanderDistance,
        DeterministicRng& rng,
        float maxSpeed) {
        // Gera um pequeno deslocamento angular
        const float angleOffset = rng.nextFloatRange(-0.6F, 0.6F);
        const float wanderYaw = physics::normalizeYaw(currentYaw + angleOffset);

        // Centro do círculo de exploração à frente
        const physics::Vector3 circleCenter{
            currentPos.x + std::sin(currentYaw) * wanderDistance,
            0.0F,
            currentPos.z + std::cos(currentYaw) * wanderDistance
        };

        // Ponto deslocado na borda do círculo
        const physics::Vector3 targetPoint{
            circleCenter.x + std::sin(wanderYaw) * wanderRadius,
            0.0F,
            circleCenter.z + std::cos(wanderYaw) * wanderRadius
        };

        return seek(currentPos, targetPoint, maxSpeed);
    }

    /**
     * @brief Desvio cinemático de obstáculos ao detectar colisões com normais de superfícies.
     */
    static physics::Vector3 avoidObstacle(
        const physics::Vector3& currentVel,
        const physics::Vector3& surfaceNormal,
        float avoidanceForce = 1.2F) {
        // Projeta a velocidade na direção tangencial à normal
        const float dot = currentVel.x * surfaceNormal.x + currentVel.z * surfaceNormal.z;
        if (dot < 0.0F) {
            // Desvia na direção da normal
            return {
                currentVel.x - (surfaceNormal.x * dot * avoidanceForce),
                0.0F,
                currentVel.z - (surfaceNormal.z * dot * avoidanceForce)
            };
        }
        return currentVel;
    }
};

} // namespace nimbo::ai
