/** @file
 * @brief Aplicação de demonstração técnica que consome a base FPS da engine. */
#pragma once

#include "nimbo/gameplay/fps/FpsAppBase.h"

namespace nimbo::gamefps {

/// Aplicação da Demo FPS clássica construída sobre a base agnóstica gameplay::fps::FpsAppBase.
class GameFpsApp final : public gameplay::fps::FpsAppBase {
public:
    GameFpsApp();
    ~GameFpsApp() override = default;
};

} // namespace nimbo::gamefps
