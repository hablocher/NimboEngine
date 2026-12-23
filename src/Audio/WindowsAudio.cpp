/** @file
 * @brief Backend de áudio Windows/MCI e roteamento de efeitos e música. */
#include "nimbo/audio/WindowsAudio.h"
#include "nimbo/audio/Mp3Decoder.h"
#include "nimbo/core/AssetManager.h"
#include "nimbo/core/Logger.h"

#ifdef _WIN32
#include <Windows.h>
#include <mmsystem.h>
#endif

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace nimbo::audio {
namespace {

std::string resolveAudioAsset(std::string_view asset) {
    const std::filesystem::path direto(asset);
    if (std::filesystem::is_regular_file(direto)) return direto.string();
    auto& recursos = core::AssetManager::defaultManager();
    if (recursos.fileExists(asset)) {
        const auto caminho = recursos.resolve(asset);
        if (std::filesystem::is_regular_file(caminho) && !core::AssetManager::isZipArchive(caminho)) {
            return caminho.string();
        }
    }
    return {};
}

} // namespace

void WindowsAudio::play(std::string_view asset, AudioProperties properties) {
#ifdef _WIN32
    const auto candidate = resolveAudioAsset(asset);
    if (!candidate.empty()) {
        if (Mp3Decoder::isMp3(candidate)) {
            auto it = decodedMp3Cache_.find(candidate);
            if (it == decodedMp3Cache_.end()) {
                auto wavBuf = Mp3Decoder::decodeToWavBuffer(candidate);
                if (wavBuf && !wavBuf->empty()) {
                    it = decodedMp3Cache_.emplace(candidate, std::move(*wavBuf)).first;
                }
            }
            if (it != decodedMp3Cache_.end() && !it->second.empty()) {
                const DWORD flags = SND_MEMORY | SND_ASYNC | SND_NODEFAULT
                    | (properties.looping ? SND_LOOP : 0);
                PlaySoundA(reinterpret_cast<LPCSTR>(it->second.data()), nullptr, flags);
                return;
            }
            if (!asset.empty()) core::logWarning("Áudio não encontrado: " + std::string(asset));
        }
        const DWORD flags = SND_FILENAME | SND_ASYNC | SND_NODEFAULT
            | (properties.looping ? SND_LOOP : 0);
        PlaySoundA(candidate.c_str(), nullptr, flags);
        return;
    }

    // 2. Fallback para aliases de sons do Windows caso o arquivo não seja encontrado
    const wchar_t* alias = L"SystemAsterisk";
    if (asset.find("impact") != std::string_view::npos || asset.find("hit") != std::string_view::npos) {
        alias = L"SystemExclamation";
    } else if (asset.find("destruction") != std::string_view::npos || asset.find("death") != std::string_view::npos || asset.find("defeat") != std::string_view::npos) {
        alias = L"SystemHand";
    }

    const DWORD flags = SND_ALIAS | SND_NODEFAULT
        | (properties.looping ? SND_LOOP : 0)
        | SND_ASYNC;
    PlaySoundW(alias, nullptr, flags);
#else
    (void)asset;
    (void)properties;
#endif
}

void WindowsAudio::stop(std::string_view) {
#ifdef _WIN32
    PlaySoundW(nullptr, nullptr, 0);
#endif
}

void WindowsAudio::setMasterVolume(float volume) {
    masterVolume_ = std::clamp(volume, 0.0F, 1.0F);
#ifdef _WIN32
    if (musicPlaying_) {
        const int mciVol = static_cast<int>(masterVolume_ * 1000.0F);
        const std::string volCmd = "setaudio nimbo_bgm volume to " + std::to_string(mciVol);
        mciSendStringA(volCmd.c_str(), nullptr, 0, nullptr);
    }
#endif
}

WindowsAudio::~WindowsAudio() {
#ifdef _WIN32
    mciSendStringA("stop nimbo_bgm", nullptr, 0, nullptr);
    mciSendStringA("close nimbo_bgm", nullptr, 0, nullptr);
#endif
}

void WindowsAudio::playMusic(std::string_view asset, bool loop) {
#ifdef _WIN32
    currentMusicAsset_ = std::string(asset);
    std::string foundPath = resolveAudioAsset(asset);

    if (foundPath.empty()) {
        if (!asset.empty()) core::logWarning("Música não encontrada: " + std::string(asset));
        return;
    }
    foundPath = std::filesystem::absolute(foundPath).string();

    // Normaliza separadores de diretório no Windows
    std::replace(foundPath.begin(), foundPath.end(), '/', '\\');

    // Para e fecha instância de música anterior se houver
    mciSendStringA("stop nimbo_bgm", nullptr, 0, nullptr);
    mciSendStringA("close nimbo_bgm", nullptr, 0, nullptr);

    // Abre através do driver mpegvideo (suporta WAV, MP3 e repeat contínuo sem corte no Windows)
    std::string openCmd = "open \"" + foundPath + "\" type mpegvideo alias nimbo_bgm";
    MCIERROR err = mciSendStringA(openCmd.c_str(), nullptr, 0, nullptr);
    if (err != 0) {
        // Fallback 1: abre sem tipo explícito (detecção automática pelo arquivo)
        openCmd = "open \"" + foundPath + "\" alias nimbo_bgm";
        err = mciSendStringA(openCmd.c_str(), nullptr, 0, nullptr);
    }
    if (err != 0) {
        // Fallback 2: abre como waveaudio
        openCmd = "open \"" + foundPath + "\" type waveaudio alias nimbo_bgm";
        err = mciSendStringA(openCmd.c_str(), nullptr, 0, nullptr);
    }

    if (err == 0) {
        // Aplica o volume inicial
        const int mciVol = static_cast<int>(std::clamp(masterVolume_, 0.0F, 1.0F) * 1000.0F);
        const std::string volCmd = "setaudio nimbo_bgm volume to " + std::to_string(mciVol);
        mciSendStringA(volCmd.c_str(), nullptr, 0, nullptr);

        // Se loop for requisitado, tenta primeiro comando 'repeat'
        std::string playCmd = loop ? "play nimbo_bgm repeat" : "play nimbo_bgm from 0";
        MCIERROR playErr = mciSendStringA(playCmd.c_str(), nullptr, 0, nullptr);
        if (playErr != 0) {
            // Se repeat não for aceito pelo driver ativo, executa a partir do início
            playCmd = "play nimbo_bgm from 0";
            playErr = mciSendStringA(playCmd.c_str(), nullptr, 0, nullptr);
        }

        if (playErr == 0) {
            musicPlaying_ = true;
            return;
        }
    }

    // Fallback via PlaySoundA caso o subsistema MCI falhe por completo
    PlaySoundA(foundPath.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT | (loop ? SND_LOOP : 0));
    musicPlaying_ = true;
#else
    (void)asset;
    (void)loop;
#endif
}

void WindowsAudio::stopMusic() {
#ifdef _WIN32
    mciSendStringA("stop nimbo_bgm", nullptr, 0, nullptr);
    mciSendStringA("close nimbo_bgm", nullptr, 0, nullptr);
    musicPlaying_ = false;
#endif
}

void WindowsAudio::toggleMusic() {
    if (musicPlaying_) {
        stopMusic();
    } else {
        if (!currentMusicAsset_.empty()) {
            playMusic(currentMusicAsset_, true);
        }
    }
}

bool WindowsAudio::isMusicPlaying() const {
#ifdef _WIN32
    if (!musicPlaying_) {
        return false;
    }
    char statusBuf[128] = {0};
    if (mciSendStringA("status nimbo_bgm mode", statusBuf, sizeof(statusBuf), nullptr) == 0) {
        const std::string mode(statusBuf);
        if (mode.find("playing") != std::string::npos) {
            return true;
        }
        if (mode.find("stopped") != std::string::npos && musicPlaying_) {
            mciSendStringA("play nimbo_bgm from 0", nullptr, 0, nullptr);
            return true;
        }
    }
#endif
    return musicPlaying_;
}

std::unique_ptr<IAudio> createDefaultAudio() {
    return std::make_unique<WindowsAudio>();
}

} // namespace nimbo::audio
