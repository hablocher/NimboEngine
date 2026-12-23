#pragma once

#include "nimbo/renderer/RendererTypes.h"

namespace nimbo::renderer {

/**
 * @brief Receptor opcional de eventos de entrada do backend gráfico.
 * Retornar true indica que o evento foi consumido e não deve continuar a propagação.
 * @see https://en.wikipedia.org/wiki/Event-driven_programming
 */
class IInputListener {
public:
    virtual ~IInputListener() = default;

    /// Recebe uma tecla pressionada ou repetida pelo sistema operacional.
    virtual bool onKeyPressed(const KeyEvent& event) { (void)event; return false; }
    /// Recebe a liberação de uma tecla.
    virtual bool onKeyReleased(const KeyEvent& event) { (void)event; return false; }
    /// Recebe deltas relativos do mouse, não coordenadas absolutas.
    virtual bool onMouseMoved(const MouseMoveEvent& event) { (void)event; return false; }
    /// Recebe o pressionamento de um botão do mouse.
    virtual bool onMousePressed(const MouseButtonEvent& event) { (void)event; return false; }
    /// Recebe a liberação de um botão do mouse.
    virtual bool onMouseReleased(const MouseButtonEvent& event) { (void)event; return false; }
};

} // namespace nimbo::renderer
