/**
 * @file
 * @brief Interpolador genérico de snapshots de rede para suavizar posição e ângulo yaw
 * de avatares remotos e NPCs mesmo com jitter ou taxa de envio reduzida (10–20 Hz).
 */
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>

namespace nimbo::networking {

/// Estado interpolável básico de uma entidade remota no espaço 3D.
struct EntityTransformSample {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
    float yaw{0.0F};
};

/// Interpola dois ângulos em radianos escolhendo sempre o menor arco (-PI..+PI).
inline float lerpAngleRadians(float from, float to, float t) noexcept {
    constexpr float kPi = 3.14159265358979323846F;
    constexpr float kTwoPi = 2.0F * kPi;
    float delta = std::fmod(to - from + kPi, kTwoPi);
    if (delta < 0.0F) delta += kTwoPi;
    delta -= kPi;
    return from + delta * std::clamp(t, 0.0F, 1.0F);
}

/// Interpolador linear com amortecimento entre o último snapshot recebido e o alvo atual.
class SnapshotInterpolator {
public:
    /// Define o alvo mais recente recebido da rede para a entidade.
    void pushTarget(std::uint32_t entityId, const EntityTransformSample& target) {
        auto it = entries_.find(entityId);
        if (it == entries_.end()) {
            entries_.emplace(entityId, Entry{target, target});
            return;
        }
        it->second.target = target;
    }

    /// Avança a interpolação e retorna a pose suavizada da entidade.
    EntityTransformSample step(std::uint32_t entityId, float dt, float smoothingRate = 12.0F) {
        auto it = entries_.find(entityId);
        if (it == entries_.end()) return {};
        auto& e = it->second;

        const float dx = e.target.x - e.current.x;
        const float dy = e.target.y - e.current.y;
        const float dz = e.target.z - e.current.z;
        const float distSq = dx * dx + dy * dy + dz * dz;

        // Teleporta diretamente se a distância for muito grande (ex.: respawn).
        if (distSq > snapDistanceSq_ || dt <= 0.0F) {
            e.current = e.target;
            return e.current;
        }

        const float alpha = 1.0F - std::exp(-std::max(0.1F, smoothingRate) * dt);
        e.current.x += dx * alpha;
        e.current.y += dy * alpha;
        e.current.z += dz * alpha;
        e.current.yaw = lerpAngleRadians(e.current.yaw, e.target.yaw, alpha);
        return e.current;
    }

    /// Remove uma entidade específica do interpolador.
    void erase(std::uint32_t entityId) { entries_.erase(entityId); }

    /// Limpa todas as entidades armazenadas.
    void clear() { entries_.clear(); }

    /// Quantidade de entidades monitoradas.
    std::size_t size() const noexcept { return entries_.size(); }

    /// Define a distância acima da qual a entidade salta direto (teleporte/respawn).
    void setSnapDistance(float meters) noexcept {
        snapDistanceSq_ = (meters > 0.0F) ? (meters * meters) : 100.0F;
    }

private:
    struct Entry {
        EntityTransformSample current{};
        EntityTransformSample target{};
    };

    float snapDistanceSq_{100.0F}; // 10 metros.
    std::unordered_map<std::uint32_t, Entry> entries_{};
};

} // namespace nimbo::networking
