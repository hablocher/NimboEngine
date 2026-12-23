#pragma once

#include "nimbo/renderer/IScene.h"

namespace nimbo::renderer {

/// Utilitário agnóstico da engine para registro de materiais e shaders padrão
/// do pipeline visual (geometria estática, vegetação modular, tochas, astros,
/// materiais físicos, armas, projéteis e traçantes).
class StandardMaterials {
public:
  /// Registra materiais padrão da engine disponíveis para qualquer jogo.
  static void registerFpsMaterials(IScene &scene) {
    // 1. Geometria arquitetônica padrão
    scene.createMaterial("NimboFloorMaterial", {0.72F, 0.70F, 0.66F, 1.0F});
    scene.createMaterial("NimboWallMaterial", {0.82F, 0.78F, 0.72F, 1.0F});
    scene.createMaterial("NimboStairMaterial", {0.85F, 0.82F, 0.76F, 1.0F});
    scene.createMaterial("NimboPlatformMaterial", {0.78F, 0.74F, 0.68F, 1.0F});
    scene.createMaterial("NimboRampMaterial", {0.92F, 0.65F, 0.32F, 1.0F});
    scene.createMaterial("NimboLadderMaterial", {0.98F, 0.88F, 0.25F, 1.0F},
                         true);

    // 2. Vegetação modular e terreno (TrenchBroom: prop_tree, prop_bush, func_grass)
    scene.createMaterial("NimboGrassMaterial", {0.28F, 0.72F, 0.28F, 1.0F});
    scene.createMaterial("NimboBarkMaterial", {0.48F, 0.34F, 0.22F, 1.0F});
    scene.createMaterial("NimboFoliageMaterial", {0.24F, 0.68F, 0.26F, 1.0F});
    scene.createMaterial("NimboCanopyMaterial", {0.20F, 0.60F, 0.22F, 1.0F});

    // 3. Tochas dinâmicas e astros celestes (TrenchBroom: light_torch, DayNightCycle)
    scene.createMaterial("NimboTorchPostMaterial", {0.42F, 0.28F, 0.16F, 1.0F});
    scene.createMaterial("NimboTorchBrazierMaterial", {0.26F, 0.22F, 0.18F, 1.0F});
    scene.createMaterial("NimboTorchFireMaterial", {1.0F, 0.48F, 0.08F, 1.0F}, true);
    scene.createMaterial("NimboTorchCoreMaterial", {1.0F, 0.95F, 0.45F, 1.0F}, true);
    scene.createMaterial("NimboTorchEmberMaterial", {1.0F, 0.72F, 0.18F, 1.0F}, true);
    scene.createMaterial("NimboSunMaterial", {1.0F, 0.90F, 0.25F, 1.0F}, true);
    scene.createMaterial("NimboMoonMaterial", {0.85F, 0.92F, 1.0F, 1.0F}, true);

    // 4. Alvos físicos, fragmentos de destruição e armas
    scene.createMaterial("NimboNpcConcreteMaterial",
                         {0.75F, 0.08F, 0.05F, 1.0F});
    scene.createMaterial("NimboNpcWoodMaterial", {0.65F, 0.3F, 0.08F, 1.0F});
    scene.createMaterial("NimboNpcMetalMaterial", {0.55F, 0.6F, 0.68F, 1.0F});
    scene.createMaterial("NimboNpcGlassMaterial", {0.08F, 0.8F, 0.95F, 1.0F},
                         true);
    scene.createMaterial("NimboNpcDefeatedMaterial",
                         {0.35F, 0.35F, 0.38F, 1.0F});

    scene.createMaterial("NimboProjectileMaterial", {1.0F, 0.75F, 0.08F, 1.0F},
                         true);
    scene.createMaterial("NimboShotFlashMaterial", {1.0F, 0.65F, 0.02F, 1.0F},
                         true);
    scene.createMaterial("NimboHitscanTracerMaterial", {0.1F, 0.8F, 1.0F, 1.0F},
                         true);
    scene.createMaterial("NimboTeleportTracerMaterial",
                         {0.7F, 0.2F, 1.0F, 1.0F}, true);

    scene.createMaterial("NimboConcreteDebrisMaterial",
                         {0.45F, 0.05F, 0.03F, 1.0F}, true);
    scene.createMaterial("NimboWoodDebrisMaterial", {0.55F, 0.2F, 0.03F, 1.0F},
                         true);
    scene.createMaterial("NimboMetalDebrisMaterial",
                         {0.42F, 0.48F, 0.58F, 1.0F}, true);
    scene.createMaterial("NimboGlassDebrisMaterial", {0.05F, 0.9F, 1.0F, 1.0F},
                         true);

    scene.createMaterial("NimboConcreteImpactMaterial",
                         {1.0F, 0.15F, 0.05F, 1.0F}, true);
    scene.createMaterial("NimboWoodImpactMaterial", {1.0F, 0.65F, 0.05F, 1.0F},
                         true);
    scene.createMaterial("NimboMetalImpactMaterial", {0.85F, 0.9F, 1.0F, 1.0F},
                         true);
    scene.createMaterial("NimboGlassImpactMaterial", {0.4F, 1.0F, 1.0F, 1.0F},
                         true);
    scene.createMaterial("NimboImpactParticleMaterial",
                         {1.0F, 1.0F, 1.0F, 1.0F}, true);

    scene.createMaterial("NimboHitscanWeaponMaterial",
                         {0.02F, 0.15F, 1.0F, 1.0F}, true);
    scene.createMaterial("NimboProjectileWeaponMaterial",
                         {0.02F, 1.0F, 0.08F, 1.0F}, true);
    scene.createMaterial("NimboDamageBorderMaterial",
                         {1.0F, 0.08F, 0.08F, 1.0F}, true);
    scene.createMaterial("NimboStaminaBarBgMaterial",
                         {0.10F, 0.12F, 0.16F, 1.0F}, true);
    scene.createMaterial("NimboStaminaBarFillMaterial",
                         {0.12F, 0.92F, 0.38F, 1.0F}, true);
    scene.createMaterial("NimboStaminaBarWarnMaterial",
                         {1.00F, 0.78F, 0.12F, 1.0F}, true);
    scene.createMaterial("NimboStaminaBarExhaustedMaterial",
                         {0.95F, 0.18F, 0.14F, 1.0F}, true);
  }
};

} // namespace nimbo::renderer
