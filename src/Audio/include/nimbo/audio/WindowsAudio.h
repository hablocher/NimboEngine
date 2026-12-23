#pragma once

#include "nimbo/audio/Audio.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace nimbo::audio {

/// Implementação do subsistema de áudio nativo para Windows utilizando PlaySound, MCI e dr_mp3.
class WindowsAudio final : public IAudio {
public:
    ~WindowsAudio() override;

    /// Reproduz efeito de som localizando arquivos no disco (com decodificação MP3 se necessário) ou fallbacks do sistema.
    void play(std::string_view asset, AudioProperties properties) override;

    /// Interrompe a reprodução de efeitos sonoros assíncronos em andamento.
    void stop(std::string_view asset) override;

    /// Ajusta o volume global da aplicação e do canal de música de fundo.
    void setMasterVolume(float volume) override;

    /// Inicia a reprodução contínua de música de fundo via Windows Media Control Interface (MCI).
    void playMusic(std::string_view asset, bool loop = true) override;

    /// Encerra a reprodução da música de fundo e fecha o canal MCI.
    void stopMusic() override;

    /// Pausa ou retoma a música de fundo dependendo do estado atual.
    void toggleMusic() override;

    /// Retorna verdadeiro se uma trilha de fundo estiver em reprodução ativa.
    bool isMusicPlaying() const override;

private:
    float masterVolume_{1.0F};
    bool musicPlaying_{false};
    std::string currentMusicAsset_{};
    std::unordered_map<std::string, std::vector<std::uint8_t>> decodedMp3Cache_{};
};

} // namespace nimbo::audio
