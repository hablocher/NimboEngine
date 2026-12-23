/** @file
 * @brief Decodificação MP3 para PCM usando dr_mp3 sem codecs proprietários. */
#include "nimbo/audio/Mp3Decoder.h"

#define DR_MP3_IMPLEMENTATION
#include "nimbo/audio/dr_mp3.h"

#include <algorithm>
#include <cstring>
#include <fstream>

namespace nimbo::audio {

std::vector<std::uint8_t> DecodedPcmAudio::toWavBuffer() const {
    if (samples.empty() || channels == 0 || sampleRate == 0) {
        return {};
    }

    const std::uint32_t dataSize = static_cast<std::uint32_t>(samples.size() * sizeof(std::int16_t));
    const std::uint32_t fileSize = 36 + dataSize;
    const std::uint16_t blockAlign = static_cast<std::uint16_t>(channels * sizeof(std::int16_t));
    const std::uint32_t byteRate = sampleRate * blockAlign;

    std::vector<std::uint8_t> buffer(44 + dataSize);
    std::uint8_t* p = buffer.data();

    // Cabeçalho RIFF
    std::memcpy(p + 0, "RIFF", 4);
    std::memcpy(p + 4, &fileSize, 4);
    std::memcpy(p + 8, "WAVE", 4);

    // Formato de áudio PCM
    std::memcpy(p + 12, "fmt ", 4);
    const std::uint32_t fmtSize = 16;
    std::memcpy(p + 16, &fmtSize, 4);
    const std::uint16_t audioFormat = 1; // PCM
    std::memcpy(p + 20, &audioFormat, 2);
    const std::uint16_t numChannels = static_cast<std::uint16_t>(channels);
    std::memcpy(p + 22, &numChannels, 2);
    std::memcpy(p + 24, &sampleRate, 4);
    std::memcpy(p + 28, &byteRate, 4);
    std::memcpy(p + 32, &blockAlign, 2);
    const std::uint16_t bitsPerSample = 16;
    std::memcpy(p + 34, &bitsPerSample, 2);

    // Dados PCM
    std::memcpy(p + 36, "data", 4);
    std::memcpy(p + 40, &dataSize, 4);
    std::memcpy(p + 44, samples.data(), dataSize);

    return buffer;
}

bool DecodedPcmAudio::saveToWavFile(std::string_view outputPath) const {
    const auto wav = toWavBuffer();
    if (wav.empty()) {
        return false;
    }
    std::ofstream out(std::string(outputPath), std::ios::binary);
    if (!out) {
        return false;
    }
    out.write(reinterpret_cast<const char*>(wav.data()), static_cast<std::streamsize>(wav.size()));
    return out.good();
}

bool Mp3Decoder::isMp3(std::string_view path) {
    if (path.size() < 4) {
        return false;
    }
    std::string_view ext = path.substr(path.size() - 4);
    return (ext == ".mp3" || ext == ".MP3");
}

std::optional<Mp3AudioInfo> Mp3Decoder::probeMemory(const void* data, std::size_t size) {
    if (!data || size == 0) {
        return std::nullopt;
    }

    drmp3 mp3;
    if (!drmp3_init_memory(&mp3, data, size, nullptr)) {
        return std::nullopt;
    }

    Mp3AudioInfo info;
    info.channels = mp3.channels;
    info.sampleRate = mp3.sampleRate;
    info.totalPcmFrames = drmp3_get_pcm_frame_count(&mp3);
    if (info.sampleRate > 0) {
        info.durationSeconds = static_cast<float>(info.totalPcmFrames) / static_cast<float>(info.sampleRate);
    }
    info.valid = true;

    drmp3_uninit(&mp3);
    return info;
}

std::optional<Mp3AudioInfo> Mp3Decoder::probeFile(std::string_view filePath) {
    std::ifstream file(std::string(filePath), std::ios::binary | std::ios::ate);
    if (!file) {
        return std::nullopt;
    }
    const auto size = static_cast<std::size_t>(file.tellg());
    file.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> buffer(size);
    if (!file.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(size))) {
        return std::nullopt;
    }

    return probeMemory(buffer.data(), buffer.size());
}

std::optional<DecodedPcmAudio> Mp3Decoder::decodeMemory(const void* data, std::size_t size) {
    if (!data || size == 0) {
        return std::nullopt;
    }

    drmp3_config config{};
    drmp3_uint64 totalPCMFrameCount = 0;
    drmp3_int16* pSampleData = drmp3_open_memory_and_read_pcm_frames_s16(
        data, size, &config, &totalPCMFrameCount, nullptr);

    if (!pSampleData) {
        return std::nullopt;
    }

    DecodedPcmAudio decoded;
    decoded.channels = config.channels;
    decoded.sampleRate = config.sampleRate;
    decoded.totalPcmFrames = totalPCMFrameCount;

    const std::size_t sampleCount = static_cast<std::size_t>(totalPCMFrameCount * config.channels);
    decoded.samples.assign(pSampleData, pSampleData + sampleCount);

    drmp3_free(pSampleData, nullptr);
    return decoded;
}

std::optional<DecodedPcmAudio> Mp3Decoder::decodeFile(std::string_view filePath) {
    std::ifstream file(std::string(filePath), std::ios::binary | std::ios::ate);
    if (!file) {
        return std::nullopt;
    }
    const auto size = static_cast<std::size_t>(file.tellg());
    file.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> buffer(size);
    if (!file.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(size))) {
        return std::nullopt;
    }

    return decodeMemory(buffer.data(), buffer.size());
}

std::optional<std::vector<std::uint8_t>> Mp3Decoder::decodeToWavBuffer(std::string_view filePath) {
    auto decoded = decodeFile(filePath);
    if (!decoded) {
        return std::nullopt;
    }
    auto wav = decoded->toWavBuffer();
    if (wav.empty()) {
        return std::nullopt;
    }
    return wav;
}

bool Mp3Decoder::convertMp3ToWavFile(std::string_view mp3Path, std::string_view wavOutputPath) {
    auto decoded = decodeFile(mp3Path);
    if (!decoded) {
        return false;
    }
    return decoded->saveToWavFile(wavOutputPath);
}

} // namespace nimbo::audio
