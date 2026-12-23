#pragma once

#include <optional>
#include <string_view>

namespace nimbo::renderer {

/**
 * @brief Objeto visual anexável a um nó de cena.
 * Implementações podem representar malhas, sprites, partículas ou objetos manuais.
 * @see https://en.wikipedia.org/wiki/Skeletal_animation
 */
class ISceneObject {
public:
    virtual ~ISceneObject() = default;
    /// Seleciona o material usado pelo backend gráfico.
    virtual void setMaterialName(std::string_view name) = 0;
    /// Habilita ou desabilita a projeção de sombras.
    virtual void setCastShadows(bool cast) = 0;
    /// Controla visibilidade sem remover o objeto da cena.
    virtual void setVisible(bool visible) = 0;

    /// Consulta uma animação esquelética ou de vértices da malha, sem criar estados.
    virtual bool hasAnimation(std::string_view name) const { (void)name; return false; }
    /// Animações habilitadas avançam automaticamente a cada quadro; desabilitar pausa sem reiniciar.
    virtual bool animationEnabled(std::string_view name) const { (void)name; return false; }
    /// Ativa ou pausa uma animação sem alterar sua posição atual.
    virtual bool setAnimationEnabled(std::string_view name, bool enabled) { (void)name; (void)enabled; return false; }
    /// Define se a animação volta ao início após terminar.
    virtual bool setAnimationLoop(std::string_view name, bool loop) { (void)name; (void)loop; return false; }
    /// Define a posição em segundos, limitada à duração da animação; pode reiniciá-la com zero.
    virtual bool setAnimationTime(std::string_view name, float seconds) { (void)name; (void)seconds; return false; }
    /// Retorna a posição atual em segundos, se a animação existir.
    virtual std::optional<float> animationTime(std::string_view name) const { (void)name; return std::nullopt; }
    /// Retorna a duração total em segundos, se a animação existir.
    virtual std::optional<float> animationLength(std::string_view name) const { (void)name; return std::nullopt; }
};

} // namespace nimbo::renderer
