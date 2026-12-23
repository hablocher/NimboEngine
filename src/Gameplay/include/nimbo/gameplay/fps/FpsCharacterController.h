#pragma once

#include "nimbo/physics/Physics.h"
#include "nimbo/gameplay/Traversal.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace nimbo::gameplay::fps {

/// Configuração do ambiente cinemático estático para locomoção FPS.
struct FpsMovementEnvironment {
    physics::Vector3 boundsMin{-20.0F, 0.0F, -20.0F};
    physics::Vector3 boundsMax{20.0F, 10.0F, 20.0F};
    std::span<const TraversalBox> obstacles{};
    std::span<const TraversalRamp> ramps{};
    std::span<const LadderZone> ladders{};
    std::span<const FlightZone> flightZones{};
    float maxStepHeight{0.40F};
    float playerRadius{0.40F};
    float playerHeight{1.80F};
    float gravity{18.0F};
    float moveSpeed{6.0F};
    float sprintMultiplier{1.65F};
};

/// Configurações cinemáticas e ergonômicas de um personagem em primeira pessoa.
///
/// ### Conceitos Fundamentais e Links de Estudo:
/// - **Ângulos de Euler e Travamento de Cardan (Gimbal Lock)**:
///   A orientação de visão em FPS decompõe a rotação em Yaw (azimute horizontal) e Pitch (elevação vertical),
///   fixando o Roll (inclinação lateral) em 0. O Pitch é restrito (\f$ \pm 86^\circ \f$) para evitar a singularidade matemática
///   onde o vetor frontal colapsa com o vetor vertical (Gimbal Lock).
///   Wikis:
///   - https://en.wikipedia.org/wiki/Euler_angles
///   - https://en.wikipedia.org/wiki/Gimbal_lock
/// - **Desacoplamento Tronco vs Cabeça (Decoupled Body/View Yaw)**:
///   Permite que o corpo aponte para a direção de movimento enquanto o olhar se move livremente,
///   técnica essencial para animações realistas em terceira pessoa ou jogos de realidade virtual/simulação tática.
struct FpsCharacterConfig {
    float walkSpeed{5.0F};
    float sprintSpeed{8.5F};
    float eyeHeight{1.65F};
    float bodyFollowSpeed{8.0F};
    float maxPitch{1.50F};  // Limite vertical superior (~86 graus)
    float minPitch{-1.50F}; // Limite vertical inferior (~-86 graus)
    float mouseSensitivity{0.003F};
};

/// Comandos de movimentação e locomoção do personagem FPS.
struct FpsLocomotionInput {
    bool forward{false};
    bool backward{false};
    bool left{false};
    bool right{false};
    bool jump{false};
    bool descend{false};
    bool sprint{false};
    bool crouch{false};
};

/// Estado cinemático completo do personagem em primeira pessoa.
struct FpsCharacterState {
    physics::Vector3 position{0.0F, 0.0F, 0.0F}; // Posição base (pés)
    float yaw{0.0F};                             // Ângulo horizontal de visão (olhar)
    float pitch{0.0F};                           // Ângulo vertical de visão
    float bodyYaw{0.0F};                         // Ângulo horizontal do tronco/corpo
    float verticalVelocity{0.0F};
    bool grounded{true};
    bool crouching{false};
    bool bodyFollowsView{true};
    JumpStrength jumpStrength{JumpStrength::Medium};
};

/// Controlador agnóstico de personagem FPS.
/// Gerencia rotação de visão/corpo, locomoção cinemática, salto, escadas e voo.
class FpsCharacterController {
public:
    explicit FpsCharacterController(FpsCharacterConfig config = {}) noexcept
        : config_(config) {}

    /// Define a orientação de visão do jogador com limitação angular em Pitch.
    void setViewAngles(float yaw, float pitch) noexcept {
        state_.yaw = yaw;
        state_.pitch = std::clamp(pitch, config_.minPitch, config_.maxPitch);
    }

    /// Adiciona delta angular de rotação do mouse.
    void addViewDelta(float deltaYaw, float deltaPitch) noexcept {
        setViewAngles(state_.yaw + deltaYaw, state_.pitch + deltaPitch);
    }

    /// Atualiza a orientação do corpo em relação ao olhar.
    void updateBodyOrientation(float dt) noexcept {
        if (state_.bodyFollowsView) {
            float diff = state_.yaw - state_.bodyYaw;
            while (diff > 3.14159265F) diff -= 2.0F * 3.14159265F;
            while (diff < -3.14159265F) diff += 2.0F * 3.14159265F;
            state_.bodyYaw += diff * std::clamp(dt * config_.bodyFollowSpeed, 0.0F, 1.0F);
        }
    }

