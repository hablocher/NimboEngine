#pragma once

#include "nimbo/physics/Physics.h"
#include "nimbo/renderer/ISceneObject.h"

#include <string_view>

namespace nimbo::renderer {

/**
 * @brief Nó transformável de uma cena hierárquica.
 * Transformações de pais afetam filhos; objetos anexados herdam a transformação do nó.
 * @see https://en.wikipedia.org/wiki/Scene_graph
 */
class ISceneNode {
public:
    virtual ~ISceneNode() = default;

    /// Define posição local a partir de um vetor.
    virtual void setPosition(physics::Vector3 position) = 0;
    /// Define posição local por coordenadas.
    virtual void setPosition(float x, float y, float z) = 0;
    /// Retorna a posição local do nó.
    virtual physics::Vector3 position() const = 0;

    /// Define orientação por quaternion, evitando ambiguidades de Euler.
    virtual void setOrientation(physics::Quaternion orientation) = 0;
    /// Define orientação por pitch, yaw e roll em radianos.
    virtual void setOrientation(float pitch, float yaw, float roll = 0.0F) = 0;

    /// Define escala por eixo.
    virtual void setScale(physics::Vector3 scale) = 0;
    /// Define escala por coordenadas.
    virtual void setScale(float x, float y, float z) = 0;

    /// Controla visibilidade do nó e de seus objetos.
    virtual void setVisible(bool visible) = 0;
    /// Associa um objeto à transformação deste nó; a cena continua dona do objeto.
    virtual void attachObject(ISceneObject* object) = 0;
    /// Orienta o nó para um ponto no espaço do mundo.
    virtual void lookAt(physics::Vector3 target) = 0;

    /// Cria um filho com transformação relativa a este nó.
    virtual ISceneNode* createChildNode(std::string_view name = "") = 0;
};

} // namespace nimbo::renderer
