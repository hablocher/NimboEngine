#pragma once

#include "nimbo/physics/Physics.h"
#include "nimbo/world/MapDefinition.h"

#include <string>
#include <string_view>

namespace nimbo::world {

/// Configurações para conversão entre o modelo da engine e mapas do TrenchBroom.
///
/// ### Conceitos Teóricos e Links de Estudo:
/// - **Quake .map File Format**: Estrutura textual baseada em entidades e brushes convexos definidos por planos.
///   Wikis:
///   - https://quakewiki.org/wiki/Quake_Map_Format
///   - https://developer.valvesoftware.com/wiki/MAP_file_format
/// - **Formato Valve 220**: Extensão com vetores de projeção de textura U/V explícitos em cada plano.
///   Wiki: https://developer.valvesoftware.com/wiki/Valve_220
/// - **Geometria Convexa e Semiespaços (Half-spaces)**:
///   Wikis:
///   - https://en.wikipedia.org/wiki/Convex_polyhedron
///   - https://en.wikipedia.org/wiki/Half-space_(geometry)
struct TrenchBroomConfig {
    /// Fator de escala: quantidade de unidades TrenchBroom equivalentes a 1 metro. Padrão: 32.0.
    /// Em jogos estilo Quake/Source, 1 unidade de mapa geralmente varia entre 1 e 1.5 polegadas (32u ~ 1m a 40u ~ 1m).
    float scale{32.0F};

    /// Se verdadeiro, exporta no formato Valve 220 (com vetores de projeção de textura [Ux Uy Uz Shift] [Vx Vy Vz Shift]).
    /// Se falso, exporta no formato Quake Standard (com shift e rotação escalares simples).
    bool exportValve220{true};

    /// Textura padrão atribuída a faces sem material explícito.
    std::string defaultTexture{"NimboWallMaterial"};

    /// Identificador opcional do jogo no editor; vazio não exporta o metadado.
    std::string gameName{};
};

/// Conversor bi-direcional entre MapDefinition e formato de mapa TrenchBroom (.map).
///
/// ### Princípios Fundamentais de Operação:
/// 1. **Transformação de Sistemas de Coordenadas (Frame of Reference)**:
///    - **Nimbo Engine**: Y-up, -Z forward, mão direita (padrão de renderizadores modernos como Ogre3D/OpenGL/Vulkan).
///    - **TrenchBroom / Quake**: Z-up, +Y forward, mão direita.
///    - Relação matemática:
///      \f$ X_{TB} = X_{Nimbo} \times \text{escala} \f$
///      \f$ Y_{TB} = -Z_{Nimbo} \times \text{escala} \f$
///      \f$ Z_{TB} = Y_{Nimbo} \times \text{escala} \f$
///    - Wiki sobre sistemas de coordenadas: https://en.wikipedia.org/wiki/Cartesian_coordinate_system
///
/// 2. **Reconstrução de Vértices a partir de Planos (Half-space Intersection)**:
///    No formato `.map`, um pincel (*brush*) não armazena vértices, mas sim os planos infinitos que delimitam
///    o sólido convexo. Os vértices são obtidos pela interseção 3 a 3 desses planos via Regra de Cramer / Produto Misto,
///    descartando pontos fora do sólido:
///    - Wiki: https://en.wikipedia.org/wiki/Plane%E2%80%93plane_intersection
///    - Wiki: https://en.wikipedia.org/wiki/Triple_product
class MapFormatTrenchBroom {
public:
    /// Exporta uma MapDefinition para uma string contendo o arquivo .map completo.
    static std::string exportToMapString(
        const MapDefinition& map,
        const TrenchBroomConfig& config = {});

    /// Importa uma MapDefinition a partir do texto de um arquivo .map (Valve 220 ou Standard).
    static MapDefinition importFromMapString(
        std::string_view mapText,
        const TrenchBroomConfig& config = {});

    /// Converte um vetor do sistema de coordenadas Nimbo (Y-up, -Z forward)
    /// para TrenchBroom (Z-up, +Y forward).
    static physics::Vector3 toTrenchBroomCoords(
        const physics::Vector3& v,
        float scale = 32.0F) noexcept;

    /// Converte um vetor do sistema de coordenadas TrenchBroom (Z-up, +Y forward)
    /// para Nimbo (Y-up, -Z forward).
    static physics::Vector3 toNimboCoords(
        const physics::Vector3& v,
        float scale = 32.0F) noexcept;
};

} // namespace nimbo::world
