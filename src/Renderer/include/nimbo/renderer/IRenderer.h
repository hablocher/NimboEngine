#pragma once

#include "nimbo/renderer/IGameApp.h"
#include "nimbo/renderer/IInputListener.h"
#include "nimbo/renderer/RetroPresentationConfig.h"

namespace nimbo::renderer {

/**
 * @brief Backend responsável pelo ciclo de vida da aplicação e pela criação da cena.
 * A engine não depende de Ogre neste contrato; a implementação pode usar outro renderizador.
 * @see https://en.wikipedia.org/wiki/Rendering_(computer_graphics)
 */
class IRenderer {
public:
    virtual ~IRenderer() = default;

    /// Executa a aplicação até o encerramento e retorna o código de saída do processo.
    virtual int run(IGameApp& app, IInputListener* inputListener = nullptr) = 0;

    /// Configura apresentação retrô opcional (downscaling, dithering e scanlines).
    virtual void setRetroPresentation(const RetroPresentationConfig&) {}
};

} // namespace nimbo::renderer
