/**
 * @file
 * @brief Implementação do VFS: URIs, diretórios, ZIP e descoberta de assets.
 * @see https://en.wikipedia.org/wiki/Virtual_file_system
 */
#include "nimbo/core/AssetManager.h"
#include "nimbo/core/Logger.h"

#include "miniz.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace nimbo::core {

namespace {

constexpr std::string_view kUriSchemeSeparator = "://";

std::pair<std::string_view, std::string_view> parseUri(std::string_view uri) {
    const auto sepPos = uri.find(kUriSchemeSeparator);
    if (sepPos != std::string_view::npos) {
        return {uri.substr(0, sepPos), uri.substr(sepPos + kUriSchemeSeparator.length())};
    }
    return {{}, uri};
}

std::string normalizeZipSubpath(std::string_view subpath) {
    std::string s;
    s.reserve(subpath.size());
    for (char c : subpath) {
        if (c == '\\') {
            s.push_back('/');
        } else {
            s.push_back(c);
        }
    }
    const size_t start = s.find_first_not_of('/');
    if (start != std::string::npos) {
        return s.substr(start);
    }
    return "";
}

struct CachedZipArchive {
    mz_zip_archive archive{};
    bool valid{false};

    explicit CachedZipArchive(const std::string& zipStr) {
        valid = mz_zip_reader_init_file(&archive, zipStr.c_str(), 0) != 0;
    }

    ~CachedZipArchive() {
        if (valid) {
            mz_zip_reader_end(&archive);
        }
    }
};

std::mutex gZipCacheMutex;
std::unordered_map<std::string, std::shared_ptr<CachedZipArchive>> gZipCache;

std::shared_ptr<CachedZipArchive> acquireZipArchive(const std::filesystem::path& zipPath) {
    const std::string zipStr = zipPath.string();
    const std::lock_guard lock(gZipCacheMutex);
    auto it = gZipCache.find(zipStr);
    if (it != gZipCache.end() && it->second && it->second->valid) {
        return it->second;
    }
    auto opened = std::make_shared<CachedZipArchive>(zipStr);
    if (!opened->valid) {
        return nullptr;
    }
    gZipCache[zipStr] = opened;
    return opened;
}

void evictZipArchive(const std::filesystem::path& zipPath) {
    const std::string zipStr = zipPath.string();
    const std::lock_guard lock(gZipCacheMutex);
    gZipCache.erase(zipStr);
}

bool zipContainsFile(const std::filesystem::path& zipPath, const std::string& subpath) {
    const auto zip = acquireZipArchive(zipPath);
    if (!zip) {
        return false;
    }
    const std::lock_guard lock(gZipCacheMutex);
    const std::string normalized = normalizeZipSubpath(subpath);
    const int index = mz_zip_reader_locate_file(&zip->archive, normalized.c_str(), nullptr, 0);
    bool exists = false;
    if (index >= 0) {
        exists = !mz_zip_reader_is_file_a_directory(&zip->archive, static_cast<mz_uint>(index));
    }
    return exists;
}

std::vector<uint8_t> zipExtractBinary(const std::filesystem::path& zipPath, const std::string& subpath) {
    const std::string zipStr = zipPath.string();
    const auto zip = acquireZipArchive(zipPath);
    if (!zip) {
        throw std::runtime_error("AssetManager: falha ao abrir arquivo zip: " + zipStr);
    }
    const std::lock_guard lock(gZipCacheMutex);
    const std::string normalized = normalizeZipSubpath(subpath);
    const int index = mz_zip_reader_locate_file(&zip->archive, normalized.c_str(), nullptr, 0);
    if (index < 0 || mz_zip_reader_is_file_a_directory(&zip->archive, static_cast<mz_uint>(index))) {
        throw std::runtime_error("AssetManager: arquivo não encontrado dentro do pacote zip " + zipStr + ": " + normalized);
    }
    size_t uncompSize = 0;
    void* p = mz_zip_reader_extract_to_heap(&zip->archive, static_cast<mz_uint>(index), &uncompSize, 0);
    if (!p) {
        throw std::runtime_error("AssetManager: falha ao descompactar arquivo dentro do pacote zip " + zipStr + ": " + normalized);
    }
    std::vector<uint8_t> result(static_cast<const uint8_t*>(p), static_cast<const uint8_t*>(p) + uncompSize);
    mz_free(p);
    return result;
}

std::vector<std::string> zipListFiles(const std::filesystem::path& zipPath, const std::string& prefix) {
    std::vector<std::string> files;
    const auto zip = acquireZipArchive(zipPath);
    if (!zip) {
        return files;
    }
    const std::lock_guard lock(gZipCacheMutex);
    const std::string normPrefix = normalizeZipSubpath(prefix);
    const mz_uint numFiles = mz_zip_reader_get_num_files(&zip->archive);
    for (mz_uint i = 0; i < numFiles; ++i) {
        mz_zip_archive_file_stat stat{};
        if (mz_zip_reader_file_stat(&zip->archive, i, &stat)) {
            if (!stat.m_is_directory) {
                std::string filename = stat.m_filename;
                if (normPrefix.empty() || filename.rfind(normPrefix, 0) == 0) {
                    files.push_back(std::move(filename));
                }
            }
        }
    }
    return files;
}

} // namespace

