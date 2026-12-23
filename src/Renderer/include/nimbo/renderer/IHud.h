#pragma once

#include <string_view>

namespace nimbo::renderer {

/// Contrato agnóstico de apresentação de interface de usuário (HUD e menus) da engine.
class IHud {
public:
    virtual ~IHud() = default;

    /// Define a mensagem ou telemetria apresentada na caixa de status.
    virtual void setStatusText(std::string_view text) = 0;

    /// Define o conteúdo descritivo exibido na tela de ajuda/guia.
    virtual void setHelpText(std::string_view text) = 0;

    /// Alterna a visibilidade da tela de ajuda (F1).
    virtual void setHelpVisible(bool visible) = 0;

    /// Consulta se a tela de ajuda está atualmente visível.
    virtual bool isHelpVisible() const = 0;

    /// Controla a visibilidade global de todos os elementos de HUD do jogo.
    virtual void setHudVisible(bool visible) = 0;

    /// Consulta se o HUD do jogo está globalmente visível.
    virtual bool isHudVisible() const = 0;

    /// Ativa ou desativa a captura exclusiva do cursor do mouse pela janela de jogo.
    virtual void setMouseCaptured(bool captured) = 0;

    /// Consulta se o mouse está atualmente capturado para movimentação da câmera FPS.
    virtual bool isMouseCaptured() const = 0;

    /// Oculta o cursor visual do mouse na janela.
    virtual void hideCursor() = 0;

    /// Exibe o cursor visual do mouse na janela.
    virtual void showCursor() = 0;

    /// Rola verticalmente o conteúdo de texto da tela de ajuda com base no delta do mouse.
    virtual void scrollHelp(float delta) = 0;
    
    /// Ações semânticas disparadas por cliques ou seleções em botões de menu.
    enum class MenuAction {
        None = 0,    ///< Nenhuma ação pendente.
        NewGame = 1, ///< Iniciar uma nova partida do zero.
        Resume = 2,  ///< Retomar partida em pausa.
        Quit = 3     ///< Encerrar o jogo e fechar a aplicação.
    };

    /// Alterna a visibilidade do menu principal / pausa / fim de jogo.
    virtual void setMenuVisible(bool visible) { (void)visible; }

    /// Consulta se o menu do jogo está atualmente ativo e visível.
    virtual bool isMenuVisible() const { return false; }

    /// Configura os textos do título e corpo descritivo do menu, indicando se há opção de retorno.
    virtual void setMenuContent(std::string_view title, std::string_view content, bool canResume = false) {
        (void)title;
        (void)content;
        (void)canResume;
    }

    /// Consome a próxima ação de menu semântica acionada por clique nos botões.
    virtual MenuAction pollMenuAction() { return MenuAction::None; }

    /// Consome a próxima escolha numérica de menu (compatibilidade retroativa).
    virtual int pollMenuChoice() { return static_cast<int>(pollMenuAction()); }

    /// Rola verticalmente a telemetria da janela de status com base no delta do mouse.
    virtual void scrollStatus(float delta) { (void)delta; }

    /// Alterna o modo de cursor interativo do HUD (estilo tecla ALT em AION 2).
    virtual void setAltCursorMode(bool active) { (void)active; }

    /// Consulta se o modo de cursor interativo por tecla ALT está ativo.
    virtual bool isAltCursorMode() const { return false; }

    /// Atualiza o indicador visual dedicado de estamina na tela (barra inferior + estado de corrida/recarga).
    virtual void setStaminaIndicator(float stamina, float maxStamina, bool sprinting, bool exhausted) {
        (void)stamina;
        (void)maxStamina;
        (void)sprinting;
        (void)exhausted;
    }

    /// Exibe ou oculta a retícula central de mira (habilitada por padrão em 3ª pessoa).
    virtual void setCrosshairVisible(bool visible) { (void)visible; }
};

} // namespace nimbo::renderer
