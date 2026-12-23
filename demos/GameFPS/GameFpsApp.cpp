#include "GameFpsApp.h"

#include "nimbo/core/Logger.h"
#include "nimbo/gameplay/Destruction.h"
#include "nimbo/renderer/RendererTypes.h"
#include "nimbo/world/MapBuilder.h"
#include "nimbo/world/MapDefinition.h"

#include <cmath>
#include <string>
#include <string_view>

namespace nimbo::gamefps {
namespace {

constexpr std::string_view kHelpText =
    "CONTROLES (TECLADO / MOUSE / GAMEPAD XBOX & PS)\n"
    "W A S D / Alavanca Esq / D-Pad  Mover / Subir degraus e rampa\n"
    "W / S / Alavanca Esq  Subir / Descer na escada vertical\n"
    "Espaco / A (Cross)  Pular / Sair da escada / Subir (voo)\n"
    "C / B (Circle)  Descer (voo)\n"
    "J / L3  Alternar intensidade do salto\n"
    "F / Y (Triangle)  Ligar/desligar voo\n"
    "E / X (Square)  Teletransportar\n"
    "Mouse esquerdo / RT (R2) / RB (R1)  Disparar arma ativa\n"
    "Mouse / Alavanca Dir  Mirar e orientar visao\n"
    "1 / 2 / LB / RB  Selecionar arma\n"
    "P / Start (Options)  Pausar    R / Guide  Reiniciar\n"
    "T / R3  Corpo FOLLOW/FREE\n"
    "X  Inverter eixo X    Y  Inverter eixo Y\n"
    "M  Capturar/liberar mouse    F1 / Back (Share)  Ajuda\n"
    "Alt+Z  Mostrar/esconder HUD\n"
    "F8  Ligar/Desligar Joystick\n"
    "F5  Salvar    F6  Carregar\n"
    "Esc  Sair";

/// Monta a configuração da arena de treinamento sem regras folclóricas.
gameplay::fps::FpsAppEnvironmentConfig createGameFpsConfig() {
    gameplay::fps::FpsAppEnvironmentConfig config;
    config.helpText = std::string(kHelpText);
    config.mapAssetPath = "assets://maps/training_arena.map";
    config.saveDirectory = "saves";
    config.saveSlot = "default";
    config.saveTag = "game-fps";
    config.backgroundColor = renderer::Color{0.08F, 0.16F, 0.32F, 1.0F};
    config.ambientLightColor = renderer::Color{0.35F, 0.35F, 0.35F, 1.0F};
    config.directionalLightDir = physics::Vector3{-0.3F, -1.0F, -0.2F};
    config.masterVolume = 0.8F;
    config.defaultFragmentBudget = 24;
    config.targetConfigs = {
        gameplay::fps::FpsTargetConfig{"TrainingNpc0", "NimboNpcConcreteMaterial", "NimboNpcDefeatedMaterial", {0.75F, 0.08F, 0.05F, 1.0F}, {1.5F, 2.0F, 1.5F}, 0.75F, 2.0F, gameplay::MaterialKind::Concrete},
        gameplay::fps::FpsTargetConfig{"TrainingNpc1", "NimboNpcWoodMaterial", "NimboNpcDefeatedMaterial", {0.65F, 0.3F, 0.08F, 1.0F}, {1.3F, 1.8F, 1.3F}, 0.65F, 1.8F, gameplay::MaterialKind::Wood},
        gameplay::fps::FpsTargetConfig{"TrainingNpc2", "NimboNpcMetalMaterial", "NimboNpcDefeatedMaterial", {0.55F, 0.6F, 0.68F, 1.0F}, {1.6F, 1.6F, 1.6F}, 0.80F, 1.6F, gameplay::MaterialKind::Metal},
        gameplay::fps::FpsTargetConfig{"TrainingNpc3", "NimboNpcGlassMaterial", "NimboNpcDefeatedMaterial", {0.08F, 0.8F, 0.95F, 1.0F}, {1.1F, 2.2F, 1.1F}, 0.55F, 2.2F, gameplay::MaterialKind::Glass}
    };
    return config;
}

} // namespace

/// Injeta a configuração da demo no ciclo de vida agnóstico da engine.
GameFpsApp::GameFpsApp()
    : gameplay::fps::FpsAppBase(createGameFpsConfig(), gameplay::fps::FpsGame()) {}

} // namespace nimbo::gamefps