AssetManager::AssetManager() {
    mount("assets", discoverAssetsDirectory());
}

AssetManager::AssetManager(const std::filesystem::path& defaultAssetsPath) {
    mount("assets", defaultAssetsPath);
}

void AssetManager::mount(std::string_view scheme, const std::filesystem::path& physicalPath) {
    unmount(scheme);
    const auto canonical = std::filesystem::weakly_canonical(physicalPath);
    const bool isZip = isZipArchive(canonical);
    mounts_.push_back({std::string(scheme), canonical, isZip});
}

void AssetManager::unmount(std::string_view scheme) {
    for (const auto& m : mounts_) {
        if (m.scheme == scheme && m.isZip) {
            evictZipArchive(m.physicalPath);
        }
    }
    mounts_.erase(
        std::remove_if(
            mounts_.begin(),
            mounts_.end(),
            [scheme](const MountPoint& m) { return m.scheme == scheme; }),
        mounts_.end());
}

bool AssetManager::hasMount(std::string_view scheme) const {
    return findMount(scheme) != nullptr;
}

bool AssetManager::isZipMount(std::string_view scheme) const {
    const auto* m = findMount(scheme);
    return m != nullptr && m->isZip;
}

const AssetManager::MountPoint* AssetManager::findMount(std::string_view scheme) const {
    for (const auto& m : mounts_) {
        if (m.scheme == scheme) {
            return &m;
        }
    }
    return nullptr;
}

std::filesystem::path AssetManager::resolve(std::string_view uri) const {
    const auto [scheme, subpath] = parseUri(uri);

    if (!scheme.empty()) {
        const auto* m = findMount(scheme);
        if (m != nullptr) {
            if (m->isZip) {
                return m->physicalPath;
            }
            return (m->physicalPath / std::filesystem::path(subpath)).lexically_normal();
        }
        return std::filesystem::path(subpath).lexically_normal();
    }

    // Sem esquema: tenta montar relativo ao primeiro mount ("assets")
    const std::filesystem::path candidatePath(uri);
    if (!candidatePath.is_absolute() && !mounts_.empty()) {
        const auto& first = mounts_.front();
        if (first.isZip) {
            if (zipContainsFile(first.physicalPath, std::string(uri))) {
                return first.physicalPath;
            }
        } else {
            const auto inDefault = (first.physicalPath / candidatePath).lexically_normal();
            if (std::filesystem::exists(inDefault)) {
                return inDefault;
            }
        }
    }

    return candidatePath.lexically_normal();
}

bool AssetManager::fileExists(std::string_view uri) const {
    const auto [scheme, subpath] = parseUri(uri);

    if (!scheme.empty()) {
        const auto* m = findMount(scheme);
        if (m != nullptr) {
            if (m->isZip) {
                return zipContainsFile(m->physicalPath, std::string(subpath));
            }
            const auto path = (m->physicalPath / std::filesystem::path(subpath)).lexically_normal();
            return std::filesystem::exists(path) && !std::filesystem::is_directory(path);
        }
        const auto path = std::filesystem::path(subpath).lexically_normal();
        return std::filesystem::exists(path) && !std::filesystem::is_directory(path);
    }

    if (!mounts_.empty() && fileExists(std::string(mounts_.front().scheme) + "://" + std::string(uri))) {
        return true;
    }

    const auto directPath = std::filesystem::path(uri).lexically_normal();
    return std::filesystem::exists(directPath) && !std::filesystem::is_directory(directPath);
}

