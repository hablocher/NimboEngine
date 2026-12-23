#pragma once

#include "nimbo/core/AssetManager.h"
#include "nimbo/world/MapDefinition.h"
#include "nimbo/world/MapFormatTrenchBroom.h"

#include <filesystem>
#include <string>
#include <string_view>

namespace nimbo::world {

/// Carregador e serializador de arquivos de mapa da engine Nimbo.
class MapLoader {
public:
    /// Desserializa um mapa a partir de uma string JSON.
    /// Lança std::runtime_error em caso de erro de sintaxe ou valores fora do padrão.
    static MapDefinition loadFromJsonString(std::string_view jsonContent);

    /// Desserializa um mapa a partir de texto no formato TrenchBroom .map.
    static MapDefinition loadFromMapString(
        std::string_view mapText,
        const TrenchBroomConfig& config = {});

    /// Carrega um mapa a partir de um arquivo físico ou URI virtual (ex: "assets://maps/arena.json" ou "assets://maps/arena.map").
    /// Detecta automaticamente se o arquivo é JSON ou TrenchBroom .map pela extensão ou conteúdo.
    /// Se assetManager for nulo, tenta usar AssetManager::defaultManager() ou caminho direto no filesystem.
    static MapDefinition loadFromFile(
        const std::filesystem::path& pathOrUri,
        const core::IAssetManager* assetManager = nullptr);

    /// Serializa uma estrutura de mapa para uma string formatada em JSON.
    static std::string saveToJsonString(const MapDefinition& map, int indent = 2);

    /// Salva um mapa diretamente em um arquivo no disco no formato JSON.
    static bool saveToFile(const MapDefinition& map, const std::filesystem::path& outputPath);

    /// Serializa uma estrutura de mapa para uma string no formato TrenchBroom .map.
    static std::string saveToMapString(
        const MapDefinition& map,
        const TrenchBroomConfig& config = {});

    /// Salva um mapa diretamente em um arquivo no formato TrenchBroom .map.
    static bool saveToMapFile(
        const MapDefinition& map,
        const std::filesystem::path& outputPath,
        const TrenchBroomConfig& config = {});
};

} // namespace nimbo::world
