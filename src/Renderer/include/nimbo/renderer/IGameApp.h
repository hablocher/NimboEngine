#pragma once

#include "nimbo/renderer/IHud.h"
#include "nimbo/renderer/IScene.h"

namespace nimbo::renderer {

/**
 * @brief Ciclo de vida da aplicação consumido por um backend de renderização.
 * O backend chama os callbacks; a aplicação não precisa conhecer a biblioteca gráfica.
 */
class IGameApp {
public:
    virtual ~IGameApp() = default;

    /// Inicializa cena e HUD antes do primeiro quadro.
    virtual void onInit(IScene& scene, IHud& hud) = 0;
    /// Atualiza a simulação; retornar false solicita encerramento.
    virtual bool onFrame(float deltaSeconds) = 0;
    /// Libera recursos da aplicação antes do encerramento do backend.
    virtual void onShutdown() = 0;
    /// Permite suspender animações automáticas durante menus ou pausa sem desabilitar seus estados.
    virtual bool animationsEnabled() const { return true; }
};

} // namespace nimbo::renderer
