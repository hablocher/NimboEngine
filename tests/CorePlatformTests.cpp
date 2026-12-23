#include "nimbo/core/AssetManager.h"
#include "nimbo/core/EventBus.h"
#include "nimbo/core/Logger.h"
#include "nimbo/platform/PlatformInfo.h"

#include "miniz.h"

#include <csignal>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

void testPlatformName() {
    expect(nimbo::platform::currentPlatformName() == "Windows",
        "platform name must identify Windows on the Windows build");
}

void testLogging() {
    std::ostringstream output;
    std::ostringstream errors;
    auto* originalOutput = std::cout.rdbuf(output.rdbuf());
    auto* originalErrors = std::cerr.rdbuf(errors.rdbuf());

    nimbo::core::logInfo("engine started");
    nimbo::core::logWarning("engine warning");
    nimbo::core::logError("engine failed");

    std::cout.rdbuf(originalOutput);
    std::cerr.rdbuf(errors.rdbuf());

    expect(output.str() == "[INFO] engine started\n[WARNING] engine warning\n",
        "info and warning logging must use the expected format");
    expect(errors.str() == "[ERROR] engine failed\n",
        "error logging must use the expected format");
}

void testEventBus() {
    nimbo::core::EventBus bus;
    int count = 0;
    std::string lastPayload;

    {
        auto handle = bus.subscribeScoped("ping", [&](const std::string& payload) {
            ++count;
            lastPayload = payload;
        });
        expect(handle.active(), "scoped subscription handle must be active");
        bus.publish("ping", "ola");
        expect(count == 1 && lastPayload == "ola", "subscribed handler must receive event");
    }

    bus.publish("ping", "depois");
    expect(count == 1, "destroyed scoped handle must unsubscribe automatically");

    const auto id = bus.subscribe("pong", [&](const std::string&) { ++count; });
    expect(bus.unsubscribe("pong", id), "unsubscribe must return true for existing id");
    expect(!bus.unsubscribe("pong", id), "unsubscribe must return false for already removed id");
    bus.publish("pong", "nao");
    expect(count == 1, "unsubscribed handler must not be called");
}

void testCrashDiagnostics(const char* exePath) {
    {
        nimbo::core::CrashDiagnostics guard;
        (void)guard;
    }
    if (exePath && exePath[0] != '\0') {
        const std::string cmdTerminate = std::string("\"") + exePath + "\" --trigger-crash-terminate >nul 2>&1";
        expect(std::system(cmdTerminate.c_str()) != 0, "crash diagnostics terminate subprocess must exit non-zero");

        const std::string cmdAbort = std::string("\"") + exePath + "\" --trigger-crash-abort >nul 2>&1";
        expect(std::system(cmdAbort.c_str()) != 0, "crash diagnostics abort subprocess must exit non-zero");
    }
}

