#include "nimbo/ai/AI.h"
#include "nimbo/audio/Audio.h"
#include "nimbo/core/Clock.h"
#include "nimbo/core/EventBus.h"
#include "nimbo/gameplay/Gameplay.h"
#include "nimbo/gameplay/Traversal.h"
#include "nimbo/gameplay/fps/FpsAppBase.h"
#include "nimbo/input/Input.h"
#include "nimbo/networking/Networking.h"
#include "nimbo/physics/Physics.h"
#include "nimbo/persistence/Persistence.h"
#include "nimbo/platform/Paths.h"
#include "nimbo/platform/Window.h"
#include "nimbo/renderer/IRenderer.h"
#include "nimbo/renderer/RendererFactory.h"
#include "nimbo/persistence/MemorySaveStore.h"
#include "nimbo/scripting/Scripting.h"
#include "nimbo/core/AssetManager.h"
#include "nimbo/world/World.h"
#include "nimbo/world/MapDefinition.h"

#include <iostream>
#include <type_traits>

static_assert(std::is_abstract_v<nimbo::audio::IAudio>);
static_assert(std::is_abstract_v<nimbo::physics::IPhysicsWorld>);
static_assert(std::is_abstract_v<nimbo::world::IEntityWorld>);
static_assert(std::is_abstract_v<nimbo::gameplay::IGameplaySystem>);
static_assert(std::is_abstract_v<nimbo::scripting::IScriptRuntime>);
static_assert(std::is_abstract_v<nimbo::ai::IAgent>);
static_assert(std::is_abstract_v<nimbo::ai::ITacticalBotAi>);
static_assert(std::is_abstract_v<nimbo::input::IGamepadBackend>);
static_assert(std::is_abstract_v<nimbo::renderer::IRenderer>);
static_assert(std::is_abstract_v<nimbo::renderer::ILightingSystem>);
static_assert(std::is_abstract_v<nimbo::networking::INetworkSession>);
static_assert(std::is_abstract_v<nimbo::persistence::ISaveStore>);
static_assert(std::is_abstract_v<nimbo::core::IAssetManager>);

class AudioTeste final : public nimbo::audio::IAudio {
public:
    void play(std::string_view, nimbo::audio::AudioProperties) override {}
    void stop(std::string_view) override {}
    void setMasterVolume(float) override {}
    void playMusic(std::string_view, bool) override {}
    void stopMusic() override {}
    void toggleMusic() override {}
    bool isMusicPlaying() const override { return false; }
};

class RenderizadorTeste final : public nimbo::renderer::IRenderer {
public:
    int run(nimbo::renderer::IGameApp&, nimbo::renderer::IInputListener*) override { return 42; }
};

class AplicacaoTeste final : public nimbo::gameplay::fps::FpsAppBase {
public:
    using FpsAppBase::FpsAppBase;
    using FpsAppBase::createBotAi;
};

int main() {
    nimbo::core::EventBus events;
    bool received = false;
    events.subscribe("architecture", [&](const std::string& payload) {
        received = payload == "ok";
    });
    events.publish("architecture", "ok");

    if (!received) {
        return 1;
    }

    nimbo::gameplay::JumpController jumpCtrl;
    if (jumpCtrl.strength() != nimbo::gameplay::JumpStrength::Medium) {
        return 2;
    }

    nimbo::gameplay::FlightController flightCtrl;
    if (flightCtrl.active()) {
        return 3;
    }

    nimbo::gameplay::TeleportController teleportCtrl;
    if (!teleportCtrl.ready()) {
        return 4;
    }

    nimbo::world::MapDefinition map;
    if (map.name.empty()) {
        return 5;
    }

    bool audioCriado = false, saveCriado = false, iaCriada = false;
    nimbo::gameplay::fps::FpsAppEnvironmentConfig config;
    config.audioFactory = [&] { audioCriado = true; return std::make_unique<AudioTeste>(); };
    config.saveFactory = [&](const std::string&) { saveCriado = true; return std::make_unique<nimbo::persistence::MemorySaveStore>(); };
    config.aiFactory = [&](nimbo::ai::TacticalBotConfig cfg, std::uint64_t seed) {
        iaCriada = true;
        return nimbo::ai::createDefaultTacticalBotAi(cfg, seed);
    };
    AplicacaoTeste app(config);
    if (!audioCriado || !saveCriado || !app.createBotAi({}, 1)) return 6;
    if (!iaCriada) return 7;
    nimbo::renderer::setDefaultRendererFactory([](std::string_view) { return std::make_unique<RenderizadorTeste>(); });
    auto renderizador = nimbo::renderer::createDefaultRenderer("teste");
    if (!renderizador || renderizador->run(app, nullptr) != 42) return 8;

    std::cout << "Architecture contracts compiled\n";
    return 0;
}
