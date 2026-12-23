#pragma once

#include "nimbo/physics/Physics.h"

#include <cmath>
#include <cstddef>
#include <deque>
#include <ostream>
#include <string>
#include <vector>

namespace nimbo::ai::neural {

/**
 * @brief Amostra instantânea de telemetria do jogador coletada no frame rate de simulação ou a taxas periódicas (ex: 10 Hz).
 */
struct PlayerTelemetrySample {
    physics::Vector3 position{};
    physics::Vector3 velocity{};
    physics::Vector3 forward{0.0F, 0.0F, 1.0F};
    float yaw{0.0F};
    float pitch{0.0F};
    float healthRatio{1.0F};
    float ammoRatio{1.0F};
    bool grounded{true};
    bool isFiring{false};
    bool isFlying{false};
    bool crouching{false};
    float timeSinceLastShot{999.0F};
    float timeInAir{0.0F};
    float timestamp{0.0F};
};

/**
 * @brief Tipos de eventos de combate discretos registrados para feedback e recompensa de RL.
 */
enum class CombatEventKind {
    PlayerFiredHitscan,
    PlayerFiredProjectile,
    PlayerJumped,
    PlayerTeleported,
    PlayerDamagedBot,
    BotDamagedPlayer,
    BotDodgedPlayerAttack,
    BotBlockedPlayerAttack,
    BotDefeated
};

/**
 * @brief Registro discreto de evento com carimbo de tempo.
 */
struct CombatEvent {
    CombatEventKind kind{CombatEventKind::PlayerFiredHitscan};
    float timestamp{0.0F};
    float damage{0.0F};
    physics::Vector3 position{};
    physics::Vector3 direction{};
    std::string sourceOrTargetName{};
};

/**
 * @brief Gravador circular de histórico de telemetria do jogador e eventos de combate.
 */
class PlayerTelemetryRecorder {
public:
    explicit PlayerTelemetryRecorder(std::size_t maxSamples = 64, std::size_t maxEvents = 128)
        : maxSamples_(maxSamples > 0 ? maxSamples : 64),
          maxEvents_(maxEvents > 0 ? maxEvents : 128) {}

    /**
     * @brief Adiciona uma nova amostra ao histórico circular.
     */
    void recordSample(const PlayerTelemetrySample& sample) {
        if (samples_.size() >= maxSamples_) {
            samples_.pop_front();
        }
        samples_.push_back(sample);
    }

    /**
     * @brief Adiciona um evento discreto ao histórico.
     */
    void recordEvent(const CombatEvent& event) {
        if (events_.size() >= maxEvents_) {
            events_.pop_front();
        }
        events_.push_back(event);
    }

    [[nodiscard]] bool hasSamples() const noexcept {
        return !samples_.empty();
    }

    [[nodiscard]] const PlayerTelemetrySample& latestSample() const {
        return samples_.back();
    }

    [[nodiscard]] const std::deque<PlayerTelemetrySample>& samples() const noexcept {
        return samples_;
    }

    [[nodiscard]] const std::deque<CombatEvent>& events() const noexcept {
        return events_;
    }

    void clear() noexcept {
        samples_.clear();
        events_.clear();
    }

    /**
     * @brief Exporta as amostras gravadas em formato CSV compatível com Pandas/NumPy.
     */
    void exportCsv(std::ostream& out) const {
        out << "timestamp,px,py,pz,vx,vy,vz,fx,fy,fz,yaw,pitch,health,ammo,grounded,firing,flying,crouching,since_shot,air_time\n";
        for (const auto& s : samples_) {
            out << s.timestamp << ","
                << s.position.x << "," << s.position.y << "," << s.position.z << ","
                << s.velocity.x << "," << s.velocity.y << "," << s.velocity.z << ","
                << s.forward.x << "," << s.forward.y << "," << s.forward.z << ","
                << s.yaw << "," << s.pitch << ","
                << s.healthRatio << "," << s.ammoRatio << ","
                << (s.grounded ? 1 : 0) << "," << (s.isFiring ? 1 : 0) << ","
                << (s.isFlying ? 1 : 0) << "," << (s.crouching ? 1 : 0) << ","
                << s.timeSinceLastShot << "," << s.timeInAir << "\n";
        }
    }

private:
    std::size_t maxSamples_{64};
    std::size_t maxEvents_{128};
    std::deque<PlayerTelemetrySample> samples_{};
    std::deque<CombatEvent> events_{};
};

} // namespace nimbo::ai::neural
