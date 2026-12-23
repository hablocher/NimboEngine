/** @file
 * @brief Ponto de entrada reutilizável que inicializa backend e executa uma aplicação. */
#pragma once

#include "nimbo/core/Logger.h"
#include "nimbo/platform/PlatformInfo.h"
#include "nimbo/renderer/IRenderer.h"
#include "nimbo/renderer/RendererFactory.h"

#include <string>
#include <string_view>
#include <exception>

namespace nimbo::renderer {

/// Inicializa a plataforma, cria o renderizador padrão e executa a aplicação de jogo especificada.
template <typename AppT>
int runGameApp(std::string_view windowTitle, std::unique_ptr<IRenderer> renderer = nullptr) {
    core::CrashDiagnostics diagnosticos;
    core::logInfo("Iniciando " + std::string(windowTitle) + " em " + std::string(platform::currentPlatformName()));
    if (!renderer) renderer = createDefaultRenderer(windowTitle);
    if (!renderer) {
        core::logError("Nenhum renderizador foi configurado para a aplicação.");
        return 1;
    }
    try {
        AppT app;
        return renderer->run(app, &app);
    } catch (const std::exception& erro) {
        core::logError(std::string("Falha na aplicação: ") + erro.what());
        return 1;
    }
}

} // namespace nimbo::renderer
