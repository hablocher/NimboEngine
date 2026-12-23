#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nimbo::audio {

/// Informações e metadados de um arquivo ou stream MP3 sondado via dr_mp3.
struct Mp3AudioInfo {
    std::uint32_t channels{0};
    std::uint32_t sampleRate{0};
    std::uint64_t totalPcmFrames{0};
    float durationSeconds{0.0F};
    bool valid{false};
};

/// Buffer de áudio decodificado em PCM 16-bit interleaved com utilitários de exportação.
struct DecodedPcmAudio {
    std::uint32_t channels{0};
    std::uint32_t sampleRate{0};
    std::uint64_t totalPcmFrames{0};
    std::vector<std::int16_t> samples{};

    [[nodiscard]] float durationSeconds() const {
        if (sampleRate == 0) {
            return 0.0F;
        }
        return static_cast<float>(totalPcmFrames) / static_cast<float>(sampleRate);
    }

    /// Converte os samples PCM 16-bit em um buffer de arquivo WAV RIFF standard em memória.
    [[nodiscard]] std::vector<std::uint8_t> toWavBuffer() const;

    /// Salva o áudio decodificado diretamente como um arquivo WAV no disco.
    bool saveToWavFile(std::string_view outputPath) const;
};

/// Decodificador e utilitário open source de MP3 baseado na biblioteca dr_mp3 (David Reid).
class Mp3Decoder {
public:
    /// Verifica se a extensão do arquivo corresponde ao formato MP3.
    [[nodiscard]] static bool isMp3(std::string_view path);

    /// Obtém metadados de um arquivo MP3 sem decodificar todas as amostras.
    [[nodiscard]] static std::optional<Mp3AudioInfo> probeFile(std::string_view filePath);

    /// Obtém metadados de um buffer MP3 em memória.
    [[nodiscard]] static std::optional<Mp3AudioInfo> probeMemory(const void* data, std::size_t size);

    /// Decodifica um arquivo MP3 completo para amostras PCM 16-bit interleaved.
    [[nodiscard]] static std::optional<DecodedPcmAudio> decodeFile(std::string_view filePath);

    /// Decodifica um buffer MP3 em memória para amostras PCM 16-bit interleaved.
    [[nodiscard]] static std::optional<DecodedPcmAudio> decodeMemory(const void* data, std::size_t size);

    /// Decodifica um arquivo MP3 diretamente para um container WAV em memória.
    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> decodeToWavBuffer(std::string_view filePath);

    /// Converte um arquivo MP3 do disco em um arquivo WAV PCM no disco.
    static bool convertMp3ToWavFile(std::string_view mp3Path, std::string_view wavOutputPath);
};

} // namespace nimbo::audio
