#pragma once

#include <cstdint>
#include <string>

namespace nimbo::platform {

/// Parâmetros de criação de uma janela de aplicação.
struct WindowDescription {
    std::string title;
    std::uint32_t width{1280};
    std::uint32_t height{720};
    bool resizable{true};
};

/// Contrato mínimo de janela para backends de plataforma.
class IWindow {
public:
    virtual ~IWindow() = default;
    /// Indica se a janela continua aberta.
    virtual bool isOpen() const = 0;
    /// Solicita fechamento da janela.
    virtual void close() = 0;
    /// Retorna os parâmetros atuais da janela.
    virtual WindowDescription description() const = 0;
};

} // namespace nimbo::platform
