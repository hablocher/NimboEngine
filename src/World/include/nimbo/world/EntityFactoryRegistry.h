#pragma once

#include "nimbo/world/MapDefinition.h"

#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace nimbo::world {

/// Registro desacoplado de fábricas de entidades descritas no mapa.
/// Permite que a engine processe mapas declarativos genéricos e delegue a instanciação concreta para os jogos.
class EntityFactoryRegistry {
public:
    using FactoryCallback = std::function<void(const EntitySpawnDefinition&)>;

    EntityFactoryRegistry() = default;

    /// Registra uma função de instanciação para um tipo específico de entidade (ex: "player_spawn", "npc", "light").
    void registerFactory(std::string_view entityType, FactoryCallback callback) {
        factories_[std::string(entityType)] = std::move(callback);
    }

    /// Desregistra a fábrica para um tipo de entidade.
    void unregisterFactory(std::string_view entityType) {
        factories_.erase(std::string(entityType));
    }

    /// Verifica se há uma fábrica registrada para o tipo.
    bool hasFactory(std::string_view entityType) const {
        return factories_.find(std::string(entityType)) != factories_.end();
    }

    /// Instancia uma entidade individual a partir de sua definição.
    /// Retorna verdadeiro se uma fábrica foi encontrada e executada.
    bool spawnEntity(const EntitySpawnDefinition& definition) const {
        auto it = factories_.find(definition.type);
        if (it != factories_.end() && it->second) {
            it->second(definition);
            return true;
        }
        return false;
    }

    /// Itera sobre todas as entidades contidas em um mapa e as instancia através das fábricas registradas.
    /// Retorna o número de entidades instanciadas com sucesso.
    std::size_t spawnAll(const MapDefinition& map) const {
        std::size_t count = 0;
        for (const auto& entity : map.entities) {
            if (spawnEntity(entity)) {
                ++count;
            }
        }
        return count;
    }

    /// Limpa todas as fábricas registradas.
    void clear() noexcept {
        factories_.clear();
    }

private:
    std::unordered_map<std::string, FactoryCallback> factories_{};
};

} // namespace nimbo::world
