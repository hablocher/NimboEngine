#pragma once

#include "nimbo/physics/Physics.h"

#include <cstddef>
#include <iomanip>
#include <sstream>
#include <string>
#include <string_view>

namespace nimbo::gameplay::fps {

/// Dados de telemetria e estado para apresentação no HUD de um jogo FPS.
struct FpsTelemetryData {
    std::string_view mode{"WALK"};
    float altitude{0.0F};
    float health{100.0F};
    float maxHealth{100.0F};
    float stamina{100.0F};
    float maxStamina{100.0F};
    bool sprinting{false};
    bool staminaExhausted{false};
    float lastDamage{0.0F};
    std::string_view lastDamageSource{};
    float totalDamageTaken{0.0F};
    std::string_view ammo{"INF"};
    std::string_view primaryTargetStatus{"ALIVE"};
    std::string_view weaponName{"HITSCAN (blue)"};
    bool bodyFollowsView{true};
    std::string_view jumpStrength{"Medium"};
    bool mouseXInverted{false};
    bool mouseYInverted{false};
    std::string_view flightStatus{"OFF (100%)"};
    std::string_view teleportStatus{"READY"};
    std::size_t dynamicBodies{0};
    std::size_t activeBodies{0};
    std::size_t visibleDebris{0};
    std::size_t debrisBudget{24};
    std::string_view neuralStatus{};
    std::string_view timeStatus{};
    std::string_view bossName{};
    float bossHealth{0.0F};
    float bossMaxHealth{0.0F};
    int bossPhase{1};
};

/// Formatador utilitário agnóstico de HUD/Debug Overlay para FPS.
class FpsTelemetry {
public:
    /// Formata saúde, estamina, arma, física e chefe em texto legível para HUD/debug.
    static std::string format(const FpsTelemetryData& data) {
        std::ostringstream ss;
        const int hp = std::max(0, static_cast<int>(data.health));
        const int maxHp = static_cast<int>(data.maxHealth > 0.0F ? data.maxHealth : 100.0F);
        const int filled = (maxHp > 0) ? std::clamp((hp * 20 + (maxHp / 2)) / maxHp, 0, 20) : 0;
        std::string healthBar = "[";
        for (int i = 0; i < filled; ++i) healthBar += "#";
        for (int i = filled; i < 20; ++i) healthBar += ".";
        healthBar += "]";

        std::string healthStatus = "SAUDAVEL";
        if (hp <= 0) healthStatus = "DERROTADO";
        else if (hp <= 30) healthStatus = "PERIGO CRITICO!";
        else if (hp < 80) healthStatus = "FERIDO";

        ss << "+========================================================================+\n";
        if (!data.timeStatus.empty()) {
            ss << "| TEMPO AMBIENTE: " << data.timeStatus << "\n"
               << "+------------------------------------------------------------------------+\n";
        }
        if (!data.bossName.empty() && data.bossHealth > 0.0F) {
            const int bossHp = static_cast<int>(data.bossHealth);
            const int bossMax = static_cast<int>(data.bossMaxHealth > 0.0F ? data.bossMaxHealth : 500.0F);
            const int bossFilled = std::clamp((bossHp * 24 + (bossMax / 2)) / bossMax, 0, 24);
            std::string bossBar = "[";
            for (int i = 0; i < bossFilled; ++i) bossBar += "=";
            for (int i = bossFilled; i < 24; ++i) bossBar += ".";
            bossBar += "]";
            ss << "| CHEFE: " << data.bossName << " (FASE " << data.bossPhase << ") " << bossBar << " " << bossHp << "/" << bossMax << " HP\n"
               << "+------------------------------------------------------------------------+\n";
        }
        ss << "| [NIMBO ENGINE RETRO-FPS]  Mode: " << data.mode << " | Alt(Y): " << std::fixed << std::setprecision(2) << data.altitude << "m\n"
           << "+------------------------------------------------------------------------+\n"
           << "| HP  " << healthBar << " Health: " << hp << "/" << maxHp << " (" << healthStatus << ")";
        if (data.lastDamage > 0.0F) {
            ss << " (-" << static_cast<int>(data.lastDamage) << " DANO)";
        }
        ss << "\n";

        const int stam = std::max(0, static_cast<int>(std::round(data.stamina)));
        const int maxStam = static_cast<int>(data.maxStamina > 0.0F ? data.maxStamina : 100.0F);
        const int stamFilled = (maxStam > 0) ? std::clamp((stam * 20 + (maxStam / 2)) / maxStam, 0, 20) : 0;
        std::string staminaBar = "[";
        for (int i = 0; i < stamFilled; ++i) staminaBar += "|";
        for (int i = stamFilled; i < 20; ++i) staminaBar += ".";
        staminaBar += "]";

        std::string stamStatus = "CHEIA";
        if (data.staminaExhausted) {
            stamStatus = "EXAUSTO - RECARREGANDO";
        } else if (data.sprinting) {
            stamStatus = "CORRENDO [SHIFT]";
        } else if (stam < maxStam) {
            stamStatus = "RECARREGANDO";
        }

        ss << "| STM " << staminaBar << " Stamina: " << stam << "/" << maxStam << " (" << stamStatus << ")\n"
           << "| ARMA: [" << data.weaponName << "]  MUNICAO: [" << data.ammo << "]\n";
        if (data.totalDamageTaken > 0.0F && !data.lastDamageSource.empty()) {
            ss << "| Dano Recente: -" << static_cast<int>(data.lastDamage) << " HP (" << data.lastDamageSource << ")"
               << "  Total Sofrido: " << static_cast<int>(data.totalDamageTaken) << " HP\n";
        }
        ss << "+------------------------------------------------------------------------+\n"
           << "| ALVO: " << data.primaryTargetStatus
           << " | CORPO: " << (data.bodyFollowsView ? "SEGUIR" : "LIVRE")
           << " | SALTO: " << data.jumpStrength << "\n"
           << "| VOO: " << data.flightStatus << " | TELEPORTE: " << data.teleportStatus << "\n"
           << "| MOUSE: X " << (data.mouseXInverted ? "INV" : "NORM")
           << " / Y " << (data.mouseYInverted ? "INV" : "NORM")
           << " | FISICA: " << data.dynamicBodies << "/" << data.activeBodies
           << " | DEBRIS: " << data.visibleDebris << "/" << data.debrisBudget << "\n";
        if (!data.neuralStatus.empty()) {
            ss << "+------------------------------------------------------------------------+\n"
               << "| " << data.neuralStatus << "\n";
        }
        ss << "+========================================================================+";
        return ss.str();
    }
};

} // namespace nimbo::gameplay::fps
