#pragma once

#include "nimbo/physics/Physics.h"
#include "nimbo/renderer/RendererTypes.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace nimbo::gameplay {

/// Fases do dia suportadas pelo sistema de iluminação de ambiente.
enum class DayPhase {
    Dawn,    ///< Madrugada (00:00 - 06:00)
    Morning, ///< Manhã (06:00 - 12:00)
    Day,     ///< Dia / Tarde (12:00 - 18:00)
    Night    ///< Noite (18:00 - 24:00)
};

/// Converte a fase do dia para uma string descritiva legível.
inline std::string_view dayPhaseToString(DayPhase phase) {
    switch (phase) {
        case DayPhase::Dawn: return "MADRUGADA";
        case DayPhase::Morning: return "MANHA";
        case DayPhase::Day: return "DIA";
        case DayPhase::Night: return "NOITE";
    }
    return "DESCONHECIDO";
}

/// Estado calculado e interpolado de iluminação de ambiente para o frame atual.
struct EnvironmentLightingState {
    float hour{12.0F};                             ///< Hora virtual no jogo (0.0F a 24.0F)
    DayPhase phase{DayPhase::Day};                 ///< Fase atual do dia
    float phaseProgress{0.0F};                     ///< Progresso normalizado [0.0, 1.0] dentro da fase atual
    renderer::Color ambientLight{0.35F, 0.35F, 0.35F, 1.0F};     ///< Cor da luz ambiente global
    renderer::Color sunColor{1.0F, 1.0F, 0.95F, 1.0F};           ///< Cor da luz direcional principal (Sol/Lua)
    physics::Vector3 sunDirection{-0.3F, -1.0F, -0.4F};           ///< Direção da luz no espaço do mundo
    renderer::Color skyColor{0.20F, 0.45F, 0.75F, 1.0F};         ///< Cor predominante do céu / horizonte
    renderer::Color fogColor{0.20F, 0.35F, 0.50F, 1.0F};         ///< Cor da névoa de profundidade
    float fogDensity{0.001F};                      ///< Densidade da névoa exponencial
    std::string skyMaterialName{};                 ///< Nome do material de céu/sky dome ativo
    physics::Vector3 sunPosition{0.0F, 85.0F, 0.0F};     ///< Posição 3D orbital do Sol no espaço do mundo
    physics::Vector3 moonPosition{0.0F, -85.0F, 0.0F};   ///< Posição 3D orbital da Lua no espaço do mundo
    float sunVisibility{1.0F};                            ///< Fator de visibilidade e escala do Sol [0.0, 1.0]
    float moonVisibility{0.0F};                           ///< Fator de visibilidade e escala da Lua [0.0, 1.0]
    bool isMoonDominant{false};                           ///< True se o corpo dominante para luz e sombras for a Lua
};

/// Ponto de controle (keyframe) para interpolação da iluminação ao longo do dia.
struct DayNightKeyframe {
    float hour{12.0F};
    DayPhase phase{DayPhase::Day};
    renderer::Color ambientLight{0.3F, 0.3F, 0.3F, 1.0F};
    renderer::Color sunColor{1.0F, 1.0F, 1.0F, 1.0F};
    physics::Vector3 sunDirection{-0.4F, -1.0F, -0.3F};
    renderer::Color skyColor{0.2F, 0.4F, 0.7F, 1.0F};
    renderer::Color fogColor{0.2F, 0.3F, 0.4F, 1.0F};
    float fogDensity{0.001F};
    std::string skyMaterialName{};
};

/// Configuração do ciclo de dia e noite na engine.
struct DayNightConfig {
    bool enabled{true};                           ///< Se o ciclo de tempo e iluminação dinâmica está ativado
    float initialHour{8.0F};                      ///< Hora inicial ao iniciar o jogo (padrão: 08:00 manhã)
    float dayDurationSeconds{120.0F};             ///< Duração de um ciclo completo de 24h em segundos reais
    float timeScale{1.0F};                        ///< Fator de velocidade (1.0 = normal, 5.0 = 5x mais rápido)
    std::vector<DayNightKeyframe> keyframes{};    ///< Keyframes customizados (se vazio, usa preset balanceado)
};

