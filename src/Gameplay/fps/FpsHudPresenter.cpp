/** @file
 * @brief Apresentação de telemetria no HUD sem acoplar a simulação ao backend gráfico. */
#include "nimbo/gameplay/fps/FpsHudPresenter.h"

namespace nimbo::gameplay::fps {

void FpsHudPresenter::update(renderer::IHud& hud, const FpsHudState& state) {
    const int flightPercent = static_cast<int>(std::round(state.flightEnergyRatio * 100.0F));
    const std::string flightStr = state.flightActive
        ? ("VOANDO (" + std::to_string(flightPercent) + "%)")
        : ("DESLIGADO (" + std::to_string(flightPercent) + "%)");

    std::ostringstream teleSs;
    if (state.teleportReady) {
        teleSs << "PRONTO";
    } else {
        teleSs << std::fixed << std::setprecision(1) << state.teleportCooldownRemaining << "s";
    }

    const FpsTelemetryData teleData{
        state.modeDescription,
        state.playerElevationY,
        state.playerHealth,
        state.playerMaxHealth,
        state.playerStamina,
        state.playerMaxStamina,
        state.playerSprinting,
        state.playerStaminaExhausted,
        state.lastDamageTaken,
        state.lastDamageSource,
        state.totalDamageTaken,
        state.ammoText,
        state.primaryTargetStatus,
        state.activeWeaponName,
        state.bodyFollowsView,
        state.jumpStrengthName,
        state.invertMouseX,
        state.invertMouseY,
        flightStr,
        teleSs.str(),
        state.physicsMetrics.dynamicBodies,
        state.physicsMetrics.activeBodies,
        state.visibleFragments,
        state.visibleFragmentBudget,
        state.neuralStatus,
        state.timeStatus,
        state.bossName,
        state.bossHealth,
        state.bossMaxHealth,
        state.bossPhase
    };

    std::string statusText = FpsTelemetry::format(teleData);
    if (!state.extraStatus.empty()) {
        statusText += "\n" + state.extraStatus;
    }
    hud.setStatusText(statusText);
    hud.setStaminaIndicator(
        state.playerStamina,
        state.playerMaxStamina,
        state.playerSprinting,
        state.playerStaminaExhausted);
}

} // namespace nimbo::gameplay::fps
