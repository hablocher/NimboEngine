#pragma once

#include "nimbo/gameplay/Destruction.h"

#include <cstdint>

namespace nimbo::gameplay::fps {

/// Modalidades de disparo suportadas pelo controlador FPS.
enum class WeaponKind : std::uint8_t {
    Hitscan,
    Projectile
};

/// Retorna o perfil balístico e de destruição padrão associado à arma informada.
inline WeaponProfile weaponProfileFor(WeaponKind weapon) noexcept {
    if (weapon == WeaponKind::Hitscan) {
        return {DamageType::Kinetic, 35.0F, 0.0F, 10.0F};
    }
    return {DamageType::Explosive, 50.0F, 1.5F, 0.0F};
}

} // namespace nimbo::gameplay::fps
