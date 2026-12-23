#pragma once

#include "nimbo/gameplay/Destruction.h"
#include "nimbo/world/Navigation.h"

#include <cstdint>
#include <vector>

namespace nimbo::world {

/// Conecta eventos de destruição à navegação, liberando obstáculos destruídos.
class DestructionNavigationRouter {
public:
    /// Consome apenas eventos novos e retorna a última sequência processada.
    std::uint64_t consume(
        const std::vector<gameplay::DestructionEvent>& events,
        std::uint64_t lastSequence,
        INavigationWorld& navigation) const {
        for (const auto& event : events) {
            if (event.sequence <= lastSequence) {
                continue;
            }
            if (event.state == gameplay::DestructionState::Destroyed
                || event.state == gameplay::DestructionState::Debris) {
                navigation.setObstacleBlocked(event.targetId, false);
            }
            lastSequence = event.sequence;
        }
        return lastSequence;
    }
};

} // namespace nimbo::gameplay
