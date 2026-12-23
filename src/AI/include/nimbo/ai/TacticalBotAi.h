#pragma once

#include "nimbo/ai/AiBackendKind.h"
#include "nimbo/ai/AiStateMachine.h"
#include "nimbo/ai/BehaviorTreeBotAi.h"
#include "nimbo/ai/DeterministicRng.h"
#include "nimbo/ai/ITacticalBotAi.h"
#include "nimbo/ai/PerceptionSystem.h"
#include "nimbo/ai/ReaperCombat.h"
#include "nimbo/ai/SteeringBehaviors.h"
#include "nimbo/physics/Physics.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>

namespace nimbo::ai {

#include "nimbo/ai/TacticalBotConfig.h"

/**
 * @brief Controlador agnóstico de IA tática para bots e NPCs em jogos de tiro/ação.
 * Totalmente desacoplado de temas ou regras de negócio específicas de demos.
 */
class TacticalBotAi : public ITacticalBotAi {
public:
    explicit TacticalBotAi(
        TacticalBotConfig config,
        std::uint64_t seed = 0x12345678ULL)
        : config_(config), rng_(seed), stateMachine_(AiState::Idle) {
        visionCone_.horizontalFovDegrees = config.fovDegrees;
        visionCone_.maxDistance = config.detectionRange;
        hearingSensor_.hearingRadius = config.detectionRange;
        hearingSensor_.sensitivity = config.hearingSensitivity;
        if (config_.backend == AiBackendKind::BehaviorTreeCpp) {
            btAi_ = std::make_unique<BehaviorTreeBotAi>(config_, rng_.initialSeed());
        }
    }

    [[nodiscard]] const TacticalBotConfig& config() const noexcept override {
        return config_;
    }

    TacticalBotConfig& config() noexcept override {
        return config_;
    }

    [[nodiscard]] AiBackendKind backend() const noexcept {
        return config_.backend;
    }

    void setBackend(AiBackendKind backend) override {
        config_.backend = backend;
        if (config_.backend == AiBackendKind::BehaviorTreeCpp && !btAi_) {
            btAi_ = std::make_unique<BehaviorTreeBotAi>(config_, rng_.initialSeed());
        }
    }

    [[nodiscard]] BehaviorTreeBotAi* behaviorTreeAi() noexcept {
        return btAi_.get();
    }

    [[nodiscard]] const BehaviorTreeBotAi* behaviorTreeAi() const noexcept {
        return btAi_.get();
    }

    /**
     * @brief Carrega uma nova árvore de comportamento BehaviorTree.CPP a partir de um arquivo/asset XML externo (Groot2).
     * @param filePath Caminho em disco ou asset da árvore editável pelo Groot2.
     * @return true se o arquivo foi carregado e construído com sucesso.
     */
    bool loadBehaviorTreeFile(const std::string& filePath) override {
        config_.behaviorTreeXmlPath = filePath;
        if (!btAi_) {
            btAi_ = std::make_unique<BehaviorTreeBotAi>(config_, rng_.initialSeed());
            return true;
        }
        return btAi_->loadTreeFromFile(filePath);
    }

    /**
     * @brief Define o conteúdo XML direto da árvore de comportamento em memória.
     * @param xml String contendo o XML no formato BehaviorTree.CPP v4 / Groot2.
     * @return true se a árvore foi construída com sucesso.
     */
    bool setBehaviorTreeXml(std::string_view xml) override {
        config_.customTreeXml = std::string(xml);
        if (!btAi_) {
            btAi_ = std::make_unique<BehaviorTreeBotAi>(config_, rng_.initialSeed(), xml);
            return true;
        }
        return btAi_->loadTreeFromXml(xml);
    }

    /**
     * @brief Retorna o XML da árvore de comportamento ativa, ou vazio se não estiver usando BT.
     */
    [[nodiscard]] std::string currentBehaviorTreeXml() const {
        return btAi_ ? btAi_->currentTreeXml() : "";
    }

