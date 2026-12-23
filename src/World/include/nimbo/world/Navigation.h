#pragma once

#include <cstdint>

namespace nimbo::world {

/// Identificador de obstáculo usado por sistemas de navegação.
using NavigationObstacleId = std::uint64_t;

/// Contrato mínimo para bloquear ou liberar obstáculos de navegação.
class INavigationWorld {
public:
    virtual ~INavigationWorld() = default;
    /// Atualiza a obstrução de um obstáculo sem depender de um algoritmo de pathfinding.
    virtual void setObstacleBlocked(NavigationObstacleId obstacle, bool blocked) = 0;
};

} // namespace nimbo::world
