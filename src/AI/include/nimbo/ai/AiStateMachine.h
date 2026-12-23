#pragma once

#include "nimbo/ai/PerceptionSystem.h"
#include "nimbo/ai/SteeringBehaviors.h"

#include <string>

namespace nimbo::ai {

/**
 * @brief Estados fundamentais da máquina de estados finita de combate e exploração.
 */
enum class AiState {
    Idle,           ///< Repouso, respiração ou guarda estacionária
    Patrol,         ///< Patrulha entre waypoints do mapa
    Investigate,    ///< Investigação ativa de ruído ou vislumbre recente
    CombatEngage,   ///< Perseguição e combate direto contra o alvo
    SpecialSkill,   ///< Canalização ou disparo de habilidade característica
    Retreat,        ///< Recuo tático defensivo para cobertura
    ReturnToBase,   ///< Retorno à posição de origem após jogador se afastar além do limite
    Defeated        ///< Criatura derrotada (HP = 0)
};

/**
 * @brief Converte o estado de IA para string descritiva em pt-BR.
 */
inline std::string aiStateToString(AiState state) {
    switch (state) {
        case AiState::Idle: return "Repouso";
        case AiState::Patrol: return "Patrulha";
        case AiState::Investigate: return "Investigacao";
        case AiState::CombatEngage: return "Combate";
        case AiState::SpecialSkill: return "PoderEspecial";
        case AiState::Retreat: return "RecuoTatico";
        case AiState::ReturnToBase: return "RetornoOrigem";
        case AiState::Defeated: return "Derrotado";
    }
    return "Desconhecido";
}

/**
 * @brief Máquina de estados finita hierárquica (HFSM) para tomada de decisão tática.
 */
class AiStateMachine {
public:
    explicit AiStateMachine(AiState initialState = AiState::Idle)
        : currentState_(initialState), previousState_(initialState) {}

    [[nodiscard]] AiState currentState() const noexcept {
        return currentState_;
    }

    [[nodiscard]] AiState previousState() const noexcept {
        return previousState_;
    }

    [[nodiscard]] float timeInState() const noexcept {
        return timeInState_;
    }

    /**
     * @brief Transiciona para um novo estado com reset de temporizador interno.
     */
    void transitionTo(AiState newState) {
        if (newState != currentState_) {
            previousState_ = currentState_;
            currentState_ = newState;
            timeInState_ = 0.0F;
        }
    }

    /**
     * @brief Atualiza o temporizador do estado atual.
     */
    void update(float dt) {
        timeInState_ += dt;
    }

private:
    AiState currentState_{AiState::Idle};
    AiState previousState_{AiState::Idle};
    float timeInState_{0.0F};
};

} // namespace nimbo::ai
