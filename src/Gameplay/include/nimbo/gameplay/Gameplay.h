#pragma once

#include <cstdint>

namespace nimbo::gameplay {

/// Identificador estável de uma entidade no domínio de gameplay.
using EntityId = std::uint64_t;

/// Dano recebido por uma entidade e identificador da origem do ataque.
struct Damage {
    float amount{};
    EntityId source{};
};

/// Contrato de qualquer entidade que aceita dano sem conhecer o agressor concreto.
class IDamageReceiver {
public:
    virtual ~IDamageReceiver() = default;
    /// Aplica o dano informado; a implementação decide mitigação e efeitos.
    virtual void applyDamage(Damage damage) = 0;
};

/// Sistema de simulação atualizado uma vez por quadro pelo loop da aplicação.
class IGameplaySystem {
public:
    virtual ~IGameplaySystem() = default;
    /// Avança a simulação pelo intervalo real em segundos.
    virtual void update(float deltaSeconds) = 0;
};

} // namespace nimbo::gameplay
