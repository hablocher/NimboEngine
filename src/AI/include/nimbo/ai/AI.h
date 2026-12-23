#pragma once

#include "nimbo/ai/DeterministicRng.h"
#include "nimbo/ai/PerceptionSystem.h"
#include "nimbo/ai/SteeringBehaviors.h"
#include "nimbo/ai/AiStateMachine.h"
#include "nimbo/ai/AiBackendKind.h"
#include "nimbo/ai/BehaviorTreeBotAi.h"
#include "nimbo/ai/TacticalBotAi.h"
#include "nimbo/ai/ReaperCombat.h"

#include <cstdint>

namespace nimbo::ai {

/// Identificador de entidade controlada por um agente de IA.
using EntityId = std::uint64_t;

/// Contexto mínimo de decisão para agentes genéricos.
struct DecisionContext {
    EntityId controlledEntity{};
    float deltaSeconds{};
};

/// Contrato mínimo de agente atualizado pela simulação.
class IAgent {
public:
    virtual ~IAgent() = default;
    /// Executa uma decisão com o contexto informado.
    virtual void update(DecisionContext context) = 0;
};

} // namespace nimbo::ai
