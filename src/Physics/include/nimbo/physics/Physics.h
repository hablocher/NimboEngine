#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nimbo::physics {

/**
 * @brief Vetor cartesiano de três componentes usado por mundo, renderização e física.
 * Operações sem raiz quadrada permitem comparações de distância eficientes no hot path.
 * @see https://en.wikipedia.org/wiki/Euclidean_vector
 */
struct Vector3 {
    float x{};
    float y{};
    float z{};

    /// Soma componente a componente.
    constexpr Vector3 operator+(const Vector3& other) const noexcept {
        return {x + other.x, y + other.y, z + other.z};
    }

    constexpr Vector3& operator+=(const Vector3& other) noexcept {
        x += other.x;
        y += other.y;
        z += other.z;
        return *this;
    }

    /// Subtrai componente a componente.
    constexpr Vector3 operator-(const Vector3& other) const noexcept {
        return {x - other.x, y - other.y, z - other.z};
    }

    constexpr Vector3& operator-=(const Vector3& other) noexcept {
        x -= other.x;
        y -= other.y;
        z -= other.z;
        return *this;
    }

    /// Multiplica todas as componentes por um escalar.
    constexpr Vector3 operator*(float scalar) const noexcept {
        return {x * scalar, y * scalar, z * scalar};
    }

    /// Retorna o quadrado do comprimento, sem calcular raiz quadrada.
    constexpr float lengthSquared() const noexcept {
        return x * x + y * y + z * z;
    }

    /// Retorna o comprimento euclidiano.
    float length() const noexcept {
        return std::sqrt(lengthSquared());
    }

    /// Retorna a distância ao quadrado até outro ponto.
    constexpr float distanceSquared(const Vector3& other) const noexcept {
        return (*this - other).lengthSquared();
    }

    /// Retorna a distância euclidiana até outro ponto.
    float distance(const Vector3& other) const noexcept {
        return std::sqrt(distanceSquared(other));
    }
};

constexpr inline Vector3 operator*(float scalar, const Vector3& v) noexcept {
    return v * scalar;
}

/// Normaliza um ângulo em radianos para o intervalo [-pi, pi].
inline float normalizeYaw(float yaw) noexcept {
    constexpr float kHalfTurn = 3.14159265F;
    constexpr float kFullTurn = 2.0F * kHalfTurn;
    while (yaw > kHalfTurn) {
        yaw -= kFullTurn;
    }
    while (yaw < -kHalfTurn) {
        yaw += kFullTurn;
    }
    return yaw;
}

/**
 * @brief Quaternion usado para orientar objetos sem gimbal lock.
 * @see https://en.wikipedia.org/wiki/Quaternion
 */
struct Quaternion {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
    float w{1.0F};

    /// Retorna a orientação neutra.
    static constexpr Quaternion identity() noexcept {
        return {0.0F, 0.0F, 0.0F, 1.0F};
    }
};

/// Resultado de um raio: entidade atingida, posição e normal da superfície.
struct RaycastHit {
    bool hit{false};
    std::uint64_t entity{0};
    Vector3 position{};
    Vector3 normal{};
};

/// Contrato mínimo de simulação física e consulta por raio.
class IPhysicsWorld {
public:
    virtual ~IPhysicsWorld() = default;
    /// Avança a simulação pelo intervalo em segundos.
    virtual void step(float deltaSeconds) = 0;
    /// Consulta a primeira interseção do raio dentro da distância informada.
    virtual RaycastHit raycast(Vector3 origin, Vector3 direction, float distance) const = 0;
};

/// Estado de um fragmento de destruição na simulação determinística simples.
struct DebrisBody {
    Vector3 position{};
    Vector3 velocity{};
    float restitution{0.0F};
    bool active{false};
};

/**
 * @brief Simulação pequena e determinística de detritos para testes e fallback.
 * Usa integração de Euler e restituição no chão; não substitui Jolt para gameplay completo.
 * @see https://en.wikipedia.org/wiki/Euler_method
 */
class DeterministicDebrisPhysics {
public:
    static constexpr std::size_t kCapacity = 20;

    /// Remove todos os fragmentos ativos.
    void clear() {
        for (auto& body : bodies_) {
            body = {};
        }
    }

    /// Ativa um fragmento em um índice fixo com velocidade e restituição.
    void setBody(
        std::size_t index,
        Vector3 position,
        Vector3 velocity,
        float restitution = 0.0F) {
        if (index >= bodies_.size()) {
            return;
        }
        bodies_[index] = {
            position,
            velocity,
            std::clamp(restitution, 0.0F, 1.0F),
            true};
    }

    /// Aplica gravidade e colisão com o plano do chão.
    void step(float deltaSeconds) {
        const float frameTime = deltaSeconds > 0.0F ? deltaSeconds : 0.0F;
        for (auto& body : bodies_) {
            if (!body.active) {
                continue;
            }
            body.velocity.y -= 9.8F * frameTime;
            body.position.x += body.velocity.x * frameTime;
            body.position.y += body.velocity.y * frameTime;
            body.position.z += body.velocity.z * frameTime;
            if (body.position.y <= 0.0F) {
                body.position.y = 0.0F;
                if (body.velocity.y < -0.5F && body.restitution > 0.0F) {
                    body.velocity.y = -body.velocity.y * body.restitution;
                    body.velocity.x *= 0.75F;
                    body.velocity.z *= 0.75F;
                } else {
                    body.velocity.y = 0.0F;
                }
            }
        }
    }

    /// Retorna o fragmento no índice informado.
    const DebrisBody& body(std::size_t index) const {
        return bodies_[index];
    }

private:
    std::array<DebrisBody, kCapacity> bodies_{};
};

} // namespace nimbo::physics
