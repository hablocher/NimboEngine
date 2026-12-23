#pragma once

#include "nimbo/renderer/ISceneObject.h"

namespace nimbo::renderer {

/**
 * @brief Sistema de partículas com controle de emissão e limpeza.
 * @see https://en.wikipedia.org/wiki/Particle_system
 */
class IParticleSystem : public ISceneObject {
public:
    /// Remove partículas existentes sem destruir o sistema.
    virtual void clear() = 0;
    /// Liga ou desliga a geração de novas partículas.
    virtual void setEmitterEnabled(bool enabled) = 0;
};

} // namespace nimbo::renderer
