#pragma once

#include "nimbo/physics/Physics.h"
#include "nimbo/renderer/IParticleSystem.h"
#include "nimbo/renderer/ISceneNode.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace nimbo::gameplay {

/// Par de nó visual e sistema de partículas para efeitos de impacto balístico/destrutivo.
struct ImpactFxSlot {
    renderer::ISceneNode* node{nullptr};
    renderer::IParticleSystem* particles{nullptr};
};

/// Controlador agnóstico de efeitos visuais temporizados e partículas de impacto por alvo.
class ImpactFxController {
public:
    /// Dispara o efeito visual e as partículas no alvo especificado.
    void trigger(
        std::size_t targetIndex,
        const physics::Vector3& position,
        std::span<ImpactFxSlot> slots,
        float duration = 0.12F) {
        if (targetIndex >= slots.size()) {
            return;
        }

        activeTargetIndex_ = targetIndex;
        timer_ = duration;

        if (auto* node = slots[targetIndex].node) {
            node->setPosition(position.x, position.y, position.z);
            node->setVisible(true);
        }
        if (auto* particles = slots[targetIndex].particles) {
            particles->clear();
            particles->setEmitterEnabled(true);
        }
    }

    /// Atualiza timers e visibilidade dos nós de impacto a cada quadro.
    void update(float dt, std::span<ImpactFxSlot> slots) {
        if (timer_ > 0.0F) {
            timer_ = std::max(0.0F, timer_ - dt);
            if (timer_ == 0.0F && activeTargetIndex_ < slots.size()) {
                if (auto* node = slots[activeTargetIndex_].node) {
                    node->setVisible(false);
                }
            }
        }
    }

    bool active() const noexcept { return timer_ > 0.0F; }
    std::size_t activeTargetIndex() const noexcept { return activeTargetIndex_; }
    float timer() const noexcept { return timer_; }

private:
    float timer_{0.0F};
    std::size_t activeTargetIndex_{0};
};

} // namespace nimbo::gameplay
