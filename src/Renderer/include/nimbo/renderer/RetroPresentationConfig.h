/**
 * @file
 * @brief Configuração agnóstica de apresentação retrô (downscaling e pós-processamento).
 * Permite que jogos solicitem estética PS1/Quake ou CRT sem acoplar a engine ao Ogre.
 */
#pragma once

#include <cstdint>

namespace nimbo::renderer {

/// Modo de reamostragem ao escalar a resolução interna para a janela final.
enum class UpscaleFilter : std::uint8_t {
    NearestNeighbor = 0, ///< Mantém pixels nítidos (estilo PS1/Quake).
    Bilinear             ///< Suaviza a transição entre pixels.
};

/// Parâmetros agnósticos de renderização retrô e pós-processamento de tela cheia.
struct RetroPresentationConfig {
    bool enableDownscale{false};
    std::uint32_t internalWidth{640};
    std::uint32_t internalHeight{360};
    UpscaleFilter filter{UpscaleFilter::NearestNeighbor};

    bool enableDithering{false};
    std::uint8_t colorBitsPerChannel{5}; ///< 5 bits ≈ 32 níveis por canal (estética retrô).

    bool enableScanlines{false};
    float scanlineIntensity{0.18F}; ///< Faixa recomendada: 0.0 a 0.5.
};

} // namespace nimbo::renderer
