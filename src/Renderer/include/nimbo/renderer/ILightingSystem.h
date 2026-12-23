/** @file
 * @brief Contrato agnóstico de iluminação, sombras e névoa de cena. */
#pragma once

#include "nimbo/physics/Physics.h"
#include "nimbo/renderer/RendererTypes.h"

#include <string_view>

namespace nimbo::renderer {

/// Contrato de iluminação da engine; implementações podem usar Ogre ou outro backend.
class ILightingSystem {
public:
    virtual ~ILightingSystem() = default;
    /// Define a luz ambiente global em todos os objetos da cena.
    virtual void setAmbientLight(Color color) = 0;
    /// Cria luz direcional; sua direção é independente da posição do observador.
    virtual void createDirectionalLight(std::string_view name, physics::Vector3 direction) = 0;
    /// Atualiza a direção de uma luz já criada.
    virtual void setLightDirection(std::string_view name, physics::Vector3 direction) { (void)name; (void)direction; }
    /// Define componentes difusa e especular de uma luz.
    virtual void setLightColor(std::string_view name, Color diffuse, Color specular = Color::white()) {
        (void)name; (void)diffuse; (void)specular;
    }
    /// Liga sombras e limita seu custo pela distância máxima de renderização.
    virtual void setShadowsEnabled(bool enabled, Color shadowColor = {0.25F, 0.25F, 0.25F, 1.0F}, float farDistance = 100.0F) {
        (void)enabled; (void)shadowColor; (void)farDistance;
    }
    /// Define névoa de profundidade pela densidade e intervalo visível.
    virtual void setFog(Color color, float density, float start = 0.0F, float end = 100.0F) {
        (void)color; (void)density; (void)start; (void)end;
    }
    /// Cria luz pontual com alcance máximo; use para tochas e auras.
    virtual void createPointLight(std::string_view name, physics::Vector3 position, Color color, float range = 15.0F) {
        (void)name; (void)position; (void)color; (void)range;
    }
    virtual void setPointLightPosition(std::string_view name, physics::Vector3 position) { (void)name; (void)position; }
    virtual void setPointLightColor(std::string_view name, Color diffuse, Color specular = Color::white()) {
        (void)name; (void)diffuse; (void)specular;
    }
    virtual void destroyPointLight(std::string_view name) { (void)name; }
};

} // namespace nimbo::renderer