/// Sistema de ciclo de dia e noite agnóstico da engine.
/// Gerencia a passagem do tempo, cálculo de órbitas celestes e interpolação de iluminação.
class DayNightCycle {
public:
    explicit DayNightCycle(DayNightConfig config = {})
        : config_(std::move(config)),
          hour_(std::clamp(config_.initialHour, 0.0F, 24.0F)),
          timeScale_(config_.timeScale) {
        if (config_.keyframes.empty()) {
            setupDefaultKeyframes();
        } else {
            keyframes_ = config_.keyframes;
            std::sort(keyframes_.begin(), keyframes_.end(), [](const auto& a, const auto& b) {
                return a.hour < b.hour;
            });
        }
        recalculateState(0.0F);
    }

    /// Atualiza o avanço do tempo baseado no delta time em segundos reais.
    void update(float dt) {
        if (!config_.enabled || paused_ || timeScale_ <= 0.0F) {
            recalculateState(0.0F);
            return;
        }

        const float duration = std::max(0.1F, config_.dayDurationSeconds);
        const float hoursPerSecond = (24.0F / duration) * timeScale_;
        hour_ += dt * hoursPerSecond;

        while (hour_ >= 24.0F) {
            hour_ -= 24.0F;
        }
        while (hour_ < 0.0F) {
            hour_ += 24.0F;
        }

        recalculateState(dt);
    }

    /// Define diretamente a hora virtual do dia (0.0F a 24.0F).
    void setHour(float hour) {
        hour_ = std::fmod(hour, 24.0F);
        if (hour_ < 0.0F) hour_ += 24.0F;
        recalculateState(0.0F);
    }

    /// Avança ou retrocede a hora do dia por um determinado valor.
    void advanceHours(float deltaHours) {
        setHour(hour_ + deltaHours);
    }

    /// Retorna a hora atual do dia (0.0F a 24.0F).
    [[nodiscard]] float hour() const noexcept {
        return hour_;
    }

    /// Retorna a fase atual do dia.
    [[nodiscard]] DayPhase currentPhase() const noexcept {
        return currentState_.phase;
    }

    /// Retorna o progresso [0.0, 1.0] dentro da fase atual.
    [[nodiscard]] float phaseProgress() const noexcept {
        return currentState_.phaseProgress;
    }

    /// Define a escala de velocidade do tempo.
    void setTimeScale(float scale) noexcept {
        timeScale_ = std::max(0.0F, scale);
    }

    /// Retorna a escala de velocidade atual do tempo.
    [[nodiscard]] float timeScale() const noexcept {
        return timeScale_;
    }

    /// Alterna sequencialmente entre velocidades comuns (1x -> 2x -> 5x -> 20x -> 60x -> 1x).
    void cycleTimeScale() {
        if (paused_) {
            paused_ = false;
            timeScale_ = 1.0F;
        } else if (timeScale_ < 60.0F) {
            adjustTimeScale(1);
        } else {
            timeScale_ = 1.0F;
        }
    }

    /// Ajusta a velocidade em passos discretos; valores negativos reduzem e positivos aumentam.
    void adjustTimeScale(int direction) noexcept {
        if (direction == 0) return;
        constexpr float escalas[] = {0.25F, 0.5F, 1.0F, 2.0F, 5.0F, 20.0F, 60.0F};
        paused_ = false;
        if (direction < 0) {
            for (int i = static_cast<int>(std::size(escalas)) - 1; i >= 0; --i) {
                if (escalas[i] < timeScale_ - 0.001F) {
                    timeScale_ = escalas[i];
                    return;
                }
            }
            timeScale_ = escalas[0];
        } else {
            for (const float escala : escalas) {
                if (escala > timeScale_ + 0.001F) {
                    timeScale_ = escala;
                    return;
                }
            }
            timeScale_ = escalas[std::size(escalas) - 1];
        }
    }