    /// Calcula o vetor de deslocamento planar desejado a partir dos comandos de entrada.
    physics::Vector3 calculatePlanarDisplacement(float dt, const FpsLocomotionInput& input) const noexcept {
        float forwardAxis = 0.0F;
        float strafeAxis = 0.0F;

        if (input.forward) forwardAxis += 1.0F;
        if (input.backward) forwardAxis -= 1.0F;
        if (input.right) strafeAxis += 1.0F;
        if (input.left) strafeAxis -= 1.0F;

        const float length = std::sqrt(forwardAxis * forwardAxis + strafeAxis * strafeAxis);
        if (length <= 0.0001F) {
            return {0.0F, 0.0F, 0.0F};
        }

        forwardAxis /= length;
        strafeAxis /= length;

        const float speed = input.sprint ? config_.sprintSpeed : config_.walkSpeed;
        const float distance = speed * dt;

        // O ângulo de direção segue o corpo ou a visão conforme configurado
        const float moveAngle = state_.bodyFollowsView ? state_.yaw : state_.bodyYaw;
        const float sinAngle = std::sin(moveAngle);
        const float cosAngle = std::cos(moveAngle);

        const float forwardX = sinAngle;
        const float forwardZ = -cosAngle;
        const float strafeX = cosAngle;
        const float strafeZ = sinAngle;

        return {
            (forwardX * forwardAxis + strafeX * strafeAxis) * distance,
            0.0F,
            (forwardZ * forwardAxis + strafeZ * strafeAxis) * distance
        };
    }

    /// Posição tridimensional dos olhos (ponto de vista da câmera FPS).
    physics::Vector3 eyePosition() const noexcept {
        return {
            state_.position.x,
            state_.position.y + config_.eyeHeight,
            state_.position.z
        };
    }

    /// Vetor frontal normalizado apontando exatamente na direção do olhar da câmera.
    physics::Vector3 forwardVector() const noexcept {
        const float cosPitch = std::cos(state_.pitch);
        return {
            std::sin(state_.yaw) * cosPitch,
            std::sin(state_.pitch),
            -std::cos(state_.yaw) * cosPitch
        };
    }

    const FpsCharacterState& state() const noexcept { return state_; }
    FpsCharacterState& state() noexcept { return state_; }

    const FpsCharacterConfig& config() const noexcept { return config_; }
    void setConfig(const FpsCharacterConfig& config) noexcept { config_ = config; }

    void setPosition(const physics::Vector3& position) noexcept { state_.position = position; }
    void setGrounded(bool grounded) noexcept { state_.grounded = grounded; }
    void setVerticalVelocity(float velocity) noexcept { state_.verticalVelocity = velocity; }
    bool isCrouching() const noexcept { return state_.crouching; }
    void setCrouching(bool crouch) noexcept { state_.crouching = crouch; }

    /// Executa o passo cinemático de movimentação completo: escada, deslocamento horizontal,
    /// colisão com deslizamento, subida de degraus (step-up), aderência em rampas, voo, gravidade,
    /// salto com perfis configuráveis e colisão com o teto (roof bump).
    static void updateMovement(
        float deltaSeconds,
        const FpsLocomotionInput& input,
        const FpsMovementEnvironment& env,
        LadderController& ladder,
        FlightController& flight,
        physics::Vector3& inOutPosition,
        float& inOutVerticalVelocity,
        bool& inOutGrounded,
        bool& inOutCrouching,
        float viewYaw,
        float bodyYaw,
        JumpStrength jumpStrength);

    /// Parâmetros para execução de teletransporte cinemático FPS.
    struct TeleportParams {
        physics::Vector3 origin{};
        float yaw{0.0F};
        float pitch{0.0F};
        bool isFlying{false};
        physics::Vector3 boundsMin{};
        physics::Vector3 boundsMax{};
        float flightCeiling{10.0F};
        float bodyRadius{0.4F};
        float bodyHeight{1.8F};
        std::span<const TraversalCylinder> obstacles{};
    };

    /// Executa teletransporte cinemático com suporte a voo 3D ou travessia planar horizontal,
    /// aplicando validações de limites, desobstrução de obstáculos e atualizando a posição e estado grounded do jogador.
    static TeleportResult executeTeleport(
        TeleportController& controller,
        const TeleportParams& params,
        physics::Vector3& inOutPosition,
        float& inOutVerticalVelocity,
        bool& inOutGrounded);

    /// Atualiza o estado interno do controlador através da locomoção cinemática integrada.
    void update(
        float deltaSeconds,
        const FpsLocomotionInput& input,
        const FpsMovementEnvironment& env,
        LadderController& ladder,
        FlightController& flight) {
        updateMovement(
            deltaSeconds,
            input,
            env,
            ladder,
            flight,
            state_.position,
            state_.verticalVelocity,
            state_.grounded,
            state_.crouching,
            state_.yaw,
            state_.bodyYaw,
            state_.jumpStrength);
    }

private:
    FpsCharacterConfig config_{};
    FpsCharacterState state_{};
};

} // namespace nimbo::gameplay::fps
