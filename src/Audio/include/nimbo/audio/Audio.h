#pragma once

#include <memory>
#include <string_view>

namespace nimbo::audio {

/// Propriedades de reprodução de um efeito sonoro ou trilha de áudio.
struct AudioProperties {
    float volume{1.0F};   ///< Volume relativo de reprodução [0.0f a 1.0f].
    bool looping{false};  ///< Se verdadeiro, repete a reprodução em laço contínuo.
};

/// Contrato agnóstico para o subsistema de áudio da engine Nimbo.
class IAudio {
public:
    virtual ~IAudio() = default;

    /// Reproduz um efeito sonoro (WAV ou MP3) de forma assíncrona com as propriedades fornecidas.
    virtual void play(std::string_view asset, AudioProperties properties) = 0;

    /// Interrompe a reprodução de um recurso de áudio ou efeito sonoro em execução.
    virtual void stop(std::string_view asset) = 0;

    /// Ajusta o volume mestre global de todos os sons e músicas da engine [0.0f a 1.0f].
    virtual void setMasterVolume(float volume) = 0;

    /// Inicia a reprodução contínua da música de fundo (BGM) especificada.
    virtual void playMusic(std::string_view asset, bool loop = true) = 0;

    /// Interrompe a reprodução da música de fundo atual.
    virtual void stopMusic() = 0;

    /// Alterna o estado de reprodução da música de fundo (pausar / retomar).
    virtual void toggleMusic() = 0;

    /// Consulta se a música de fundo está atualmente em reprodução.
    virtual bool isMusicPlaying() const = 0;
};

std::unique_ptr<IAudio> createDefaultAudio();

} // namespace nimbo::audio
