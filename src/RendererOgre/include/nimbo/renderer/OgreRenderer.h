#pragma once

#include "nimbo/renderer/IRenderer.h"

#include <memory>
#include <string>
#include <string_view>

namespace nimbo::renderer {

/**
 * @brief Backend Ogre 3D para Windows/Direct3D 11 e contratos agnósticos da engine.
 * @see https://www.ogre3d.org/
 */
class OgreRenderer final : public IRenderer {
public:
    /// Define o título usado pelo contexto Ogre.
    explicit OgreRenderer(std::string_view applicationName = "Nimbo");
    ~OgreRenderer() override;

    /// Executa o loop Ogre e encaminha callbacks de cena, quadro e entrada.
    int run(IGameApp& app, IInputListener* inputListener = nullptr) override;

    /// Define os parâmetros opcionais de apresentação retrô aplicados pelo backend Ogre.
    void setRetroPresentation(const RetroPresentationConfig& config) override;

private:
    std::string applicationName_;
    RetroPresentationConfig retroConfig_{};
};

} // namespace nimbo::renderer
