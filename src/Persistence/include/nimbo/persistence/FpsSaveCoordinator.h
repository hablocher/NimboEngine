#pragma once

#include "nimbo/core/Logger.h"
#include "nimbo/gameplay/Destruction.h"
#include "nimbo/persistence/Persistence.h"
#include "nimbo/persistence/PhysicsDebrisPersistence.h"
#include "nimbo/physics/RigidBodyWorld.h"

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace nimbo::persistence {

/// Coordenador agnóstico de persistência integrada para estado de jogo FPS e física de detritos.
class FpsSaveCoordinator {
public:
    /// Salva estado lógico e, quando disponível, corpos físicos de detritos.
    template <typename GameSessionT, typename SavePolicyT, std::size_t N, std::size_t M>
    static bool saveSession(
        const GameSessionT& game,
        ISaveStore& store,
        std::string_view slot,
        physics::IRigidBodyWorld* debrisWorld,
        const std::array<std::array<physics::IRigidBodyWorld::BodyHandle, M>, N>& debrisBodies,
        const std::array<std::array<bool, M>, N>& debrisActive,
        std::string_view tag = "game-fps") {
        bool saved = false;
        if constexpr (requires { SavePolicyT::save(game, store, std::string(slot), std::string(tag)); }) {
            saved = SavePolicyT::save(game, store, std::string(slot), std::string(tag));
        } else {
            saved = SavePolicyT::save(game, store, std::string(slot));
        }
        if (!saved) {
            core::logError("Não foi possível salvar o estado lógico da sessão.");
            return false;
        }

        if (debrisWorld) {
            std::array<std::span<const physics::IRigidBodyWorld::BodyHandle>, N> bodyGroups{};
            std::array<std::span<const bool>, N> activeGroups{};
            for (std::size_t i = 0; i < N; ++i) {
                bodyGroups[i] = debrisBodies[i];
                activeGroups[i] = debrisActive[i];
            }

            if (!PhysicsDebrisPersistence::save(
                    store,
                    PhysicsDebrisPersistence::kDefaultSlot,
                    *debrisWorld,
                    bodyGroups,
                    activeGroups)) {
                core::logError("Não foi possível salvar os corpos físicos de detritos.");
                return false;
            }
        }
        core::logInfo("Sessão e física salvas com sucesso no slot: " + std::string(slot));
        return true;
    }

    /// Restaura estado lógico e reconstitui detritos somente para alvos destruídos.
    template <typename GameSessionT, typename SavePolicyT, std::size_t N, std::size_t M>
    static bool loadSession(
        GameSessionT& game,
        const ISaveStore& store,
        std::string_view slot,
        physics::IRigidBodyWorld* debrisWorld,
        std::array<std::array<physics::IRigidBodyWorld::BodyHandle, M>, N>& outDebrisBodies,
        std::array<std::array<bool, M>, N>& outDebrisActive,
        std::array<bool, N>& outDebrisInitialized,
        std::string_view tag = "game-fps") {
        bool loaded = false;
        if constexpr (requires { SavePolicyT::load(game, store, std::string(slot), std::string(tag)); }) {
            loaded = SavePolicyT::load(game, store, std::string(slot), std::string(tag));
        } else {
            loaded = SavePolicyT::load(game, store, std::string(slot));
        }
        if (!loaded) {
            core::logError("Não foi possível carregar o estado lógico da sessão.");
            return false;
        }

        for (std::size_t i = 0; i < N; ++i) {
            if (debrisWorld) {
                for (std::size_t j = 0; j < M; ++j) {
                    if (outDebrisActive[i][j]) {
                        debrisWorld->destroyBody(outDebrisBodies[i][j]);
                        outDebrisBodies[i][j] = 0;
                        outDebrisActive[i][j] = false;
                    }
                }
            }
            outDebrisInitialized[i] = false;
        }

        if (debrisWorld) {
            std::vector<std::vector<SavedDebrisBodyRecord>> records;
            if (!PhysicsDebrisPersistence::loadRecords(
                    store,
                    PhysicsDebrisPersistence::kDefaultSlot,
                    N,
                    M,
                    records)) {
                core::logError("Não foi possível carregar os registros físicos de detritos.");
                return false;
            }

            const auto& npcs = game.npcs();
            for (std::size_t i = 0; i < records.size(); ++i) {
                if (game.targetDestructionState(i) != gameplay::DestructionState::Destroyed && !records[i].empty()) {
                    core::logError("Inconsistência de integridade: registros de detritos presentes para alvo não destruído.");
                    return false;
                }
                const float restitution = gameplay::materialProfile(npcs[i].material).fragmentRestitution;
                if (!PhysicsDebrisPersistence::spawnLoadedBodies(
                        *debrisWorld,
                        records[i],
                        restitution,
                        0.65F,
                        {0.12F, 0.12F, 0.12F},
                        outDebrisBodies[i],
                        outDebrisActive[i])) {
                    core::logError("Falha ao instanciar corpos físicos de detritos reconstituídos.");
                    return false;
                }
                outDebrisInitialized[i] = game.targetDestructionState(i) == gameplay::DestructionState::Destroyed;
            }
        }

        core::logInfo("Sessão e física carregadas com sucesso a partir do slot: " + std::string(slot));
        return true;
    }
};

} // namespace nimbo::persistence

namespace nimbo::gameplay::fps {
using FpsSaveCoordinator = persistence::FpsSaveCoordinator;
} // namespace nimbo::gameplay::fps
