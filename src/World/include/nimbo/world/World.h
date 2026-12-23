#pragma once

#include <cstdint>
#include <string_view>

namespace nimbo::world {

/// Identificador estável de entidade no mundo.
using EntityId = std::uint64_t;

/// Contrato de criação e ciclo de vida de entidades do mundo.
class IEntityWorld {
public:
    virtual ~IEntityWorld() = default;
    /// Cria uma entidade e retorna seu identificador.
    virtual EntityId createEntity() = 0;
    /// Remove uma entidade existente.
    virtual void destroyEntity(EntityId entity) = 0;
    /// Consulta se o identificador continua válido.
    virtual bool exists(EntityId entity) const = 0;
    /// Carrega uma cena a partir de um asset.
    virtual void loadScene(std::string_view asset) = 0;
};

} // namespace nimbo::world