    /**
     * @brief Retorna a fonte da árvore de comportamento ativa (caminho de arquivo ou fallback).
     */
    [[nodiscard]] std::string currentBehaviorTreeSource() const {
        return btAi_ ? btAi_->currentTreeSource() : "";
    }

    /**
     * @brief Injeta estimativas da IA Neural Adaptativa no Blackboard da Behavior Tree.
     */
    void setNeuralEvaluation(
        float vulnerability,
        float threat,
        const physics::Vector3& predictedPosition,
        std::string_view policyAction,
        float motionConfidence = 0.5F) override {
        if (btAi_) {
            btAi_->setNeuralEvaluation(vulnerability, threat, predictedPosition, policyAction, motionConfidence);
        }
    }


    [[nodiscard]] AiState state() const noexcept override {
        if (config_.backend == AiBackendKind::BehaviorTreeCpp && btAi_) {
            const auto acao = btAi_->activeAction();
            if (acao == "CombatEngage" || acao == "Flank" || acao == "ExploitOpening" || acao == "PredictiveIntercept") return AiState::CombatEngage;
            if (acao == "PatrolIdle") return AiState::Patrol;
            if (acao == "ReturnToSpawn") return AiState::ReturnToBase;
            if (acao == "EvadeThreat" || acao == "TakeCover") return AiState::Retreat;
        }
        return stateMachine_.currentState();
    }

    [[nodiscard]] const TacticalBlackboard& blackboard() const noexcept {
        return blackboard_;
    }

    TacticalBlackboard& blackboard() noexcept {
        return blackboard_;
    }

    [[nodiscard]] DeterministicRng& rng() noexcept {
        return rng_;
    }

    /**
     * @brief Indica se a entidade está em condições ativas de disparar contra o alvo.
     */
    [[nodiscard]] bool canShoot(float distToTarget) const noexcept override {
        if (config_.backend == AiBackendKind::BehaviorTreeCpp && btAi_) {
            const auto& act = btAi_->activeAction();
            const bool inCombat = (act == "CombatEngage" || act == "Flank" ||
                                   act == "ExploitOpening" || act == "PredictiveIntercept" ||
                                   engagedFromDamageTimer_ > 0.0F ||
                                   distToTarget <= config_.detectionRange);
            return inCombat && distToTarget <= config_.maxLeashDistance;
        }
        return (stateMachine_.currentState() == AiState::CombatEngage ||
                stateMachine_.currentState() == AiState::SpecialSkill ||
                engagedFromDamageTimer_ > 0.0F ||
                distToTarget <= config_.detectionRange) &&
               distToTarget <= config_.maxLeashDistance;
    }

    /**
     * @brief Notifica a entidade de que ela foi alvejada pelo jogador, forçando engajamento imediato em combate e perseguição.
     * @param attackerPos Posição de quem realizou o disparo.
     */
    void onDamagedByPlayer(const physics::Vector3& attackerPos) override {
        engagedFromDamageTimer_ = 12.0F;
        blackboard_.alertLevel = AlertLevel::Engaged;
        blackboard_.targetMemory.hasTarget = true;
        blackboard_.targetMemory.lastKnownPosition = attackerPos;
        blackboard_.targetMemory.visibleNow = true;
        blackboard_.targetMemory.timeSinceLastSeen = 0.0F;
        stateMachine_.transitionTo(AiState::CombatEngage);
        if (btAi_) {
            btAi_->notifyDamageTaken(12.0F);
        }
        if (onCallForHelp) {
            onCallForHelp(attackerPos);
        }
    }