    /// Define a duração total de 24h em segundos de tempo real.
    void setDayDurationSeconds(float seconds) noexcept {
        config_.dayDurationSeconds = std::max(0.1F, seconds);
    }

    /// Retorna a duração de 24h em segundos de tempo real.
    [[nodiscard]] float dayDurationSeconds() const noexcept {
        return config_.dayDurationSeconds;
    }

    /// Pausa ou retoma o avanço do tempo.
    void setPaused(bool paused) noexcept {
        paused_ = paused;
    }

    /// Retorna se o tempo está pausado.
    [[nodiscard]] bool isPaused() const noexcept {
        return paused_;
    }

    /// Inverte o estado de pausa.
    void togglePause() noexcept {
        paused_ = !paused_;
    }

    /// Retorna o estado atual calculado da iluminação de ambiente.
    [[nodiscard]] const EnvironmentLightingState& currentState() const noexcept {
        return currentState_;
    }

    /// Formata a hora atual como relógio digital ("HH:MM").
    [[nodiscard]] std::string formatClock() const {
        const int hours = static_cast<int>(hour_) % 24;
        const int minutes = static_cast<int>((hour_ - std::floor(hour_)) * 60.0F) % 60;
        std::ostringstream ss;
        ss << std::setfill('0') << std::setw(2) << hours << ":"
           << std::setfill('0') << std::setw(2) << minutes;
        return ss.str();
    }

    /// Formata o resumo do status de tempo para telemetria no HUD ("14:35 [DIA] (1.0x)").
    [[nodiscard]] std::string formatStatus() const {
        std::ostringstream ss;
        ss << formatClock() << " [" << dayPhaseToString(currentState_.phase) << "] ";
        if (paused_) {
            ss << "(PAUSADO)";
        } else {
            ss << "(" << std::fixed << std::setprecision(1) << timeScale_ << "x)";
        }
        return ss.str();
    }

private:
    static renderer::Color lerpColor(const renderer::Color& a, const renderer::Color& b, float t) {
        return renderer::Color{
            a.r + (b.r - a.r) * t,
            a.g + (b.g - a.g) * t,
            a.b + (b.b - a.b) * t,
            a.a + (b.a - a.a) * t
        };
    }

    static physics::Vector3 lerpVector3(const physics::Vector3& a, const physics::Vector3& b, float t) {
        physics::Vector3 res{
            a.x + (b.x - a.x) * t,
            a.y + (b.y - a.y) * t,
            a.z + (b.z - a.z) * t
        };
        const float len = res.length();
        if (len > 0.0001F) {
            res = res * (1.0F / len);
        }
        return res;
    }

