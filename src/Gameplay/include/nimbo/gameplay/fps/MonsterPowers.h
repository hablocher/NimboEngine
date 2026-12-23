#pragma once

#include "nimbo/renderer/RendererTypes.h"

#include <cstdint>
#include <string>

namespace nimbo::gameplay::fps {

/// Perfil genérico de poder e afinidade elemental de uma entidade/monstro na Engine.
struct MonsterPowerProfile {
    std::uint8_t kind{0};
    std::string name{"Poder Elemental"};
    std::string elementName{"Energia"};
    std::string description{"Afinidade elemental da criatura."};
    renderer::Color auraColor{1.0F, 0.5F, 0.1F, 1.0F};
    std::string powerMaterialName{"NimboProjectileMaterial"};
    float damageResistance{0.10F}; ///< Redução percentual de dano recebido [0..1]
};

/// Perfil genérico de projétil/feitiço disparado por um monstro à distância.
struct MonsterSpellProfile {
    std::string spellName{" Disparo Elemental"};
    std::string materialName{"NimboProjectileMaterial"};
    float speed{16.0F};
    float damage{18.0F};
    float radius{0.35F};
    renderer::Color color{1.0F, 0.5F, 0.1F, 1.0F};
};

/// Perfil genérico de iluminação dinâmica noturna / aura luminosa de um monstro.
struct MonsterNightLightProfile {
    bool enabled{true};
    renderer::Color color{1.5F, 1.1F, 0.4F, 1.0F};
    float range{18.0F};
    float heightOffset{1.3F};
};

} // namespace nimbo::gameplay::fps
