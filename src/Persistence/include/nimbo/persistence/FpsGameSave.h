#pragma once

#include "nimbo/gameplay/fps/FpsGame.h"
#include "nimbo/persistence/Persistence.h"

#include <array>
#include <sstream>
#include <string>
#include <string_view>

namespace nimbo::persistence {

/// Política unificada e agnóstica de persistência de sessão para jogos FPS.
class FpsGameSave {
public:
    /// Serializa jogador, arma, alvos e travessia em envelope versionado.
    static bool save(
        const gameplay::fps::FpsGame& game,
        ISaveStore& store,
        std::string_view slot,
        std::string_view tag = "game-fps") {
        const auto snapshot = game.snapshot();
        std::ostringstream output;
        output << snapshot.player.position.x << ' ' << snapshot.player.position.y << ' '
               << snapshot.player.position.z << ' ' << snapshot.player.yaw << ' '
               << snapshot.player.pitch << ' ' << snapshot.player.bodyYaw << ' '
               << snapshot.player.verticalVelocity << ' ' << snapshot.player.health << ' '
               << snapshot.player.ammo << ' ' << (snapshot.player.grounded ? 1 : 0) << ' '
               << (snapshot.player.bodyFollowsView ? 1 : 0) << ' '
               << static_cast<int>(snapshot.player.jumpStrength) << '\n';
        output << static_cast<int>(snapshot.weapon) << ' ' << (snapshot.paused ? 1 : 0) << '\n';
        for (const auto& target : snapshot.targets) {
            output << target.health << ' ' << static_cast<int>(target.state) << ' '
                   << target.fragmentsCreated << ' ' << target.debrisTimeRemaining << ' '
                   << target.debrisElapsedSeconds << '\n';
        }
        output << (snapshot.traversal.flightActive ? 1 : 0) << ' '
               << snapshot.traversal.flightEnergy << ' '
               << snapshot.traversal.teleportCooldown << '\n';
        return SaveRestore::save(store, slot, std::string(tag), kEnvelopeVersion, output.str());
    }

    /// Restaura versões compatíveis e rejeita formatos ou valores inválidos.
    static bool load(
        gameplay::fps::FpsGame& game,
        const ISaveStore& store,
        std::string_view slot,
        std::string_view tag = "game-fps") {
        std::string data;
        if (!store.load(slot, data)) {
            return false;
        }

        bool hasTraversal = false;
        SaveRecord record;
        if (data.starts_with("NIMBO_SAVE")) {
            if (!SaveRestore::decode(data, std::string(tag), record)
                && !SaveRestore::decode(data, "game-fps", record)) {
                return false;
            }
            if (record.version != 4 && record.version != kEnvelopeVersion) {
                return false;
            }
            hasTraversal = record.version == kEnvelopeVersion;
            data = "NIMBO_FPS_SAVE 3\n" + record.payload;
        }
        std::istringstream input(data);
        std::string header;
        int version = 0;
        if (!(input >> header >> version) || header != "NIMBO_FPS_SAVE"
            || (version != 1 && version != 2 && version != 3)) {
            return false;
        }

        gameplay::fps::FpsGameSnapshot snapshot;
        snapshot.traversal.flightEnergy = gameplay::fps::demoFlightProfile().maximumEnergySeconds;
        int grounded = 0;
        int bodyFollowsView = 1;
        int jumpStrength = static_cast<int>(gameplay::JumpStrength::Medium);
        if (!(input >> snapshot.player.position.x >> snapshot.player.position.y
              >> snapshot.player.position.z >> snapshot.player.yaw)) {
            return false;
        }
        if (version >= 2
            && !(input >> snapshot.player.pitch >> snapshot.player.bodyYaw)) {
            return false;
        }
        if (!(input
              >> snapshot.player.verticalVelocity >> snapshot.player.health
              >> snapshot.player.ammo >> grounded)
            || (version >= 2 && !(input >> bodyFollowsView))) {
            return false;
        }
        if (version == 1) {
            snapshot.player.bodyYaw = snapshot.player.yaw;
            snapshot.player.bodyFollowsView = true;
        }
        if (version >= 3 && !(input >> jumpStrength)) {
            return false;
        }
        if ((grounded != 0 && grounded != 1)
            || (bodyFollowsView != 0 && bodyFollowsView != 1)
            || jumpStrength < static_cast<int>(gameplay::JumpStrength::Weak)
            || jumpStrength > static_cast<int>(gameplay::JumpStrength::Strong)) {
            return false;
        }
        snapshot.player.grounded = grounded != 0;
        snapshot.player.bodyFollowsView = bodyFollowsView != 0;
        snapshot.player.jumpStrength = static_cast<gameplay::JumpStrength>(jumpStrength);

        int weapon = 0;
        int paused = 0;
        if (!(input >> weapon >> paused) || weapon < 0 || weapon > 1
            || (paused != 0 && paused != 1)) {
            return false;
        }
        snapshot.weapon = static_cast<gameplay::fps::WeaponKind>(weapon);
        snapshot.paused = paused != 0;

        for (auto& target : snapshot.targets) {
            int state = 0;
            if (!(input >> target.health >> state >> target.fragmentsCreated
                  >> target.debrisTimeRemaining >> target.debrisElapsedSeconds)
                || state < 0 || state > static_cast<int>(gameplay::DestructionState::Debris)) {
                return false;
            }
            target.state = static_cast<gameplay::DestructionState>(state);
        }
        if (hasTraversal) {
            int flightActive = 0;
            if (!(input >> flightActive >> snapshot.traversal.flightEnergy
                      >> snapshot.traversal.teleportCooldown)
                || (flightActive != 0 && flightActive != 1)) {
                return false;
            }
            snapshot.traversal.flightActive = flightActive != 0;
        }
        return game.restore(snapshot);
    }

private:
    static constexpr int kEnvelopeVersion = 5;
};

} // namespace nimbo::persistence

namespace nimbo::gameplay::fps {
using FpsGameSave = persistence::FpsGameSave;
} // namespace nimbo::gameplay::fps
