#pragma once

#include "nimbo/physics/Physics.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace nimbo::ai {

/**
 * @brief Postura tática recomendada pela heurística de combate do Reaper Bot.
 */
enum class CombatStance {
    AggressivePush,  ///< Vantagem tática alta; avança pressionando o alvo
    TacticalRange,   ///< Combate equilibrado; mantém distância ideal de troca de tiros
    RetreatToCover   ///< Desvantagem severa de vida/armamento; recua para cobertura
};

/**
 * @brief Algoritmos clássicos de mira balística e heurística de combate transpostos do Reaper Bot (Steven Polge).
 */
class ReaperCombat {
public:
    /**
     * @brief Calcula o ponto de mira preditiva (Lead Targeting) para armas de projéteis com velocidade finita.
     * 
     * Transposto de 'leadtarget' em botfight.cpp do Reaper Bot v0.81:
     * Antecipa a trajetória futura do alvo com base no tempo de voo do projétil e ajusta
     * a mira caso o ponto projetado colida com quinas de paredes no cenário.
     * 
     * @param shooterPos Posição do cano ou olhos do atirador.
     * @param targetPos Posição central atual do alvo.
     * @param targetVelocity Velocidade tridimensional do alvo.
     * @param projectileSpeed Velocidade escalar do projétil em metros por segundo.
     * @param skillLevel Nível de perícia do bot (0.0 a 3.0). Valores maiores antecipam mais e corrigem obstáculos.
     * @param hasLineOfSight Função opcional para testar linha de visada (raycast contra sólidos do mapa).
     * @return Ponto tridimensional onde o disparo deve ser mirado.
     */
    static physics::Vector3 calculateLeadTarget(
        const physics::Vector3& shooterPos,
        const physics::Vector3& targetPos,
        const physics::Vector3& targetVelocity,
        float projectileSpeed,
        float skillLevel = 2.0F,
        const std::function<bool(const physics::Vector3& from, const physics::Vector3& to)>& hasLineOfSight = nullptr) {
        if (projectileSpeed <= 0.1F) {
            return targetPos;
        }

        const float invMvel = 1.0F / projectileSpeed;
        const float dist = shooterPos.distance(targetPos);
        const float flightTime = dist * invMvel;

        // Fator de habilidade ponderando a antecipação do alvo
        const float skillFactor = std::clamp(skillLevel / 2.5F, 0.25F, 1.0F);
        physics::Vector3 lead = targetVelocity * (flightTime * skillFactor);
        physics::Vector3 predictedTarget = targetPos + lead;

        // Lógica clássica do Reaper: se a mira preditiva atinge uma parede antes do alvo,
        // reduz o avanço pela metade para evitar atirar na quina do obstáculo
        if (skillLevel > 1.0F && hasLineOfSight) {
            if (!hasLineOfSight(shooterPos, predictedTarget)) {
                lead = lead * 0.5F;
                predictedTarget = targetPos + lead;
                if (!hasLineOfSight(shooterPos, predictedTarget)) {
                    lead = lead * 0.5F;
                    predictedTarget = targetPos + lead;
                }
            }
        }

        return predictedTarget;
    }

    /**
     * @brief Ajusta a mira para o solo sob os pés do inimigo em armas de área (Splash Damage).
     * 
     * Transposto da estratégia de foguetes em 'botaim' (botfight.cpp):
     * Quando o atirador está no mesmo nível ou em plano elevado, mirar diretamente no peito do alvo
     * corre o risco do tiro passar direto se o jogador saltar. Mirar nos pés garante que o projétil
     * detone no solo e cause dano por estilhaço/onda de choque.
     * 
     * @param shooterPos Posição do atirador.
     * @param targetPos Posição do alvo.
     * @param targetHalfHeight Metade da altura da bounding box do alvo (ex: 0.9m).
     * @return Ponto ajustado para impacto no solo sob o alvo.
     */
    static physics::Vector3 calculateSplashAim(
        const physics::Vector3& shooterPos,
        const physics::Vector3& targetPos,
        float targetHalfHeight = 0.9F) {
        // Se estiver acima ou no mesmo nível horizontal, mira no solo aos pés do alvo
        if (shooterPos.y >= (targetPos.y - 0.2F)) {
            return {targetPos.x, targetPos.y - targetHalfHeight + 0.12F, targetPos.z};
        }
        return targetPos;
    }

    /**
     * @brief Ajusta a elevação vertical da mira para projéteis em arco balístico/parabólico (granadas/flechas).
     * 
     * Transposto de 'adjustgrenade' em botfight.cpp:
     * Compensa a queda gravitacional proporcionalmente à distância planar horizontal.
     * 
     * @param shooterPos Posição do atirador.
     * @param targetPos Posição do alvo.
     * @param gravity Aceleração gravitacional da simulação (padrão 9.8 m/s²).
     * @param projectileSpeed Velocidade inicial do projétil.
     * @return Ponto com compensação vertical de arco parabólico.
     */
    static physics::Vector3 calculateParabolicAim(
        const physics::Vector3& shooterPos,
        const physics::Vector3& targetPos,
        float gravity = 9.8F,
        float projectileSpeed = 22.0F) {
        const float dx = targetPos.x - shooterPos.x;
        const float dz = targetPos.z - shooterPos.z;
        const float horizDist = std::sqrt(dx * dx + dz * dz);

        if (horizDist < 0.1F || projectileSpeed <= 0.1F) {
            return targetPos;
        }

        const float flightTime = horizDist / projectileSpeed;
        const float verticalDrop = 0.5F * gravity * (flightTime * flightTime);

        return {targetPos.x, targetPos.y + verticalDrop, targetPos.z};
    }

    /**
     * @brief Avalia o custo-benefício do confronto para determinar a postura tática da criatura.
     * 
     * Transposto de 'RunAway' em bot_ai.cpp:
     * Pondera vida, armadura, dano do alvo e vantagem posicional.
     * 
     * @param botHealthPercent Percentual de pontos de vida da criatura (0.0 a 1.0).
     * @param botDamageResistance Resistência a dano elemental (0.0 a 1.0).
     * @param targetDistance Distância métrica em relação ao jogador.
     * @param isPlayerAimingAtBot Indica se a mira do jogador está alinhada diretamente com a criatura.
     * @return Postura recomendada (Agressiva, Manter Distância ou Recuar para Cobertura).
     */
    static CombatStance evaluateCombatStance(
        float botHealthPercent,
        float botDamageResistance,
        float targetDistance,
        bool isPlayerAimingAtBot = false) {
        const float effectiveHealth = botHealthPercent * (1.0F + botDamageResistance * 0.5F);

        // Desvantagem crítica: saúde muito baixa ou alvo mirando diretamente com vida em risco
        if (effectiveHealth < 0.28F || (effectiveHealth < 0.40F && isPlayerAimingAtBot && targetDistance < 12.0F)) {
            return CombatStance::RetreatToCover;
        }

        // Vantagem de ataque: vida saudável e distância apropriada
        if (effectiveHealth > 0.65F && targetDistance < 15.0F) {
            return CombatStance::AggressivePush;
        }

        return CombatStance::TacticalRange;
    }
};

} // namespace nimbo::ai
