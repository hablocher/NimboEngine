#pragma once

#include "nimbo/ai/AiBackendKind.h"

#include <string>

namespace nimbo::ai {

/**
 * @brief Táticas de locomoção e abordagem em combate de um agente tático.
 */
enum class CombatTactic {
    DirectPursuit,      ///< Perseguição frontal direta até a distância de combate
    Flank,              ///< Flanqueamento contornando laterais ou retaguarda do alvo
    RangedKeepDistance, ///< Atirador à distância: recua se muito próximo, avança se muito longe, mantém alcance ideal
    ErraticAdvance      ///< Avanço em ziguezague imprevisível com desvios laterais periódicos
};

/**
 * @brief Táticas de mira e cálculo balístico contra alvos em movimento.
 */
enum class AimingTactic {
    Direct,          ///< Mira direta nas coordenadas do alvo
    PredictiveLead,  ///< Mira preditiva com antecipação balística e checagem de quina (estilo Reaper Bot)
    GroundSplash     ///< Mira no solo sob os pés do alvo para armas com raio de dano em área
};

/**
 * @brief Parâmetros agnósticos de configuração de comportamento e capacidades de um agente tático.
 */
struct TacticalBotConfig {
    CombatTactic combatTactic{CombatTactic::DirectPursuit};
    AimingTactic aimingTactic{AimingTactic::Direct};
    float maxSpeed{3.8F};             ///< Velocidade máxima de deslocamento
    float engageDistance{2.2F};       ///< Distância ideal de engajamento/ataque próximo
    float specialSkillCooldown{6.0F}; ///< Tempo de recarga da habilidade especial
    float flankPreference{1.0F};      ///< Tendência de flanco (-1.0 esq, +1.0 dir, 0.0 frontal)
    float retreatHealthRatio{0.25F};  ///< Percentual de vida para disparar recuo tático (0.0 desativa)
    float detectionRange{12.0F};      ///< Distância para detecção passiva e início de combate
    float maxLeashDistance{30.0F};    ///< Distância máxima da origem antes de desengajar e retornar à base
    float fovDegrees{110.0F};         ///< Abertura do cone de visão horizontal em graus
    float hearingSensitivity{1.0F};   ///< Multiplicador de sensibilidade do sensor acústico
    float rangedPreferredMin{10.0F};  ///< Distância mínima para atiradores antes de recuar
    float rangedPreferredMax{16.0F};  ///< Distância máxima para atiradores antes de avançar
    float erraticSpread{2.5F};        ///< Amplitude de dispersão lateral para avanço errático
    bool enableCombatStrafing{true};  ///< Ativa passos laterais rítmicos de esquiva em combate
    float strafeIntervalMin{0.6F};    ///< Intervalo mínimo de alternância de strafe
    float strafeIntervalMax{1.2F};    ///< Intervalo máximo de alternância de strafe
    float strafeSpeedRatio{0.40F};    ///< Multiplicador de velocidade lateral no strafe
    AiBackendKind backend{AiBackendKind::TacticalFsm}; ///< Backend de tomada de decisão (TacticalFsm ou BehaviorTreeCpp)
    std::string behaviorTreeXmlPath{""}; ///< Caminho para arquivo/asset XML da árvore editável no Groot2 (ex: "assets/ai/tactical_monster_tree.xml")
    std::string customTreeXml{""};        ///< Conteúdo XML customizado in-memory (prevalece se preenchido)
};

} // namespace nimbo::ai

