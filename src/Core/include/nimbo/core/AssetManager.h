#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nimbo::core {

/// Interface abstrata para o gerenciador de recursos e sistema de arquivos virtuais (VFS).
///
/// ### Conceitos Fundamentais e Links de Estudo:
/// - **Virtual File System (VFS)**:
///   Camada de abstração que permite que a aplicação acerte recursos através de URIs semânticas (`assets://maps/arena.map`)
///   sem se preocupar se o arquivo reside em uma pasta solta no disco rígido, em um pacote compactado `.zip`,
///   ou em uma partição de rede.
///   Wikis:
///   - https://en.wikipedia.org/wiki/Virtual_file_system
///   - Formato ZIP / DEFLATE: https://en.wikipedia.org/wiki/ZIP_(file_format)
///   - Esquemas URI (Uniform Resource Identifier): https://en.wikipedia.org/wiki/Uniform_Resource_Identifier
/// - **Montagem Dinâmica e Overlay**:
///   Múltiplos caminhos podem ser mapeados e sobrepostos com regras de precedência (comum em motores como idTech/Quake com arquivos .pak/.pk3).
class IAssetManager {
public:
    virtual ~IAssetManager() = default;

    /// Mapeia um esquema virtual (ex: "assets") para um caminho físico no disco (diretório ou arquivo .zip).
    virtual void mount(std::string_view scheme, const std::filesystem::path& physicalPath) = 0;

    /// Remove um mapeamento de esquema virtual.
    virtual void unmount(std::string_view scheme) = 0;

    /// Verifica se um esquema virtual está montado.
    virtual bool hasMount(std::string_view scheme) const = 0;

    /// Verifica se o esquema virtual aponta para um pacote zip compactado.
    virtual bool isZipMount(std::string_view scheme) const = 0;

    /// Resolve uma URI virtual (ex: "assets://maps/arena.json" ou "maps/arena.json") para um caminho físico.
    /// Para pacotes ZIP, retorna o caminho físico do próprio arquivo .zip.
    virtual std::filesystem::path resolve(std::string_view uri) const = 0;

    /// Verifica se o arquivo referenciado pela URI existe fisicamente ou dentro do pacote zip montado.
    virtual bool fileExists(std::string_view uri) const = 0;

    /// Lê todo o conteúdo textual de um arquivo a partir da sua URI (suporta pastas e arquivos .zip).
    /// Lança std::runtime_error com mensagem descritiva caso o arquivo não seja encontrado ou não possa ser lido.
    virtual std::string readTextFile(std::string_view uri) const = 0;

    /// Lê todo o conteúdo binário de um arquivo a partir da sua URI (suporta pastas e arquivos .zip).
    /// Lança std::runtime_error com mensagem descritiva caso o arquivo não seja encontrado ou não possa ser lido.
    virtual std::vector<uint8_t> readBinaryFile(std::string_view uri) const = 0;

    /// Retorna a lista de todos os esquemas montados e seus respectivos diretórios/arquivos físicos.
    virtual std::vector<std::pair<std::string, std::filesystem::path>> mountedPaths() const = 0;

    /// Lista todos os arquivos contidos em um determinado esquema ou prefixo (ex: "assets://maps").
    virtual std::vector<std::string> listFiles(std::string_view uriPrefix = {}) const = 0;
};

/// Implementação padrão do gerenciador de assets e VFS da engine.
class AssetManager final : public IAssetManager {
public:
    /// Construtor padrão que descobre e monta automaticamente os locais pré-definidos (pastas e arquivos .zip).
    AssetManager();

    /// Construtor com caminho base explícito para a pasta ou arquivo .zip padrão.
    explicit AssetManager(const std::filesystem::path& defaultAssetsPath);

    ~AssetManager() override = default;

    void mount(std::string_view scheme, const std::filesystem::path& physicalPath) override;
    void unmount(std::string_view scheme) override;
    bool hasMount(std::string_view scheme) const override;
    bool isZipMount(std::string_view scheme) const override;
    std::filesystem::path resolve(std::string_view uri) const override;
    bool fileExists(std::string_view uri) const override;
    std::string readTextFile(std::string_view uri) const override;
    std::vector<uint8_t> readBinaryFile(std::string_view uri) const override;
    std::vector<std::pair<std::string, std::filesystem::path>> mountedPaths() const override;
    std::vector<std::string> listFiles(std::string_view uriPrefix = {}) const override;

    /// Adiciona um local de busca padrão (pasta ou arquivo .zip) e monta sob o esquema se válido.
    void addSearchLocation(const std::filesystem::path& location);

    /// Retorna a lista de locais de busca configurados.
    const std::vector<std::filesystem::path>& searchLocations() const noexcept;

    /// Retorna a lista de locais e pacotes pré-definidos onde a engine procura recursos por convenção.
    static std::vector<std::filesystem::path> standardPredefinedLocations();

    /// Descobre o primeiro local de assets válido a partir dos locais e nomes pré-definidos.
    static std::filesystem::path discoverAssetsDirectory();

    /// Retorna o diretório do executável em execução.
    static std::filesystem::path executableDirectory();

    /// Verifica se um determinado caminho físico é um arquivo compactado ZIP.
    static bool isZipArchive(const std::filesystem::path& path);

    /// Instância padrão e compartilhada do gerenciador de assets da engine.
    static AssetManager& defaultManager();

private:
    struct MountPoint {
        std::string scheme;
        std::filesystem::path physicalPath;
        bool isZip{false};
    };

    std::vector<MountPoint> mounts_{};
    std::vector<std::filesystem::path> searchLocations_{};

    const MountPoint* findMount(std::string_view scheme) const;
};

} // namespace nimbo::core