    /**
     * @brief Executa um ciclo de decisão e locomoção do agente tático.
     * @param currentPos Posição mundial atual do agente.
     * @param currentYaw Rotação horizontal atual em radianos.
     * @param targetPos Posição mundial do alvo.
     * @param targetForward Vetor frontal do alvo.
     * @param dt Intervalo de tempo em segundos.
     * @param spawnOrigin Ponto inicial de origem do bot (para limite de coleira de perseguição).
     * @param hasLineOfSight Função de validação de oclusão de visão.
     */
    SteeringOutput tick(
        const physics::Vector3& currentPos,
        float currentYaw,
        const physics::Vector3& targetPos,
        const physics::Vector3& targetForward,
        float dt,
        const physics::Vector3& spawnOrigin = {0.0F, 0.0F, 0.0F},
        const std::function<bool(const physics::Vector3&, const physics::Vector3&)>& hasLineOfSight = nullptr) override {
        // Se configurado para o backend BehaviorTree.CPP, delega a tomada de decisão para a árvore
        if (config_.backend == AiBackendKind::BehaviorTreeCpp) {
            if (!btAi_) {
                btAi_ = std::make_unique<BehaviorTreeBotAi>(config_, rng_.initialSeed());
            }
            btAi_->setHealthRatio(blackboard_.healthPercentage);
            if (engagedFromDamageTimer_ > 0.0F) {
                btAi_->notifyDamageTaken(engagedFromDamageTimer_);
            }
            return btAi_->tick(currentPos, currentYaw, targetPos, targetForward, dt, spawnOrigin, hasLineOfSight);
        }

        stateMachine_.update(dt);
        skillTimer_ += dt;

        // Se derrotado, cessa movimento
        if (stateMachine_.currentState() == AiState::Defeated) {
            return {{0.0F, 0.0F, 0.0F}, currentYaw, false};
        }

        if (engagedFromDamageTimer_ > 0.0F) {
            engagedFromDamageTimer_ = std::max(0.0F, engagedFromDamageTimer_ - dt);
            blackboard_.targetMemory.visibleNow = true;
            blackboard_.targetMemory.timeSinceLastSeen = 0.0F;
            blackboard_.alertLevel = AlertLevel::Engaged;
        }

        const float distToTarget = currentPos.distance(targetPos);
        const float distFromSpawn = currentPos.distance(spawnOrigin);
        const float targetDistFromSpawn = targetPos.distance(spawnOrigin);

        // 1. Verificação de coleira de retorno à base
        if (stateMachine_.currentState() == AiState::CombatEngage ||
            stateMachine_.currentState() == AiState::Investigate ||
            stateMachine_.currentState() == AiState::SpecialSkill) {
            if (distFromSpawn > config_.maxLeashDistance || targetDistFromSpawn > config_.maxLeashDistance) {
                stateMachine_.transitionTo(AiState::ReturnToBase);
                blackboard_.alertLevel = AlertLevel::Calm;
                engagedFromDamageTimer_ = 0.0F;
            }
        }

        // 2. Comportamento no estado ReturnToBase: retorna à origem até chegar próximo dela
        if (stateMachine_.currentState() == AiState::ReturnToBase) {
            if (distFromSpawn <= 1.5F) {
                stateMachine_.transitionTo(AiState::Idle);
                blackboard_.alertLevel = AlertLevel::Calm;
                return SteeringBehaviors::arrive(currentPos, spawnOrigin, config_.maxSpeed * 0.3F, 1.5F, 0.2F);
            }
            return SteeringBehaviors::arrive(currentPos, spawnOrigin, config_.maxSpeed, 4.0F, 0.5F);
        }

        // Atualiza sensores
        visionCone_.origin = {currentPos.x, currentPos.y + 1.2F, currentPos.z};
        visionCone_.forward = {std::sin(currentYaw), 0.0F, std::cos(currentYaw)};
        hearingSensor_.origin = currentPos;

        const float proximityAggroRadius = std::max(7.5F, config_.detectionRange * 0.45F);
        const bool inCloseProximity = (distToTarget <= proximityAggroRadius);
        const bool canSeeTarget = (distToTarget <= config_.detectionRange) && visionCone_.canSee(targetPos, hasLineOfSight);
        blackboard_.updateVisualContact(canSeeTarget || inCloseProximity || engagedFromDamageTimer_ > 0.0F, targetPos, dt);

        // Verificação tática de combate estilo Reaper Bot para postura de recuo
        if (config_.retreatHealthRatio > 0.0F) {
            const CombatStance stance = ReaperCombat::evaluateCombatStance(
                blackboard_.healthPercentage, config_.retreatHealthRatio, distToTarget);
            if (stance == CombatStance::RetreatToCover &&
                blackboard_.healthPercentage > 0.0F &&
                stateMachine_.currentState() == AiState::CombatEngage) {
                stateMachine_.transitionTo(AiState::Retreat);
            }
        }

        // Lógica de transição de estados
        switch (stateMachine_.currentState()) {
            case AiState::Idle: {
                if (((distToTarget <= config_.detectionRange) || inCloseProximity || engagedFromDamageTimer_ > 0.0F) &&
                    (blackboard_.alertLevel == AlertLevel::Engaged || inCloseProximity)) {
                    stateMachine_.transitionTo(AiState::CombatEngage);
                } else if (distToTarget <= config_.detectionRange && blackboard_.alertLevel == AlertLevel::Suspicious) {
                    stateMachine_.transitionTo(AiState::Investigate);
                } else if (!blackboard_.patrolWaypoints.empty()) {
                    stateMachine_.transitionTo(AiState::Patrol);
                }
                break;
            }

            case AiState::Patrol: {
                if (((distToTarget <= config_.detectionRange) || inCloseProximity || engagedFromDamageTimer_ > 0.0F) &&
                    (blackboard_.alertLevel == AlertLevel::Engaged || inCloseProximity)) {
                    stateMachine_.transitionTo(AiState::CombatEngage);
                } else if (distToTarget <= config_.detectionRange && blackboard_.alertLevel == AlertLevel::Suspicious) {
                    stateMachine_.transitionTo(AiState::Investigate);
                }
                break;
            }

            case AiState::Investigate: {
                if (((distToTarget <= config_.detectionRange) || engagedFromDamageTimer_ > 0.0F) && blackboard_.alertLevel == AlertLevel::Engaged) {
                    stateMachine_.transitionTo(AiState::CombatEngage);
                } else if (blackboard_.alertLevel == AlertLevel::Calm && engagedFromDamageTimer_ <= 0.0F) {
                    stateMachine_.transitionTo(AiState::Idle);
                }
                break;
            }

            case AiState::CombatEngage: {
                if (skillTimer_ >= config_.specialSkillCooldown) {
                    stateMachine_.transitionTo(AiState::SpecialSkill);
                    skillTimer_ = 0.0F;
                } else if (!blackboard_.targetMemory.visibleNow && blackboard_.targetMemory.timeSinceLastSeen > 4.0F && engagedFromDamageTimer_ <= 0.0F) {
                    stateMachine_.transitionTo(AiState::Investigate);
                }
                break;
            }

            case AiState::SpecialSkill: {
                if (stateMachine_.timeInState() >= 1.2F) {
                    stateMachine_.transitionTo(AiState::CombatEngage);
                }
                break;
            }

            case AiState::Retreat: {
                if (stateMachine_.timeInState() >= 3.0F) {
                    stateMachine_.transitionTo(AiState::CombatEngage);
                }
                break;
            }

            case AiState::ReturnToBase:
            case AiState::Defeated:
                break;
        }

        // Disparo de Chamado de Matilha (CallForHelp) estilo Reaper Bot (bot_ai.cpp)
        helpCallCooldown_ = std::max(0.0F, helpCallCooldown_ - dt);
        if (stateMachine_.currentState() == AiState::CombatEngage && helpCallCooldown_ <= 0.0F) {
            if (onCallForHelp) {
                onCallForHelp(currentPos);
            }
            helpCallCooldown_ = 7.5F;
        }

        // Geração de comando de locomoção de acordo com a tática configurada
        return computeSteering(currentPos, currentYaw, targetPos, targetForward, dt);
    }

