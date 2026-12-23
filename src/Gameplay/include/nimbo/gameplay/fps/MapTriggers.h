#pragma once

#include "nimbo/world/MapDefinition.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <unordered_set>
#include <vector>

namespace nimbo::gameplay::fps {

/**
 * @brief Detecta entrada em gatilhos de mapa sem depender de scripts ou da demo.
 * A distância é medida no plano XZ; `once` controla reativação após sair da área.
 */
class MapTriggers {
public:
    /// Retorna entidades ativadas nesta atualização e mantém o estado de entrada/saída.
    std::vector<const world::EntitySpawnDefinition*> update(const world::MapDefinition& mapa, physics::Vector3 jogador) {
        std::vector<const world::EntitySpawnDefinition*> disparos;
        std::unordered_set<std::string> dentro;
        for (std::size_t i = 0; i < mapa.entities.size(); ++i) {
            const auto& entidade = mapa.entities[i];
            if (entidade.type != "trigger_script") continue;
            const std::string chave = entidade.name.empty() ? std::to_string(i) : entidade.name;
            float raio = 4.0F;
            if (auto it = entidade.properties.find("radius"); it != entidade.properties.end()) {
                char* fim = nullptr;
                const float valor = std::strtof(it->second.c_str(), &fim);
                if (fim != it->second.c_str() && *fim == '\0' && std::isfinite(valor) && valor > 0.0F) raio = valor;
            }
            bool umaVez = true;
            if (auto it = entidade.properties.find("once"); it != entidade.properties.end()) {
                umaVez = it->second != "0" && it->second != "false" && it->second != "no";
            }
            const float dx = jogador.x - entidade.position.x;
            const float dz = jogador.z - entidade.position.z;
            if (dx * dx + dz * dz > raio * raio) continue;
            dentro.insert(chave);
            if (!ativos_.contains(chave) && (!umaVez || !disparados_.contains(chave))) {
                disparos.push_back(&entidade);
                disparados_.insert(chave);
            }
        }
        ativos_ = std::move(dentro);
        return disparos;
    }

    /// Rearma todos os gatilhos ao iniciar uma nova partida.
    void reset() { ativos_.clear(); disparados_.clear(); }

private:
    std::unordered_set<std::string> ativos_;
    std::unordered_set<std::string> disparados_;
};

} // namespace nimbo::gameplay::fps
