#include "nimbo/core/Logger.h"
#include "nimbo/world/MapLoader.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>

namespace fs = std::filesystem;

void printUsage(const char* exeName) {
    std::cout << "Nimbo Engine Map Converter Tool\n";
    std::cout << "Converte bi-direcionalmente entre mapas Nimbo JSON e TrenchBroom (.map)\n\n";
    std::cout << "Uso:\n";
    std::cout << "  " << exeName << " <arquivo_origem> [arquivo_destino] [opcoes]\n\n";
    std::cout << "Opcoes:\n";
    std::cout << "  --scale <valor>    Fator de escala (padrao: 32.0 unidades = 1 metro)\n";
    std::cout << "  --standard         Exportar formato Quake Standard em vez de Valve 220\n";
    std::cout << "  --help             Exibe esta mensagem de ajuda\n\n";
    std::cout << "Exemplos:\n";
    std::cout << "  " << exeName << " training_arena.json training_arena.map\n";
    std::cout << "  " << exeName << " custom_arena.map custom_arena.json\n";
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    std::string inputPathStr{};
    std::string outputPathStr{};
    nimbo::world::TrenchBroomConfig config{};

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "--standard") {
            config.exportValve220 = false;
        } else if (arg == "--scale" && i + 1 < argc) {
            config.scale = std::stof(argv[++i]);
        } else if (inputPathStr.empty()) {
            inputPathStr = arg;
        } else if (outputPathStr.empty()) {
            outputPathStr = arg;
        }
    }

    if (inputPathStr.empty()) {
        std::cerr << "Erro: Nenhum arquivo de entrada fornecido.\n";
        return 1;
    }

    fs::path inPath{inputPathStr};
    if (!fs::exists(inPath)) {
        std::cerr << "Erro: Arquivo nao encontrado: " << inPath.string() << "\n";
        return 1;
    }

    if (outputPathStr.empty()) {
        if (inPath.extension() == ".json") {
            outputPathStr = (inPath.parent_path() / (inPath.stem().string() + ".map")).string();
        } else {
            outputPathStr = (inPath.parent_path() / (inPath.stem().string() + ".json")).string();
        }
    }

    fs::path outPath{outputPathStr};

    try {
        std::cout << "Carregando mapa de: " << inPath.string() << " ...\n";
        const auto map = nimbo::world::MapLoader::loadFromFile(inPath);

        std::cout << "  Nome do mapa: " << map.name << "\n";
        std::cout << "  Caixas estaticas: " << map.staticBoxes.size() << "\n";
        std::cout << "  Rampas: " << map.ramps.size() << "\n";
        std::cout << "  Escadas verticais: " << map.ladders.size() << "\n";
        std::cout << "  Entidades: " << map.entities.size() << "\n";

        std::cout << "Salvando mapa em: " << outPath.string() << " ...\n";
        bool success = false;
        if (outPath.extension() == ".map") {
            success = nimbo::world::MapLoader::saveToMapFile(map, outPath, config);
        } else {
            success = nimbo::world::MapLoader::saveToFile(map, outPath);
        }

        if (success) {
            std::cout << "Conversao concluida com sucesso!\n";
            return 0;
        } else {
            std::cerr << "Erro ao gravar arquivo de saida: " << outPath.string() << "\n";
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "Excecao durante a conversao: " << e.what() << "\n";
        return 1;
    }
}
