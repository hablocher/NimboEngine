#pragma once

#include "nimbo/renderer/IRenderer.h"

#include <functional>
#include <memory>
#include <string_view>

namespace nimbo::renderer {

/// Cria o backend padrão registrado para a aplicação.
std::unique_ptr<IRenderer> createDefaultRenderer(std::string_view applicationName = "Nimbo");
/// Substitui a fábrica padrão; passar função vazia restaura o comportamento padrão.
void setDefaultRendererFactory(std::function<std::unique_ptr<IRenderer>(std::string_view)> factory);

} // namespace nimbo::renderer
