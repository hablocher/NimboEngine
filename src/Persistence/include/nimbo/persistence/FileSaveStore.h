#pragma once

#include "nimbo/persistence/Persistence.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>

namespace nimbo::persistence {

/**
 * @brief Backend de save em disco com escrita temporária e troca de arquivo.
 * Slots aceitam apenas letras, números, `_` e `-`, evitando caminhos arbitrários.
 */
class FileSaveStore final : public ISaveStore {
public:
    /// Define o diretório de saves; a pasta é criada quando necessário.
    explicit FileSaveStore(std::filesystem::path directory)
        : directory_(std::move(directory)) {}

    /// Grava em `.sav.tmp` e renomeia para `.sav` somente após escrita válida.
    bool save(std::string_view slot, std::string_view data) override {
        if (!validSlot(slot)) {
            return false;
        }
        std::error_code error;
        std::filesystem::create_directories(directory_, error);
        if (error) {
            return false;
        }
        const auto savePath = directory_ / (std::string(slot) + ".sav");
        const auto temporaryPath = directory_ / (std::string(slot) + ".sav.tmp");
        std::ofstream file(temporaryPath, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }
        file.write(data.data(), static_cast<std::streamsize>(data.size()));
        file.flush();
        if (!file.good()) {
            file.close();
            std::filesystem::remove(temporaryPath, error);
            return false;
        }
        file.close();

        std::filesystem::remove(savePath, error);
        error.clear();
        std::filesystem::rename(temporaryPath, savePath, error);
        if (error) {
            std::filesystem::remove(temporaryPath, error);
            return false;
        }
        return true;
    }

    /// Lê o slot completo em memória; retorna false se estiver ausente ou inválido.
    bool load(std::string_view slot, std::string& data) const override {
        if (!validSlot(slot)) {
            return false;
        }
        std::ifstream file(directory_ / (std::string(slot) + ".sav"), std::ios::binary);
        if (!file) {
            return false;
        }
        data.assign(
            std::istreambuf_iterator<char>(file),
            std::istreambuf_iterator<char>());
        return !file.bad();
    }

    /// Verifica se o slot corresponde a um arquivo regular.
    bool exists(std::string_view slot) const override {
        if (!validSlot(slot)) {
            return false;
        }
        std::error_code error;
        const bool regular = std::filesystem::is_regular_file(
            directory_ / (std::string(slot) + ".sav"), error);
        return regular && !error;
    }

private:
    static bool validSlot(std::string_view slot) {
        if (slot.empty()) {
            return false;
        }
        for (const char character : slot) {
            if (!(character >= 'a' && character <= 'z')
                && !(character >= 'A' && character <= 'Z')
                && !(character >= '0' && character <= '9')
                && character != '_' && character != '-') {
                return false;
            }
        }
        return true;
    }

    std::filesystem::path directory_;
};

} // namespace nimbo::persistence