    void setupDefaultKeyframes() {
        keyframes_.clear();

        // 03:00 - Madrugada (luar azulado escuro, névoa noturna, ambiente frio)
        DayNightKeyframe kDawn;
        kDawn.hour = 3.0F;
        kDawn.phase = DayPhase::Dawn;
        kDawn.ambientLight = {0.10F, 0.12F, 0.18F, 1.0F};
        kDawn.sunColor = {0.25F, 0.35F, 0.60F, 1.0F};
        kDawn.sunDirection = {0.3F, -0.85F, 0.4F};
        kDawn.skyColor = {0.03F, 0.05F, 0.12F, 1.0F};
        kDawn.fogColor = {0.04F, 0.06F, 0.15F, 1.0F};
        kDawn.fogDensity = 0.005F;
        keyframes_.push_back(kDawn);

        // 08:00 - Manhã (sol nascente dourado, névoa matinal se dissipando)
        DayNightKeyframe kMorning;
        kMorning.hour = 8.0F;
        kMorning.phase = DayPhase::Morning;
        kMorning.ambientLight = {0.32F, 0.30F, 0.28F, 1.0F};
        kMorning.sunColor = {1.00F, 0.85F, 0.60F, 1.0F};
        kMorning.sunDirection = {-0.7F, -0.65F, -0.3F};
        kMorning.skyColor = {0.35F, 0.32F, 0.45F, 1.0F};
        kMorning.fogColor = {0.30F, 0.28F, 0.32F, 1.0F};
        kMorning.fogDensity = 0.003F;
        keyframes_.push_back(kMorning);

        // 13:00 - Dia (sol a pino brilhante, luz neutra e céu aberto)
        DayNightKeyframe kDay;
        kDay.hour = 13.0F;
        kDay.phase = DayPhase::Day;
        kDay.ambientLight = {0.45F, 0.45F, 0.45F, 1.0F};
        kDay.sunColor = {1.00F, 0.98F, 0.90F, 1.0F};
        kDay.sunDirection = {-0.2F, -0.98F, -0.1F};
        kDay.skyColor = {0.25F, 0.50F, 0.80F, 1.0F};
        kDay.fogColor = {0.25F, 0.45F, 0.70F, 1.0F};
        kDay.fogDensity = 0.001F;
        keyframes_.push_back(kDay);

        // 20:00 - Noite (crepúsculo avermelhado decaindo para céu escuro)
        DayNightKeyframe kNight;
        kNight.hour = 20.0F;
        kNight.phase = DayPhase::Night;
        kNight.ambientLight = {0.15F, 0.12F, 0.18F, 1.0F};
        kNight.sunColor = {0.60F, 0.30F, 0.35F, 1.0F};
        kNight.sunDirection = {0.8F, -0.40F, 0.4F};
        kNight.skyColor = {0.08F, 0.06F, 0.14F, 1.0F};
        kNight.fogColor = {0.08F, 0.05F, 0.12F, 1.0F};
        kNight.fogDensity = 0.004F;
        keyframes_.push_back(kNight);
    }

