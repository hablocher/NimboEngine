/** @file
 * @brief Registro e resolução substituível do backend de renderização. */
#include "nimbo/renderer/RendererFactory.h"

namespace nimbo::renderer {
namespace {

std::function<std::unique_ptr<IRenderer>(std::string_view)>& factory() {
    static std::function<std::unique_ptr<IRenderer>(std::string_view)> value;
    return value;
}

} // namespace

void setDefaultRendererFactory(std::function<std::unique_ptr<IRenderer>(std::string_view)> value) {
    factory() = std::move(value);
}

std::unique_ptr<IRenderer> createDefaultRenderer(std::string_view applicationName) {
    return factory() ? factory()(applicationName) : nullptr;
}

} // namespace nimbo::renderer