std::string AssetManager::readTextFile(std::string_view uri) const {
    const auto bytes = readBinaryFile(uri);
    return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

std::vector<uint8_t> AssetManager::readBinaryFile(std::string_view uri) const {
    const auto [scheme, subpath] = parseUri(uri);

    if (!scheme.empty()) {
        const auto* m = findMount(scheme);
        if (m != nullptr) {
            if (m->isZip) {
                return zipExtractBinary(m->physicalPath, std::string(subpath));
            }
            const auto physicalPath = (m->physicalPath / std::filesystem::path(subpath)).lexically_normal();
            std::ifstream file(physicalPath, std::ios::in | std::ios::binary);
            if (!file.is_open()) {
                throw std::runtime_error(
                    "AssetManager: não foi possível abrir o arquivo de asset: " + physicalPath.string()
                    + " (resolvido a partir da URI: " + std::string(uri) + ")");
            }
            return std::vector<uint8_t>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        }
    }

    if (!mounts_.empty() && fileExists(std::string(mounts_.front().scheme) + "://" + std::string(uri))) {
        return readBinaryFile(std::string(mounts_.front().scheme) + "://" + std::string(uri));
    }

    const auto directPath = std::filesystem::path(uri).lexically_normal();
    std::ifstream file(directPath, std::ios::in | std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error(
            "AssetManager: não foi possível abrir o arquivo de asset: " + directPath.string()
            + " (URI: " + std::string(uri) + ")");
    }
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

std::vector<std::string> AssetManager::listFiles(std::string_view uriPrefix) const {
    const auto [scheme, subpath] = parseUri(uriPrefix);

    if (!scheme.empty()) {
        const auto* m = findMount(scheme);
        if (m != nullptr) {
            if (m->isZip) {
                return zipListFiles(m->physicalPath, std::string(subpath));
            }
            std::vector<std::string> result;
            const auto searchRoot = (m->physicalPath / std::filesystem::path(subpath)).lexically_normal();
            if (std::filesystem::exists(searchRoot) && std::filesystem::is_directory(searchRoot)) {
                for (const auto& entry : std::filesystem::recursive_directory_iterator(searchRoot)) {
                    if (entry.is_regular_file()) {
                        result.push_back(std::filesystem::relative(entry.path(), m->physicalPath).generic_string());
                    }
                }
            }
            return result;
        }
    }

    if (!mounts_.empty()) {
        return listFiles(std::string(mounts_.front().scheme) + "://" + std::string(uriPrefix));
    }

    return {};
}

std::vector<std::pair<std::string, std::filesystem::path>> AssetManager::mountedPaths() const {
    std::vector<std::pair<std::string, std::filesystem::path>> result;
    result.reserve(mounts_.size());
    for (const auto& m : mounts_) {
        result.emplace_back(m.scheme, m.physicalPath);
    }
    return result;
}

void AssetManager::addSearchLocation(const std::filesystem::path& location) {
    const auto canonical = std::filesystem::weakly_canonical(location);
    if (std::find(searchLocations_.begin(), searchLocations_.end(), canonical) == searchLocations_.end()) {
        searchLocations_.push_back(canonical);
    }
    if (std::filesystem::exists(canonical)) {
        mount("assets", canonical);
    }
}

const std::vector<std::filesystem::path>& AssetManager::searchLocations() const noexcept {
    return searchLocations_;
}

AssetManager& AssetManager::defaultManager() {
    static AssetManager instance;
    return instance;
}

bool AssetManager::isZipArchive(const std::filesystem::path& path) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        return false;
    }
    auto ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    if (ext == ".zip") {
        return true;
    }
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }
    uint32_t signature = 0;
    file.read(reinterpret_cast<char*>(&signature), sizeof(signature));
    return signature == 0x04034b50 || signature == 0x06054b50;
}

std::filesystem::path AssetManager::executableDirectory() {
#if defined(_WIN32)
    wchar_t buffer[MAX_PATH];
    const DWORD len = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    if (len > 0) {
        return std::filesystem::path(buffer).parent_path().lexically_normal();
    }
#endif
    return std::filesystem::current_path();
}

std::vector<std::filesystem::path> AssetManager::standardPredefinedLocations() {
    std::vector<std::filesystem::path> locations;

    // 1. Variáveis de ambiente convencionais
    for (const char* envVar : {"NIMBO_ASSETS_DIR", "NIMBO_DATA_DIR", "NIMBO_ASSETS_PATH"}) {
        if (const char* envVal = std::getenv(envVar)) {
            if (*envVal) {
                const std::filesystem::path p(envVal);
                if (std::filesystem::exists(p)) {
                    locations.push_back(std::filesystem::weakly_canonical(p));
                }
            }
        }
    }

    // 2. Nomes pré-definidos de pastas e arquivos compactados de recursos da engine
    static constexpr std::string_view kCandidateNames[] = {
        "assets",
        "assets.zip",
        "data",
        "data.zip",
        "content",
        "content.zip"
    };

    // 3. Raízes de busca: diretório do executável e diretório de trabalho atual (CWD)
    std::vector<std::filesystem::path> baseRoots;
    const auto exeDir = executableDirectory();
    if (!exeDir.empty()) {
        baseRoots.push_back(exeDir);
    }
    std::error_code ec;
    const auto cwd = std::filesystem::current_path(ec);
    if (!ec && (baseRoots.empty() || cwd != baseRoots.front())) {
        baseRoots.push_back(cwd);
    }

    // Para cada diretório-base, busca localmente e sobe até 5 níveis na árvore
    for (const auto& base : baseRoots) {
        auto current = base;
        for (int depth = 0; depth < 5; ++depth) {
            for (const auto& name : kCandidateNames) {
                const auto candidate = (current / name).lexically_normal();
                if (std::filesystem::exists(candidate)) {
                    const auto canonical = std::filesystem::weakly_canonical(candidate);
                    if (std::find(locations.begin(), locations.end(), canonical) == locations.end()) {
                        locations.push_back(canonical);
                    }
                }
            }
            if (!current.has_parent_path() || current == current.parent_path()) {
                break;
            }
            current = current.parent_path();
        }
    }

    return locations;
}

std::filesystem::path AssetManager::discoverAssetsDirectory() {
    const auto candidates = standardPredefinedLocations();
    if (!candidates.empty()) {
        return candidates.front();
    }
    return (std::filesystem::current_path() / "assets").lexically_normal();
}

} // namespace nimbo::core
