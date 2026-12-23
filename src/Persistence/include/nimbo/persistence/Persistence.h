#pragma once

#include <filesystem>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace nimbo::persistence {

/**
 * @brief Armazenamento de slots textuais sem depender de disco ou formato específico.
 * @see https://en.wikipedia.org/wiki/Serialization
 */
class ISaveStore {
public:
    virtual ~ISaveStore() = default;
    /// Persiste o conteúdo do slot; retorna false em caso de erro.
    virtual bool save(std::string_view slot, std::string_view data) = 0;
    /// Carrega o conteúdo do slot; retorna false se não existir.
    virtual bool load(std::string_view slot, std::string& data) const = 0;
    /// Consulta a existência do slot.
    virtual bool exists(std::string_view slot) const = 0;
};

/// Cria o backend padrão de save no diretório informado.
std::unique_ptr<ISaveStore> createDefaultSaveStore(const std::filesystem::path& directory);

/// Contrato para localizar o diretório de persistência de uma aplicação.
class ISaveLocation {
public:
    virtual ~ISaveLocation() = default;
    /// Retorna o diretório usado pelo backend.
    virtual std::filesystem::path directory() const = 0;
};

/// Envelope versionado de um save decodificado.
struct SaveRecord {
    std::uint32_t version{0};
    std::string payload;
};

/// Serializa e valida envelopes de save sem acoplar o formato ao backend.
class SaveRestore {
public:
    /// Grava payload com identificador de formato e versão.
    static bool save(
        ISaveStore& store,
        std::string_view slot,
        std::string_view format,
        std::uint32_t version,
        std::string_view payload);

    /// Carrega e valida o formato esperado antes de retornar o registro.
    static bool load(
        const ISaveStore& store,
        std::string_view slot,
        std::string_view expectedFormat,
        SaveRecord& record);

    /// Decodifica um envelope já lido, rejeitando formatos incompatíveis.
    static bool decode(
        std::string_view encoded,
        std::string_view expectedFormat,
        SaveRecord& record);
};

} // namespace nimbo::persistence