void testAssetManager() {
    const auto tempDir = std::filesystem::temp_directory_path() / "nimbo_asset_test";
    std::filesystem::create_directories(tempDir);

    const auto testFilePath = tempDir / "sample.txt";
    {
        std::ofstream file(testFilePath);
        file << "Hello Nimbo Engine";
    }

    nimbo::core::AssetManager manager(tempDir);
    expect(manager.hasMount("assets"), "manager should have assets mount");
    expect(!manager.isZipMount("assets"), "assets directory should not be reported as zip");

    manager.mount("custom", tempDir);
    expect(manager.hasMount("custom"), "manager should have custom mount");

    const auto resolved = manager.resolve("custom://sample.txt");
    expect(std::filesystem::exists(resolved), "resolved path should exist");
    expect(manager.fileExists("custom://sample.txt"), "fileExists should be true for sample.txt");
    expect(!manager.fileExists("custom://nonexistent.txt"), "fileExists should be false for nonexistent.txt");

    const auto content = manager.readTextFile("custom://sample.txt");
    expect(content == "Hello Nimbo Engine", "readTextFile should return correct content");

    const auto binaryContent = manager.readBinaryFile("custom://sample.txt");
    expect(binaryContent.size() == 18, "readBinaryFile should return correct byte count");

    // Leitura sem esquema (delega para o primeiro mount "assets")
    expect(manager.fileExists("sample.txt"), "fileExists without scheme should find in assets mount");
    const auto relText = manager.readTextFile("sample.txt");
    expect(relText == "Hello Nimbo Engine", "readTextFile without scheme should work");
    const auto relBin = manager.readBinaryFile("sample.txt");
    expect(relBin.size() == 18, "readBinaryFile without scheme should work");

    // Leitura por caminho direto absoluto
    const auto directBin = manager.readBinaryFile(testFilePath.string());
    expect(directBin.size() == 18, "readBinaryFile with direct path should work");

    bool directEx = false;
    try {
        manager.readBinaryFile(tempDir.string() + "/inexistente_total.txt");
    } catch (const std::exception&) {
        directEx = true;
    }
    expect(directEx, "readBinaryFile on nonexistent direct path should throw");

    bool exceptionThrown = false;
    try {
        manager.readTextFile("custom://nonexistent.txt");
    } catch (const std::exception&) {
        exceptionThrown = true;
    }
    expect(exceptionThrown, "readTextFile should throw on non-existent file");

    const auto unknownResolved = manager.resolve("unknown://file.txt");
    expect(!unknownResolved.empty(), "unknown scheme resolution should return path");

    const auto relativeResolved = manager.resolve("sample.txt");
    expect(std::filesystem::exists(relativeResolved), "relative resolve should find sample.txt in assets mount");

    const auto missingRelative = manager.resolve("missing_rel.txt");
    expect(!missingRelative.empty(), "missing relative should return normalized path");

    const auto absoluteResolved = manager.resolve(testFilePath.string());
    expect(std::filesystem::exists(absoluteResolved), "absolute path resolve should exist");

    expect(!manager.fileExists("custom://"), "directory should not be reported as file");

    const auto listedDir = manager.listFiles("custom://");
    expect(!listedDir.empty(), "listFiles should list directory contents");

    const auto listedWithoutScheme = manager.listFiles("");
    expect(!listedWithoutScheme.empty(), "listFiles without scheme should list contents");

    const auto mounts = manager.mountedPaths();
    expect(mounts.size() == 2, "mountedPaths should return 2 mounts");

    manager.unmount("custom");
    expect(!manager.hasMount("custom"), "custom mount should be unmounted");

    // Testes de pacote ZIP
    const auto zipPath = tempDir / "bundle.zip";
    {
        mz_zip_archive zip{};
        mz_zip_writer_init_file(&zip, zipPath.string().c_str(), 0);
        const char* msg = "conteudo dentro do pacote zip";
        mz_zip_writer_add_mem(&zip, "maps/test_arena.json", msg, std::strlen(msg), MZ_DEFAULT_COMPRESSION);
        const uint8_t binaryData[] = {0x10, 0x20, 0x30, 0x40};
        mz_zip_writer_add_mem(&zip, "textures/wall.bin", binaryData, sizeof(binaryData), MZ_DEFAULT_COMPRESSION);
        mz_zip_writer_finalize_archive(&zip);
        mz_zip_writer_end(&zip);
    }

    expect(nimbo::core::AssetManager::isZipArchive(zipPath), "isZipArchive should identify zip package");
    expect(!nimbo::core::AssetManager::isZipArchive(testFilePath), "isZipArchive should be false for plain text");

    manager.mount("bundle", zipPath);
    expect(manager.hasMount("bundle"), "manager should mount zip archive");
    expect(manager.isZipMount("bundle"), "isZipMount should be true for zip archive");

    expect(manager.fileExists("bundle://maps/test_arena.json"), "fileExists should find file inside zip");
    expect(manager.fileExists("bundle://textures/wall.bin"), "fileExists should find binary inside zip");
    expect(!manager.fileExists("bundle://maps/inexistente.json"), "fileExists should return false for missing in zip");

    const auto zipText = manager.readTextFile("bundle://maps/test_arena.json");
    expect(zipText == "conteudo dentro do pacote zip", "readTextFile should read uncompressed text from zip");

    const auto zipBin = manager.readBinaryFile("bundle://textures/wall.bin");
    expect(zipBin.size() == 4 && zipBin[0] == 0x10 && zipBin[3] == 0x40, "readBinaryFile should read binary from zip");

    const auto zipList = manager.listFiles("bundle://");
    expect(zipList.size() == 2, "listFiles should list 2 files in zip archive");

    const auto zipResolved = manager.resolve("bundle://maps/test_arena.json");
    expect(zipResolved == std::filesystem::weakly_canonical(zipPath), "resolve on zip should return zip physical path");

    bool zipException = false;
    try {
        manager.readTextFile("bundle://nao_existe.txt");
    } catch (const std::exception&) {
        zipException = true;
    }
    expect(zipException, "readTextFile should throw on missing file inside zip");

    // Teste de resolução e leitura relativa quando o primeiro mount for um ZIP
    nimbo::core::AssetManager zipPrimaryManager(zipPath);
    expect(zipPrimaryManager.isZipMount("assets"), "zipPrimaryManager should have assets as zip");
    expect(zipPrimaryManager.fileExists("maps/test_arena.json"), "zipPrimaryManager should find relative file in zip");
    expect(zipPrimaryManager.readTextFile("maps/test_arena.json") == "conteudo dentro do pacote zip", "relative read from zip");
    const auto zipResolvedRel = zipPrimaryManager.resolve("maps/test_arena.json");
    expect(zipResolvedRel == std::filesystem::weakly_canonical(zipPath), "resolve relative in zip should return zip path");
    const auto zipPrimaryList = zipPrimaryManager.listFiles("");
    expect(zipPrimaryList.size() == 2, "listFiles without scheme on zip should list files");

    // Testa normalização de barras invertidas e subcaminho vazio no ZIP
    expect(manager.fileExists("bundle://maps\\test_arena.json"), "fileExists should normalize backslashes in zip");
    expect(!manager.fileExists("bundle://///"), "fileExists should return false for empty normalized zip path");
    expect(manager.listFiles("bundle://maps/").size() == 1, "listFiles with prefix should filter zip entries");
    expect(!manager.fileExists("bundle://maps"), "directory inside zip should not be reported as file");

    // Testa arquivo ZIP inválido/corrompido
    const auto fakeZipPath = tempDir / "not_a_zip.zip";
    {
        std::ofstream fake(fakeZipPath);
        fake << "nao e um arquivo zip valido";
    }
    expect(nimbo::core::AssetManager::isZipArchive(fakeZipPath), "extension .zip should be treated as zip");
    nimbo::core::AssetManager badZipMgr(fakeZipPath);
    expect(!badZipMgr.fileExists("qualquer.txt"), "invalid zip should report fileExists false");
    expect(badZipMgr.listFiles("").empty(), "invalid zip should list empty files");
    bool badZipEx = false;
    try {
        (void)badZipMgr.readBinaryFile("qualquer.txt");
    } catch (const std::exception&) {
        badZipEx = true;
    }
    expect(badZipEx, "invalid zip should throw on readBinaryFile");

    // Testa esquema desconhecido em fileExists e caminho inexistente em isZipArchive
    expect(!manager.fileExists("desconhecido://nao_existe.txt"), "unknown scheme fileExists should be false");
    expect(!nimbo::core::AssetManager::isZipArchive(tempDir / "nao_existe.bin"), "nonexistent file is not zip");
    expect(!zipPrimaryManager.fileExists("nao_existe_no_zip.txt"), "missing relative in zip should be false");

    manager.unmount("bundle");
    expect(!manager.hasMount("bundle"), "zip should unmount cleanly");

    // Testes de locais padrão pré-definidos e executável
    const auto exeDir = nimbo::core::AssetManager::executableDirectory();
    expect(!exeDir.empty(), "executableDirectory should not be empty");

    // Testa descoberta com múltiplas variáveis de ambiente
    _putenv("NIMBO_DATA_DIR=C:\\");
    _putenv("NIMBO_ASSETS_PATH=C:\\");
    const auto standardLocations = nimbo::core::AssetManager::standardPredefinedLocations();
    expect(!standardLocations.empty(), "standardPredefinedLocations should return found locations");
    _putenv("NIMBO_DATA_DIR=");
    _putenv("NIMBO_ASSETS_PATH=");

    // Teste de addSearchLocation
    manager.addSearchLocation(tempDir);
    expect(manager.searchLocations().size() == 1, "addSearchLocation should track search location");

    std::filesystem::remove_all(tempDir);

    _putenv("NIMBO_ASSETS_DIR=C:\\");
    nimbo::core::AssetManager envManager;
    expect(envManager.hasMount("assets"), "envManager should mount assets via env var");
    _putenv("NIMBO_ASSETS_DIR=");

    auto& defaultMgr = nimbo::core::AssetManager::defaultManager();
    expect(defaultMgr.hasMount("assets"), "defaultManager should mount assets");
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc > 1 && std::string(argv[1]) == "--trigger-crash-terminate") {
        nimbo::core::CrashDiagnostics guard;
        (void)guard;
        std::terminate();
    }
    if (argc > 1 && std::string(argv[1]) == "--trigger-crash-abort") {
        nimbo::core::CrashDiagnostics guard;
        (void)guard;
        std::raise(SIGABRT);
    }

    testPlatformName();
    testLogging();
    testEventBus();
    testCrashDiagnostics(argc > 0 ? argv[0] : nullptr);
    testAssetManager();

    if (failures != 0) {
        return 1;
    }

    std::cout << "All tests passed\n";
    return 0;
}
