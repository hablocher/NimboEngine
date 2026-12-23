#pragma once

#include "nimbo/physics/Physics.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace nimbo::ai {

/**
 * @brief Nível de alerta comportamental do agente de inteligência artificial.
 */
enum class AlertLevel {
    Calm,        ///< Agente calmo em patrulha ou repouso
    Suspicious,  ///< Detectou ruído ou vislumbre sutil; investigando última posição
    Alert,       ///< Certeza de intruso na área; busca ativa com sentidos aguçados
    Engaged      ///< Em combate aberto com alvo no campo de visão/alcance
};

/**
 * @brief Cone analítico de visão periférica e frontal.
 */
struct VisionCone {
    physics::Vector3 origin{};             ///< Origem da visão (olhos da criatura)
    physics::Vector3 forward{0, 0, 1};    ///< Vetor frontal normalizado
    float horizontalFovDegrees{110.0F};   ///< Ângulo de abertura horizontal em graus
    float maxDistance{25.0F};             ///< Alcance visual máximo em metros

    /**
     * @brief Verifica se um ponto alvo está dentro do volume visual e desobstruído.
     * @param targetPos Posição mundial do alvo.
     * @param hasLineOfSight Função opcional para validação de oclusão (raycast no cenário).
     */
    [[nodiscard]] bool canSee(
        const physics::Vector3& targetPos,
        const std::function<bool(const physics::Vector3& from, const physics::Vector3& to)>& hasLineOfSight = nullptr) const {
        const physics::Vector3 toTarget = targetPos - origin;
        const float distSq = toTarget.lengthSquared();
        if (distSq > maxDistance * maxDistance || distSq < 0.0001F) {
            return false;
        }

        const float toTargetXZSq = toTarget.x * toTarget.x + toTarget.z * toTarget.z;
        if (toTargetXZSq < 0.0001F) {
            return true;
        }

        const float forwardXZSq = forward.x * forward.x + forward.z * forward.z;
        if (forwardXZSq < 0.0001F) {
            return false;
        }

        // Produto escalar entre forward horizontal e vetor horizontal toTarget
        const float dot = (forward.x * toTarget.x + forward.z * toTarget.z) /
                          (std::sqrt(forwardXZSq) * std::sqrt(toTargetXZSq));

        // Converte FOV para cosseno do semi-ângulo
        constexpr float degToRad = 3.14159265358979323846F / 180.0F;
        const float halfAngleRad = (horizontalFovDegrees * 0.5F) * degToRad;
        const float minCos = std::cos(halfAngleRad);

        if (dot < minCos) {
            return false;
        }

        // Validação de linha de visada desobstruída (oclusão) se provida
        if (hasLineOfSight && !hasLineOfSight(origin, targetPos)) {
            return false;
        }

        return true;
    }
};

/**
 * @brief Sensor acústico de propagação de ruídos de passos, tiros e impactos.
 */
struct HearingSensor {
    physics::Vector3 origin{};        ///< Posição do sensor auditivo
    float hearingRadius{18.0F};       ///< Raio base de audição em metros
    float sensitivity{1.0F};          ///< Fator de sensibilidade configurável por entidade

    /**
     * @brief Verifica se um ruído emitido foi escutado pelo agente.
     * @param noisePos Origem do ruído (passos, disparo, explosão).
     * @param noiseVolume Intensidade do som (ex: passos=6m, tiro=35m, explosao=60m).
     */
    [[nodiscard]] bool canHear(const physics::Vector3& noisePos, float noiseVolume) const {
        const float distSq = origin.distanceSquared(noisePos);
        const float effectiveRadius = std::max(hearingRadius, noiseVolume) * sensitivity;
        return distSq <= (effectiveRadius * effectiveRadius);
    }
};

/**
 * @brief Registro de memória tática sobre um alvo monitorado pela IA.
 */
struct TargetMemory {
    bool hasTarget{false};                    ///< Indica se existe um alvo rastreado
    physics::Vector3 lastKnownPosition{};     ///< Última posição mundial confirmada
    float timeSinceLastSeen{999.0F};          ///< Tempo em segundos decorrido sem contato visual
    bool visibleNow{false};                   ///< Se o alvo está visível no frame atual
    float suspicionTimer{0.0F};               ///< Tempo de investigação em alerta
};

/**
 * @brief Evento sonoro capturado no ambiente tático.
 */
struct SoundStimulus {
    physics::Vector3 position{};
    float volume{10.0F};
    float timestamp{0.0F};
    std::string tag{};
};

/**
 * @brief Quadro tático compartilhado (Blackboard) de tomada de decisão do NPC.
 */
class TacticalBlackboard {
public:
    AlertLevel alertLevel{AlertLevel::Calm};
    TargetMemory targetMemory{};
    std::vector<SoundStimulus> recentSounds{};
    std::vector<physics::Vector3> patrolWaypoints{};
    std::size_t currentWaypointIndex{0};
    float stateTime{0.0F};
    float healthPercentage{1.0F};
    float vulnerabilityScore{0.0F};
    float threatScore{0.0F};
    physics::Vector3 predictedTargetPosition{};
    std::string policySuggestedAction{};
    float motionConfidence{0.0F};

    /**
     * @brief Registra um estímulo sonoro na memória recente do agente.
     */
    void registerSound(const physics::Vector3& pos, float volume, const std::string& tag = "") {
        SoundStimulus stim{pos, volume, stateTime, tag};
        recentSounds.push_back(stim);
        if (recentSounds.size() > 8) {
            recentSounds.erase(recentSounds.begin());
        }

        // Eleva o nível de alerta se estava calmo
        if (alertLevel == AlertLevel::Calm) {
            alertLevel = AlertLevel::Suspicious;
            targetMemory.lastKnownPosition = pos;
            targetMemory.suspicionTimer = 4.0F; // 4 segundos investigando
        }
    }

    /**
     * @brief Atualiza a percepção visual direta do alvo principal.
     */
    void updateVisualContact(bool visible, const physics::Vector3& currentTargetPos, float dt) {
        stateTime += dt;
        if (visible) {
            targetMemory.hasTarget = true;
            targetMemory.visibleNow = true;
            targetMemory.lastKnownPosition = currentTargetPos;
            targetMemory.timeSinceLastSeen = 0.0F;
            targetMemory.suspicionTimer = 6.0F;
            alertLevel = AlertLevel::Engaged;
        } else {
            targetMemory.visibleNow = false;
            targetMemory.timeSinceLastSeen += dt;

            if (targetMemory.hasTarget) {
                if (targetMemory.suspicionTimer > 0.0F) {
                    targetMemory.suspicionTimer -= dt;
                    alertLevel = AlertLevel::Suspicious;
                } else {
                    // Perdeu contato completo
                    alertLevel = AlertLevel::Alert;
                    if (targetMemory.timeSinceLastSeen > 12.0F) {
                        targetMemory.hasTarget = false;
                        alertLevel = AlertLevel::Calm;
                    }
                }
            }
        }
    }

    /**
     * @brief Retorna o próximo ponto de patrulha configurado.
     */
    [[nodiscard]] physics::Vector3 getActiveWaypoint() const {
        if (patrolWaypoints.empty()) {
            return {};
        }
        return patrolWaypoints[currentWaypointIndex % patrolWaypoints.size()];
    }

    /**
     * @brief Avança para o próximo ponto da rota de patrulha.
     */
    void advanceWaypoint() {
        if (!patrolWaypoints.empty()) {
            currentWaypointIndex = (currentWaypointIndex + 1) % patrolWaypoints.size();
        }
    }
};

} // namespace nimbo::ai