    /**
     * @brief Notifica a derrota do agente.
     */
    void notifyDefeat() {
        stateMachine_.transitionTo(AiState::Defeated);
        if (btAi_) {
            btAi_->notifyDefeat();
        }
    }

    /**
     * @brief Define a saúde percentual (0.0 a 1.0) para tomada de decisões táticas.
     */
    void setHealthRatio(float ratio) override {
        blackboard_.healthPercentage = std::clamp(ratio, 0.0F, 1.0F);
        if (btAi_) {
            btAi_->setHealthRatio(blackboard_.healthPercentage);
        }
        if (blackboard_.healthPercentage <= 0.0F) {
            notifyDefeat();
        }
    }

    /**
     * @brief Calcula o ponto de mira tática (com antecipação preditiva ou dano em área no solo).
     * Transposto do sistema de mira do Reaper Bot (Steven Polge).
     */
    [[nodiscard]] physics::Vector3 calculateAimPoint(
        const physics::Vector3& currentPos,
        const physics::Vector3& targetPos,
        const physics::Vector3& targetVelocity,
        float projectileSpeed = 22.0F,
        const std::function<bool(const physics::Vector3&, const physics::Vector3&)>& hasLineOfSight = nullptr) const {
        switch (config_.aimingTactic) {
            case AimingTactic::GroundSplash:
                return ReaperCombat::calculateSplashAim(currentPos, targetPos, 0.9F);
            case AimingTactic::PredictiveLead:
                return ReaperCombat::calculateLeadTarget(currentPos, targetPos, targetVelocity, projectileSpeed, 2.5F, hasLineOfSight);
            case AimingTactic::Direct:
            default:
                return targetPos;
        }
    }

