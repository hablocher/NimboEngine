#pragma once

#include "nimbo/physics/Physics.h"
#include "nimbo/renderer/ISceneNode.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace nimbo::gameplay {

/// Representa uma instância ativa de feixe traçante 3D (laser, bala traçante, efeito balístico).
struct ActiveTracer {
    std::size_t id{0};
    physics::Vector3 start{};
    physics::Vector3 end{};
    float totalLifetime{0.15F};
    float remainingLifetime{0.15F};
    float initialWidth{0.05F};

    /// Proporção normalizada de vida restante (1.0 = recém-disparado, 0.0 = expirado).
    float lifeRatio() const noexcept {
        if (totalLifetime <= 0.0001F) return 0.0F;
        return std::clamp(remainingLifetime / totalLifetime, 0.0F, 1.0F);
    }

    /// Comprimento total euclidiano do traçante.
    float length() const noexcept {
        const float dx = end.x - start.x;
        const float dy = end.y - start.y;
        const float dz = end.z - start.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    /// Ponto médio (centro geométrico) do traçante.
    physics::Vector3 center() const noexcept {
        return {
            (start.x + end.x) * 0.5F,
            (start.y + end.y) * 0.5F,
            (start.z + end.z) * 0.5F
        };
    }

    /// Vetor diretor normalizado da trajetória.
    physics::Vector3 direction() const noexcept {
        const float len = length();
        if (len <= 0.0001F) return {0.0F, 0.0F, 1.0F};
        return {
            (end.x - start.x) / len,
            (end.y - start.y) / len,
            (end.z - start.z) / len
        };
    }
};

/// Gerenciador agnóstico de feixes visuais balísticos e traçantes de tiro em primeira pessoa.
class TracerManager {
public:
    TracerManager() = default;

    /// Cria e registra um novo traçante entre dois pontos tridimensionais.
    std::size_t spawnTracer(
        const physics::Vector3& start,
        const physics::Vector3& end,
        float lifetimeSeconds = 0.15F,
        float initialWidth = 0.05F) {
        if (lifetimeSeconds <= 0.0F) {
            return 0;
        }

        const std::size_t newId = ++nextId_;
        tracers_.push_back({
            newId,
            start,
            end,
            lifetimeSeconds,
            lifetimeSeconds,
            initialWidth
        });
        return newId;
    }

    /// Atualiza os timers de vida de todos os traçantes ativos e expira os finalizados.
    void update(float dt) noexcept {
        if (dt <= 0.0F) return;

        for (auto& tracer : tracers_) {
            tracer.remainingLifetime -= dt;
        }

        tracers_.erase(
            std::remove_if(
                tracers_.begin(),
                tracers_.end(),
                [](const ActiveTracer& t) { return t.remainingLifetime <= 0.0F; }),
            tracers_.end());
    }

    /// Remove todos os traçantes imediatamente.
    void clear() noexcept {
        tracers_.clear();
    }

    /// Retorna a lista de traçantes atualmente visíveis.
    const std::vector<ActiveTracer>& activeTracers() const noexcept {
        return tracers_;
    }

    /// Quantidade de traçantes em renderização ativa.
    std::size_t count() const noexcept {
        return tracers_.size();
    }

    /// Posiciona, escala e orienta um nó de cena 3D entre dois pontos para representar visualmente o traçante.
    static void applyToNode(renderer::ISceneNode& node, const physics::Vector3& start, const physics::Vector3& end, float width) noexcept {
        const float dx = end.x - start.x;
        const float dy = end.y - start.y;
        const float dz = end.z - start.z;
        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (distance <= 0.01F) return;

        node.setPosition((start.x + end.x) * 0.5F, (start.y + end.y) * 0.5F, (start.z + end.z) * 0.5F);
        node.setScale(width, width, distance);
        node.lookAt(end);
    }

private:
    std::vector<ActiveTracer> tracers_{};
    std::size_t nextId_{0};
};

/// Controlador de efeito de nó visual com temporizador de duração e visibilidade automática.
class TimedNodeEffect {
public:
    void trigger(renderer::ISceneNode& node, float duration = 0.12F) noexcept {
        timer_ = duration;
        node.setVisible(true);
    }

    void update(float dt, renderer::ISceneNode* node) noexcept {
        if (timer_ > 0.0F) {
            timer_ = std::max(0.0F, timer_ - dt);
            if (timer_ == 0.0F && node) {
                node->setVisible(false);
            }
        }
    }

    bool active() const noexcept { return timer_ > 0.0F; }
    float timer() const noexcept { return timer_; }

private:
    float timer_{0.0F};
};

/// Controlador de nó de traçante temporizado (ex.: feixe de tiro hitscan ou teletransporte).
class TimedNodeTracer {
public:
    void trigger(
        renderer::ISceneNode& node,
        const physics::Vector3& start,
        const physics::Vector3& end,
        float duration = 0.12F,
        float width = 0.04F) noexcept {
        TracerManager::applyToNode(node, start, end, width);
        node.setVisible(true);
        timer_ = duration;
    }

    void update(float dt, renderer::ISceneNode* node) noexcept {
        if (timer_ > 0.0F) {
            timer_ = std::max(0.0F, timer_ - dt);
            if (timer_ == 0.0F && node) {
                node->setVisible(false);
            }
        }
    }

    bool active() const noexcept { return timer_ > 0.0F; }
    float timer() const noexcept { return timer_; }

private:
    float timer_{0.0F};
};

} // namespace nimbo::gameplay
