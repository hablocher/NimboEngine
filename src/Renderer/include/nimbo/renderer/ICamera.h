#pragma once

#include "nimbo/renderer/ISceneNode.h"

namespace nimbo::renderer {

/// Câmera virtual ligada a um nó da cena; o backend controla a projeção real.
class ICamera {
public:
    virtual ~ICamera() = default;

    /// Define a distância mínima visível; objetos mais próximos são cortados.
    virtual void setNearClipDistance(float distance) = 0;
    /// Faz a proporção da projeção acompanhar automaticamente a janela.
    virtual void setAutoAspectRatio(bool autoRatio) = 0;
    /// Retorna o nó que controla posição e orientação da câmera.
    virtual ISceneNode* node() = 0;
};

} // namespace nimbo::renderer