    void recalculateState(float /*dt*/) {
        currentState_.hour = hour_;

        // 1. Determina a fase do dia com base na hora
        if (hour_ >= 0.0F && hour_ < 6.0F) {
            currentState_.phase = DayPhase::Dawn;
            currentState_.phaseProgress = hour_ / 6.0F;
        } else if (hour_ >= 6.0F && hour_ < 12.0F) {
            currentState_.phase = DayPhase::Morning;
            currentState_.phaseProgress = (hour_ - 6.0F) / 6.0F;
        } else if (hour_ >= 12.0F && hour_ < 18.0F) {
            currentState_.phase = DayPhase::Day;
            currentState_.phaseProgress = (hour_ - 12.0F) / 6.0F;
        } else {
            currentState_.phase = DayPhase::Night;
            currentState_.phaseProgress = (hour_ - 18.0F) / 6.0F;
        }

        // 2. Mecânica Orbital Celeste 3D (Sol e Lua em pontos opostos na abóbada celeste)
        constexpr float kPi = 3.14159265F;
        const float theta = ((hour_ - 6.0F) / 24.0F) * 2.0F * kPi;
        constexpr float kOrbitRadius = 85.0F;

        const float sunElev = std::sin(theta);
        const float sunEastWest = -std::cos(theta); // Leste (+) às 06h, Oeste (-) às 18h
        const float sunNorthSouth = -std::sin(theta) * 0.25F; // Inclinação orbital sazonal

        currentState_.sunPosition = physics::Vector3{
            sunEastWest * kOrbitRadius,
            sunElev * kOrbitRadius,
            sunNorthSouth * kOrbitRadius
        };

        const float moonElev = -sunElev;
        const float moonEastWest = -sunEastWest;
        const float moonNorthSouth = -sunNorthSouth;

        currentState_.moonPosition = physics::Vector3{
            moonEastWest * kOrbitRadius,
            moonElev * kOrbitRadius,
            moonNorthSouth * kOrbitRadius
        };

        // Fator de visibilidade com fade suave durante o nascer e pôr do astro
        currentState_.sunVisibility = std::clamp((sunElev + 0.08F) / 0.16F, 0.0F, 1.0F);
        currentState_.moonVisibility = std::clamp((moonElev + 0.08F) / 0.16F, 0.0F, 1.0F);
        currentState_.isMoonDominant = (sunElev <= 0.0F);

        // 3. Vetor de Direção de Luz Direcional Realista (Sombras Físicas Projetadas)
        // A luz viaja DO corpo celeste dominante PARA a origem da arena (0,0,0)
        physics::Vector3 activeCelestialPos = (currentState_.sunVisibility > 0.05F && !currentState_.isMoonDominant)
            ? currentState_.sunPosition
            : currentState_.moonPosition;

        physics::Vector3 lightDir = physics::Vector3{0.0F, 0.0F, 0.0F} - activeCelestialPos;
        // Evita sombras com comprimento infinito no horizonte forçando ângulo vertical mínimo descendente
        if (lightDir.y > -0.18F * kOrbitRadius) {
            lightDir.y = -0.18F * kOrbitRadius;
        }
        const float lLen = lightDir.length();
        if (lLen > 0.0001F) {
            lightDir = lightDir * (1.0F / lLen);
        }
        currentState_.sunDirection = lightDir;

        if (keyframes_.empty()) {
            return;
        }

        // 4. Localiza os dois keyframes que envolvem a hora atual em um ciclo circular de 24h
        const std::size_t n = keyframes_.size();
        std::size_t idxA = n - 1;
        std::size_t idxB = 0;

        for (std::size_t i = 0; i < n; ++i) {
            if (hour_ < keyframes_[i].hour) {
                idxB = i;
                idxA = (i == 0) ? (n - 1) : (i - 1);
                break;
            }
        }
        if (hour_ >= keyframes_[n - 1].hour) {
            idxA = n - 1;
            idxB = 0;
        }

        const auto& kfA = keyframes_[idxA];
        const auto& kfB = keyframes_[idxB];

        float deltaHours = kfB.hour - kfA.hour;
        if (deltaHours <= 0.0F) {
            deltaHours += 24.0F;
        }
        float progressSinceA = hour_ - kfA.hour;
        if (progressSinceA < 0.0F) {
            progressSinceA += 24.0F;
        }
        const float t = std::clamp(progressSinceA / deltaHours, 0.0F, 1.0F);

        // Curva senoidal suave (smoothstep) para evitar transições bruscas
        const float smoothT = t * t * (3.0F - 2.0F * t);

        currentState_.ambientLight = lerpColor(kfA.ambientLight, kfB.ambientLight, smoothT);
        currentState_.sunColor = lerpColor(kfA.sunColor, kfB.sunColor, smoothT);
        // Mantém a direção orbital dinâmica precisa calculada acima, ou mescla com a do keyframe
        currentState_.skyColor = lerpColor(kfA.skyColor, kfB.skyColor, smoothT);
        currentState_.fogColor = lerpColor(kfA.fogColor, kfB.fogColor, smoothT);
        currentState_.fogDensity = kfA.fogDensity + (kfB.fogDensity - kfA.fogDensity) * smoothT;

        // O material de céu assume o keyframe mais próximo ou o da fase dominante
        currentState_.skyMaterialName = (t < 0.5F) ? kfA.skyMaterialName : kfB.skyMaterialName;
        if (currentState_.skyMaterialName.empty()) {
            currentState_.skyMaterialName = (t < 0.5F) ? kfB.skyMaterialName : kfA.skyMaterialName;
        }
    }

    DayNightConfig config_;
    float hour_{8.0F};
    float timeScale_{1.0F};
    bool paused_{false};
    std::vector<DayNightKeyframe> keyframes_;
    EnvironmentLightingState currentState_;
};

} // namespace nimbo::gameplay
