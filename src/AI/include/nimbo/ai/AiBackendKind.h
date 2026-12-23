#pragma once

#include <string_view>

namespace nimbo::ai {

/**
 * @brief Selecionador do motor/backend de tomada de decisão da Inteligência Artificial.
 * Permite alternar via configuração entre a FSM tática original e a árvore de comportamento BehaviorTree.CPP.
 */
enum class AiBackendKind {
    TacticalFsm,      ///< Máquina de estados finitos e steering behaviors nativos da engine
    BehaviorTreeCpp   ///< Árvore de comportamentos modular baseada em BehaviorTree.CPP v4
};

[[nodiscard]] constexpr std::string_view aiBackendName(AiBackendKind backend) noexcept {
    switch (backend) {
        case AiBackendKind::TacticalFsm:
            return "Tactical FSM (Original)";
        case AiBackendKind::BehaviorTreeCpp:
            return "BehaviorTree.CPP v4";
    }
    return "Unknown";
}

} // namespace nimbo::ai
