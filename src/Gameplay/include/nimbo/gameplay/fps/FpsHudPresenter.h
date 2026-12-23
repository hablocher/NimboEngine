#pragma once

#include "nimbo/gameplay/fps/FpsTelemetry.h"
#include "nimbo/physics/Physics.h"
#include "nimbo/physics/RigidBodyWorld.h"
#include "nimbo/renderer/IHud.h"

#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>

namespace nimbo::gameplay::fps {

/// Parâmetros consolidados para atualização de HUD em jogos FPS.
struct FpsHudState {
    std::string modeDescription{"ANDANDO"};
    float playerElevationY{0.0F};
    float playerHealth{100.0F};
    float playerMaxHealth{100.0F};
    float playerStamina{100.0F};
    float playerMaxStamina{100.0F};
    bool playerSprinting{false};
    bool playerStaminaExhausted{false};
    float lastDamageTaken{0.0F};
    std::string lastDamageSource{};
    float totalDamageTaken{0.0F};
    std::string ammoText{"INF"};
    std::string primaryTargetStatus{"VIVO"};
    std::string activeWeaponName{"HITSCAN"};
    bool bodyFollowsView{true};
    std::string jumpStrengthName{"MEDIUM"};
    bool invertMouseX{false};
    bool invertMouseY{false};
    bool flightActive{false};
    float flightEnergyRatio{1.0F};
    bool teleportReady{true};
    float teleportCooldownRemaining{0.0F};
    physics::PhysicsMetrics physicsMetrics{};
    std::size_t visibleFragments{0};
    std::size_t visibleFragmentBudget{24};
    std::string neuralStatus{};
    std::string timeStatus{};
    std::string bossName{};
    float bossHealth{0.0F};
    float bossMaxHealth{0.0F};
    int bossPhase{1};
    std::string extraStatus{}; ///< Linha opcional de objetivo/missão fornecida pelo jogo.
};

/// Apresentador agnóstico de HUD para telemetria em tempo real.
class FpsHudPresenter {
public:
    /// Formata os dados de telemetria e atualiza o texto de status do HUD.
    static void update(renderer::IHud& hud, const FpsHudState& state);
};

} // namespace nimbo::gameplay::fps
