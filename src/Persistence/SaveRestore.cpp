/** @file
 * @brief Persistência de save slots, snapshots e arquivo de save por aplicação. */
#include "nimbo/persistence/Persistence.h"
#include "nimbo/persistence/FileSaveStore.h"

#include <charconv>
#include <string>

namespace nimbo::persistence {
namespace {

constexpr std::string_view kMagic = "NIMBO_SAVE";

bool validFormat(std::string_view format) {
    if (format.empty()) {
        return false;
    }
    for (const char character : format) {
        if (!(character >= 'a' && character <= 'z')
            && !(character >= 'A' && character <= 'Z')
            && !(character >= '0' && character <= '9')
            && character != '_' && character != '-') {
            return false;
        }
    }
    return true;
}

} // namespace

bool SaveRestore::save(
    ISaveStore& store,
    std::string_view slot,
    std::string_view format,
    std::uint32_t version,
    std::string_view payload) {
    if (!validFormat(format) || version == 0) {
        return false;
    }
    return store.save(
        slot,
        std::string(kMagic) + ' ' + std::string(format) + ' '
            + std::to_string(version) + '\n' + std::string(payload));
}

bool SaveRestore::load(
    const ISaveStore& store,
    std::string_view slot,
    std::string_view expectedFormat,
    SaveRecord& record) {
    std::string encoded;
    return store.load(slot, encoded) && decode(encoded, expectedFormat, record);
}

bool SaveRestore::decode(
    std::string_view encoded,
    std::string_view expectedFormat,
    SaveRecord& record) {
    const std::size_t lineEnd = encoded.find('\n');
    if (lineEnd == std::string_view::npos || !validFormat(expectedFormat)) {
        return false;
    }

    const std::string_view header = encoded.substr(0, lineEnd);
    const std::size_t firstSeparator = header.find(' ');
    const std::size_t secondSeparator =
        firstSeparator == std::string_view::npos ? std::string_view::npos
                                                  : header.find(' ', firstSeparator + 1);
    if (firstSeparator == std::string_view::npos
        || secondSeparator == std::string_view::npos
        || header.substr(0, firstSeparator) != kMagic
        || header.substr(firstSeparator + 1, secondSeparator - firstSeparator - 1)
            != expectedFormat) {
        return false;
    }

    const std::string_view versionText = header.substr(secondSeparator + 1);
    std::uint32_t version = 0;
    const auto [end, error] =
        std::from_chars(versionText.data(), versionText.data() + versionText.size(), version);
    if (error != std::errc{} || end != versionText.data() + versionText.size() || version == 0) {
        return false;
    }

    record.version = version;
    record.payload.assign(encoded.substr(lineEnd + 1));
    return true;
}

std::unique_ptr<ISaveStore> createDefaultSaveStore(const std::filesystem::path& directory) {
    return std::make_unique<FileSaveStore>(directory);
}

} // namespace nimbo::persistence