    /**
     * @brief Recebe notificação de socorro de outro bot aliado e converge para a posição.
     */
    void receiveCallForHelp(const physics::Vector3& alertPos) override {
        if (stateMachine_.currentState() == AiState::Idle || stateMachine_.currentState() == AiState::Patrol) {
            blackboard_.registerSound(alertPos, 45.0F, "chamado_aliado");
            stateMachine_.transitionTo(AiState::Investigate);
        }
    }

    void setCallForHelpCallback(std::function<void(const physics::Vector3&)> callback) override {
        onCallForHelp = std::move(callback);
    }

    std::function<void(const physics::Vector3& alertPos)> onCallForHelp{nullptr};

private:
    SteeringOutput computeSteering(
        const physics::Vector3& currentPos,
        float currentYaw,
        const physics::Vector3& targetPos,
        const physics::Vector3& targetForward,
        float dt) {
        switch (stateMachine_.currentState()) {
            case AiState::Idle:
                return SteeringBehaviors::wander(currentPos, currentYaw, 1.5F, 3.0F, rng_, config_.maxSpeed * 0.35F);

            case AiState::Patrol: {
                const physics::Vector3 targetWaypoint = blackboard_.getActiveWaypoint();
                if (currentPos.distanceSquared(targetWaypoint) < 2.0F) {
                    blackboard_.advanceWaypoint();
                }
                return SteeringBehaviors::arrive(currentPos, targetWaypoint, config_.maxSpeed * 0.6F, 2.5F, 0.6F);
            }

            case AiState::Investigate:
                return SteeringBehaviors::arrive(currentPos, blackboard_.targetMemory.lastKnownPosition, config_.maxSpeed * 0.85F, 3.0F, 0.8F);

            case AiState::CombatEngage: {
                SteeringOutput output;
                switch (config_.combatTactic) {
                    case CombatTactic::Flank:
                        output = SteeringBehaviors::flank(
                            currentPos, targetPos, targetForward, config_.flankPreference, config_.engageDistance * 1.5F, config_.maxSpeed);
                        break;

                    case CombatTactic::RangedKeepDistance: {
                        const float dist = currentPos.distance(targetPos);
                        if (dist < config_.rangedPreferredMin) {
                            output = SteeringBehaviors::flee(currentPos, targetPos, config_.maxSpeed);
                        } else if (dist > config_.rangedPreferredMax) {
                            const float targetDist = (config_.rangedPreferredMin + config_.rangedPreferredMax) * 0.5F;
                            output = SteeringBehaviors::arrive(currentPos, targetPos, config_.maxSpeed, 6.0F, targetDist);
                        } else {
                            const physics::Vector3 dir = targetPos - currentPos;
                            const float yaw = std::atan2(dir.x, dir.z);
                            output = {{0.0F, 0.0F, 0.0F}, yaw, true};
                        }
                        break;
                    }

                    case CombatTactic::ErraticAdvance: {
                        const float lateralOffset = rng_.nextFloatRange(-config_.erraticSpread, config_.erraticSpread);
                        const physics::Vector3 erraticTarget{
                            targetPos.x + lateralOffset,
                            targetPos.y,
                            targetPos.z + lateralOffset
                        };
                        output = SteeringBehaviors::arrive(currentPos, erraticTarget, config_.maxSpeed * 1.25F, 4.0F, config_.engageDistance);
                        break;
                    }

                    case CombatTactic::DirectPursuit:
                    default:
                        output = SteeringBehaviors::arrive(currentPos, targetPos, config_.maxSpeed, 4.0F, config_.engageDistance);
                        break;
                }

                // Esquiva de Combate (Combat Strafing) estilo Reaper Bot
                if (config_.enableCombatStrafing) {
                    strafeTimer_ += dt;
                    if (strafeTimer_ >= strafeInterval_) {
                        strafeDirection_ = -strafeDirection_;
                        strafeInterval_ = rng_.nextFloatRange(config_.strafeIntervalMin, config_.strafeIntervalMax);
                        strafeTimer_ = 0.0F;
                    }
                    const physics::Vector3 toTarget = targetPos - currentPos;
                    const float toDist = toTarget.length();
                    if (toDist > 1.2F && output.hasGoal) {
                        const physics::Vector3 dir = toTarget * (1.0F / toDist);
                        const physics::Vector3 strafeVel{-dir.z * strafeDirection_, 0.0F, dir.x * strafeDirection_};
                        output.linearVelocity = output.linearVelocity + (strafeVel * (config_.maxSpeed * config_.strafeSpeedRatio));
                    }
                }

                return output;
            }

            case AiState::SpecialSkill: {
                const physics::Vector3 toTarget = targetPos - currentPos;
                const float yaw = toTarget.lengthSquared() > 0.001F ? std::atan2(toTarget.x, toTarget.z) : currentYaw;
                return {{0.0F, 0.0F, 0.0F}, yaw, true};
            }

            case AiState::Retreat:
                return SteeringBehaviors::flee(currentPos, targetPos, config_.maxSpeed * 1.1F);

            case AiState::ReturnToBase:
            case AiState::Defeated:
                return {{0.0F, 0.0F, 0.0F}, currentYaw, false};
        }

        return {{0.0F, 0.0F, 0.0F}, currentYaw, false};
    }

    TacticalBotConfig config_{};
    DeterministicRng rng_{};
    AiStateMachine stateMachine_{};
    TacticalBlackboard blackboard_{};
    VisionCone visionCone_{};
    HearingSensor hearingSensor_{};
    float skillTimer_{0.0F};
    float helpCallCooldown_{0.0F};
    float strafeTimer_{0.0F};
    float strafeDirection_{1.0F};
    float strafeInterval_{0.8F};
    float engagedFromDamageTimer_{0.0F};
    std::unique_ptr<BehaviorTreeBotAi> btAi_{nullptr};
};

} // namespace nimbo::ai
