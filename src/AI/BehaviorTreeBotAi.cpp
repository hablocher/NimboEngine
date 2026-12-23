/**
 * @file
 * @brief Integração BehaviorTree.CPP: compilação XML, nós e execução de IA tática.
 * @see https://www.behaviortree.dev/
 */
#include "nimbo/ai/BehaviorTreeBotAi.h"
#include "nimbo/ai/TacticalBotAi.h"

#include "nimbo/core/AssetManager.h"
#include "nimbo/core/Logger.h"

#include "behaviortree_cpp/behavior_tree.h"
#include "behaviortree_cpp/bt_factory.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace nimbo::ai {
namespace {

std::string tryReadXmlFile(const std::string& pathOrUri) {
    if (pathOrUri.empty()) {
        return {};
    }

    // 1. Tenta através do AssetManager da engine se for URI ou se estiver registrado no VFS
    try {
        auto& assetMgr = core::AssetManager::defaultManager();
        if (pathOrUri.find("://") != std::string::npos || assetMgr.fileExists(pathOrUri)) {
            return assetMgr.readTextFile(pathOrUri);
        }
    } catch (...) {}

    // 2. Resolução direta em disco e nos locais genéricos do runtime
    const auto filename = std::filesystem::path(pathOrUri).filename();
    const std::vector<std::filesystem::path> candidates = {
        pathOrUri,
        std::filesystem::path("assets") / pathOrUri,
        std::filesystem::path("assets/ai") / pathOrUri,
        std::filesystem::path("assets/ai") / filename,
        std::filesystem::path("../assets/ai") / filename,
        std::filesystem::path("../../") / pathOrUri
    };

    for (const auto& cand : candidates) {
        std::error_code ec;
        if (std::filesystem::exists(cand, ec) && !std::filesystem::is_directory(cand, ec)) {
            std::ifstream file(cand, std::ios::in | std::ios::binary);
            if (file.is_open()) {
                std::ostringstream ss;
                ss << file.rdbuf();
                return ss.str();
            }
        }
    }

    return {};
}

} // namespace

/**
 * @brief Cria a implementação padrão de IA tática com semente determinística.
 * @param config Perfil e limites da IA.
 * @param seed Semente usada para decisões reprodutíveis.
 */
std::unique_ptr<ITacticalBotAi> createDefaultTacticalBotAi(TacticalBotConfig config, std::uint64_t seed) {
    return std::make_unique<TacticalBotAi>(std::move(config), seed);
}

struct BehaviorTreeBotAi::Impl {
    BT::BehaviorTreeFactory factory_{};
    BT::Blackboard::Ptr blackboard_{};
    BT::Tree tree_{};
};

BehaviorTreeBotAi::~BehaviorTreeBotAi() = default;
BehaviorTreeBotAi::BehaviorTreeBotAi(BehaviorTreeBotAi&&) noexcept = default;
BehaviorTreeBotAi& BehaviorTreeBotAi::operator=(BehaviorTreeBotAi&&) noexcept = default;

BehaviorTreeBotAi::BehaviorTreeBotAi(
    const TacticalBotConfig& config,
    std::uint64_t seed,
    std::string_view customTreeXml)
    : config_(config), rng_(seed), impl_(std::make_unique<Impl>()) {
    visionCone_.horizontalFovDegrees = config_.fovDegrees;
    visionCone_.maxDistance = config_.detectionRange;
    hearingSensor_.hearingRadius = config_.detectionRange;
    hearingSensor_.sensitivity = config_.hearingSensitivity;

    registerNodes();

    // 1. Prioridade máxima: customTreeXml passado diretamente no construtor
    if (!customTreeXml.empty()) {
        if (!buildTree(customTreeXml, "ConstructorCustomXml")) {
            core::logWarning("BehaviorTreeBotAi: XML customizado inválido. Usando kDefaultTreeXml como fallback.");
            buildTree(kDefaultTreeXml, "kDefaultTreeXml");
        }
        return;
    }

    // 2. Prioridade secundária: customTreeXml definido no config
    if (!config_.customTreeXml.empty()) {
        if (!buildTree(config_.customTreeXml, "ConfigCustomXml")) {
            core::logWarning("BehaviorTreeBotAi: config.customTreeXml inválido. Usando kDefaultTreeXml como fallback.");
            buildTree(kDefaultTreeXml, "kDefaultTreeXml");
        }
        return;
    }

    // 3. Prioridade terciária: arquivo XML externo definido em config.behaviorTreeXmlPath
    if (!config_.behaviorTreeXmlPath.empty()) {
        const std::string fileContent = tryReadXmlFile(config_.behaviorTreeXmlPath);
        if (!fileContent.empty()) {
            if (buildTree(fileContent, config_.behaviorTreeXmlPath)) {
                return;
            }
            core::logWarning("BehaviorTreeBotAi: Falha ao compilar XML do arquivo: " + config_.behaviorTreeXmlPath + ". Recorrendo a kDefaultTreeXml.");
        } else {
            core::logWarning("BehaviorTreeBotAi: Arquivo de árvore não encontrado: " + config_.behaviorTreeXmlPath + ". Recorrendo a kDefaultTreeXml.");
        }
        buildTree(kDefaultTreeXml, "kDefaultTreeXml");
        return;
    }

    // 4. Se nenhum caminho ou XML foi configurado, tenta descobrir o asset padrão em disco antes de recorrer ao fallback em memória
    constexpr const char* kDefaultAssetFile = "assets://ai/tactical_monster_tree.xml";
    const std::string defaultAssetContent = tryReadXmlFile(kDefaultAssetFile);
    if (!defaultAssetContent.empty() && buildTree(defaultAssetContent, kDefaultAssetFile)) {
        return;
    }

    // 5. Fallback in-memory garantido
    buildTree(kDefaultTreeXml, "kDefaultTreeXml");

}

bool BehaviorTreeBotAi::loadTreeFromFile(const std::string& filePath) {
    if (filePath.empty()) {
        return false;
    }
    const std::string content = tryReadXmlFile(filePath);
    if (content.empty()) {
        core::logWarning("BehaviorTreeBotAi::loadTreeFromFile: não foi possível ler o arquivo: " + filePath);
        return false;
    }
    if (buildTree(content, filePath)) {
        config_.behaviorTreeXmlPath = filePath;
        return true;
    }
    core::logWarning("BehaviorTreeBotAi::loadTreeFromFile: falha ao compilar árvore a partir de: " + filePath);
    return false;
}

bool BehaviorTreeBotAi::loadTreeFromXml(std::string_view xml) {
    if (xml.empty()) {
        return false;
    }
    if (buildTree(xml, "DirectXml")) {
        config_.customTreeXml = std::string(xml);
        return true;
    }
    core::logWarning("BehaviorTreeBotAi::loadTreeFromXml: falha ao compilar árvore a partir de string XML.");
    return false;
}

void BehaviorTreeBotAi::registerNodes() {
    auto& factory_ = impl_->factory_;
    factory_.registerSimpleCondition("IsPlayerDetected", [this](BT::TreeNode&) -> BT::NodeStatus {
        bool val = false;
        if (impl_->blackboard_ && impl_->blackboard_->get("player_detected", val) && val) {
            return BT::NodeStatus::SUCCESS;
        }
        return BT::NodeStatus::FAILURE;
    });

    factory_.registerSimpleCondition("IsLeashExceeded", [this](BT::TreeNode&) -> BT::NodeStatus {
        float dist = 0.0F;
        float maxLeash = 30.0F;
        if (impl_->blackboard_) {
            (void)impl_->blackboard_->get("dist_from_spawn", dist);
            (void)impl_->blackboard_->get("max_leash", maxLeash);
        }
        return (dist > maxLeash) ? BT::NodeStatus::SUCCESS : BT::NodeStatus::FAILURE;
    });

    factory_.registerSimpleCondition("IsHealthLow", [this](BT::TreeNode&) -> BT::NodeStatus {
        float health = 1.0F;
        float threshold = 0.25F;
        if (impl_->blackboard_) {
            (void)impl_->blackboard_->get("health_ratio", health);
            (void)impl_->blackboard_->get("retreat_threshold", threshold);
        }
        return (threshold > 0.0F && health <= threshold) ? BT::NodeStatus::SUCCESS : BT::NodeStatus::FAILURE;
    });

    factory_.registerSimpleCondition("ShouldFlank", [this](BT::TreeNode&) -> BT::NodeStatus {
        bool wantsFlank = false;
        if (impl_->blackboard_) {
            (void)impl_->blackboard_->get("wants_flank", wantsFlank);
        }
        return wantsFlank ? BT::NodeStatus::SUCCESS : BT::NodeStatus::FAILURE;
    });

    factory_.registerSimpleAction("ReturnToSpawnAction", [this](BT::TreeNode&) -> BT::NodeStatus {
        if (impl_->blackboard_) {
            impl_->blackboard_->set("chosen_action", std::string("ReturnToSpawn"));
        }
        return BT::NodeStatus::SUCCESS;
    });

    factory_.registerSimpleAction("TacticalFlankAction", [this](BT::TreeNode&) -> BT::NodeStatus {
        if (impl_->blackboard_) {
            impl_->blackboard_->set("chosen_action", std::string("Flank"));
        }
        return BT::NodeStatus::SUCCESS;
    });

    factory_.registerSimpleAction("PursueAndAttackAction", [this](BT::TreeNode&) -> BT::NodeStatus {
        if (impl_->blackboard_) {
            impl_->blackboard_->set("chosen_action", std::string("CombatEngage"));
        }
        return BT::NodeStatus::SUCCESS;
    });

    factory_.registerSimpleAction("PatrolIdleAction", [this](BT::TreeNode&) -> BT::NodeStatus {
        if (impl_->blackboard_) {
            impl_->blackboard_->set("chosen_action", std::string("PatrolIdle"));
        }
        return BT::NodeStatus::SUCCESS;
    });

    // Nós Neurais de Condição
    factory_.registerSimpleCondition("IsPlayerVulnerable", [this](BT::TreeNode& node) -> BT::NodeStatus {
        float threshold = 0.5F;
        (void)node.getInput("threshold", threshold);
        float currentVuln = 0.0F;
        if (impl_->blackboard_) {
            (void)impl_->blackboard_->get("vulnerability_score", currentVuln);
        }
        return (currentVuln >= threshold) ? BT::NodeStatus::SUCCESS : BT::NodeStatus::FAILURE;
    }, {BT::InputPort<float>("threshold", 0.5F, "Limite de vulnerabilidade neural")});

    factory_.registerSimpleCondition("IsThreatHigh", [this](BT::TreeNode& node) -> BT::NodeStatus {
        float threshold = 0.6F;
        (void)node.getInput("threshold", threshold);
        float currentThreat = 0.0F;
        if (impl_->blackboard_) {
            (void)impl_->blackboard_->get("threat_score", currentThreat);
        }
        return (currentThreat >= threshold) ? BT::NodeStatus::SUCCESS : BT::NodeStatus::FAILURE;
    }, {BT::InputPort<float>("threshold", 0.6F, "Limite de ameaca neural")});

    factory_.registerSimpleCondition("PolicySuggests", [this](BT::TreeNode& node) -> BT::NodeStatus {
        std::string expectedAction;
        if (!node.getInput("action", expectedAction)) {
            return BT::NodeStatus::FAILURE;
        }
        std::string currentPolicyAction;
        if (impl_->blackboard_) {
            (void)impl_->blackboard_->get("policy_action", currentPolicyAction);
        }
        return (currentPolicyAction == expectedAction) ? BT::NodeStatus::SUCCESS : BT::NodeStatus::FAILURE;
    }, {BT::InputPort<std::string>("action", "Nome da acao tatica recomendada")});

    // Nós Neurais de Ação
    factory_.registerSimpleAction("ExploitOpeningAction", [this](BT::TreeNode&) -> BT::NodeStatus {
        if (impl_->blackboard_) {
            impl_->blackboard_->set("chosen_action", std::string("ExploitOpening"));
        }
        return BT::NodeStatus::SUCCESS;
    });

    factory_.registerSimpleAction("PredictiveInterceptAction", [this](BT::TreeNode&) -> BT::NodeStatus {
        if (impl_->blackboard_) {
            impl_->blackboard_->set("chosen_action", std::string("PredictiveIntercept"));
        }
        return BT::NodeStatus::SUCCESS;
    });

    factory_.registerSimpleAction("EvadeThreatAction", [this](BT::TreeNode&) -> BT::NodeStatus {
        if (impl_->blackboard_) {
            impl_->blackboard_->set("chosen_action", std::string("EvadeThreat"));
        }
        return BT::NodeStatus::SUCCESS;
    });

    factory_.registerSimpleAction("TakeCoverAction", [this](BT::TreeNode&) -> BT::NodeStatus {
        if (impl_->blackboard_) {
            impl_->blackboard_->set("chosen_action", std::string("TakeCover"));
        }
        return BT::NodeStatus::SUCCESS;
    });

    factory_.registerSimpleAction("HesitateAction", [this](BT::TreeNode& node) -> BT::NodeStatus {
        float duration = 0.4F;
        (void)node.getInput("duration", duration);
        if (impl_->blackboard_) {
            impl_->blackboard_->set("chosen_action", std::string("Hesitate"));
            impl_->blackboard_->set("hesitate_duration", duration);
        }
        return BT::NodeStatus::SUCCESS;
    }, {BT::InputPort<float>("duration", 0.4F, "Duracao da hesitacao em segundos")});
}

bool BehaviorTreeBotAi::buildTree(std::string_view xml, std::string sourceDescription) {
    try {
        auto newBlackboard = BT::Blackboard::create();
        newBlackboard->set<float>("dist_from_spawn", 0.0F);
        newBlackboard->set<float>("max_leash", config_.maxLeashDistance);
        newBlackboard->set<bool>("player_detected", false);
        newBlackboard->set<float>("health_ratio", healthRatio_);
        newBlackboard->set<float>("retreat_threshold", config_.retreatHealthRatio);
        newBlackboard->set<bool>("wants_flank", (config_.combatTactic == CombatTactic::Flank));
        newBlackboard->set<std::string>("chosen_action", "PatrolIdle");

        // Blackboard Neural
        newBlackboard->set<float>("vulnerability_score", 0.0F);
        newBlackboard->set<float>("threat_score", 0.0F);
        newBlackboard->set<std::string>("policy_action", "");
        newBlackboard->set<float>("motion_confidence", 0.5F);
        newBlackboard->set<float>("predicted_player_x", 0.0F);
        newBlackboard->set<float>("predicted_player_y", 0.0F);
        newBlackboard->set<float>("predicted_player_z", 0.0F);

        auto newTree = impl_->factory_.createTreeFromText(std::string(xml), newBlackboard);
        impl_->tree_ = std::move(newTree);
        impl_->blackboard_ = std::move(newBlackboard);
        currentTreeXml_ = std::string(xml);
        currentTreeSource_ = std::move(sourceDescription);
        return true;
    } catch (const std::exception& e) {
        core::logError(std::string("BehaviorTreeBotAi::buildTree erro ao analisar XML: ") + e.what());
        return false;
    } catch (...) {
        core::logError("BehaviorTreeBotAi::buildTree erro desconhecido ao analisar XML");
        return false;
    }
}


SteeringOutput BehaviorTreeBotAi::tick(
    const physics::Vector3& currentPos,
    float currentYaw,
    const physics::Vector3& targetPos,
    const physics::Vector3& targetForward,
    float dt,
    const physics::Vector3& spawnOrigin,
    const std::function<bool(const physics::Vector3&, const physics::Vector3&)>& hasLineOfSight) {

    if (defeated_) {
        return {{0.0F, 0.0F, 0.0F}, currentYaw, false};
    }

    if (engagedFromDamageTimer_ > 0.0F) {
        engagedFromDamageTimer_ = std::max(0.0F, engagedFromDamageTimer_ - dt);
    }

    const float distToTarget = currentPos.distance(targetPos);
    const float distFromSpawn = currentPos.distance(spawnOrigin);

    // Atualiza sensores de visão e audição
    visionCone_.origin = {currentPos.x, currentPos.y + 1.2F, currentPos.z};
    visionCone_.forward = {std::sin(currentYaw), 0.0F, std::cos(currentYaw)};
    hearingSensor_.origin = currentPos;

    const float proximityAggroRadius = std::max(7.5F, config_.detectionRange * 0.45F);
    const bool inCloseProximity = (distToTarget <= proximityAggroRadius);
    const bool canSee = (distToTarget <= config_.detectionRange) && visionCone_.canSee(targetPos, hasLineOfSight);
    const bool playerDetected = canSee || inCloseProximity || (engagedFromDamageTimer_ > 0.0F);

    // Sincroniza Blackboard para a árvore
    impl_->blackboard_->set<float>("dist_from_spawn", distFromSpawn);
    impl_->blackboard_->set<float>("max_leash", config_.maxLeashDistance);
    impl_->blackboard_->set<bool>("player_detected", playerDetected);
    impl_->blackboard_->set<float>("health_ratio", healthRatio_);
    impl_->blackboard_->set<float>("retreat_threshold", config_.retreatHealthRatio);
    impl_->blackboard_->set<bool>("wants_flank", (config_.combatTactic == CombatTactic::Flank));

    // Variáveis neurais adaptativas
    impl_->blackboard_->set<float>("vulnerability_score", vulnerability_);
    impl_->blackboard_->set<float>("threat_score", threat_);
    impl_->blackboard_->set<std::string>("policy_action", policyAction_);
    impl_->blackboard_->set<float>("motion_confidence", motionConfidence_);
    impl_->blackboard_->set<float>("predicted_player_x", predictedPlayerPos_.x);
    impl_->blackboard_->set<float>("predicted_player_y", predictedPlayerPos_.y);
    impl_->blackboard_->set<float>("predicted_player_z", predictedPlayerPos_.z);

    // Executa ciclo de decisão da Árvore de Comportamento BehaviorTree.CPP
    impl_->tree_.tickOnce();

    std::string chosenAction;
    if (impl_->blackboard_->get("chosen_action", chosenAction)) {
        activeAction_ = chosenAction;
    }

    // Geração do comando de locomoção com base na ação selecionada pela árvore
    if (activeAction_ == "ReturnToSpawn") {
        if (distFromSpawn <= 1.5F) {
            return SteeringBehaviors::arrive(currentPos, spawnOrigin, config_.maxSpeed * 0.3F, 1.5F, 0.2F);
        }
        return SteeringBehaviors::arrive(currentPos, spawnOrigin, config_.maxSpeed, 4.0F, 0.5F);
    }

    if (activeAction_ == "Flank") {
        return SteeringBehaviors::flank(
            currentPos, targetPos, targetForward, config_.flankPreference, config_.engageDistance * 1.5F, config_.maxSpeed);
    }

    if (activeAction_ == "ExploitOpening") {
        // Investida rápida acelerada para explorar a abertura / vulnerabilidade do jogador
        return SteeringBehaviors::arrive(
            currentPos, targetPos, config_.maxSpeed * 1.3F, 2.0F, config_.engageDistance * 0.7F);
    }

    if (activeAction_ == "PredictiveIntercept") {
        // Intercepta a rota futura antecipada pelas redes neurais cinemáticas
        physics::Vector3 interceptGoal = (motionConfidence_ >= 0.25F && predictedPlayerPos_.lengthSquared() > 0.01F)
            ? predictedPlayerPos_
            : targetPos;
        return SteeringBehaviors::arrive(
            currentPos, interceptGoal, config_.maxSpeed * 1.1F, 3.5F, config_.engageDistance);
    }

    if (activeAction_ == "EvadeThreat") {
        // Esquiva / recuo urgente quando a ameaça está alta
        return SteeringBehaviors::flee(currentPos, targetPos, config_.maxSpeed * 1.25F);
    }

    if (activeAction_ == "TakeCover") {
        // Busca refúgio ou cobertura defensiva
        return SteeringBehaviors::arrive(currentPos, spawnOrigin, config_.maxSpeed, 3.0F, 0.5F);
    }

    if (activeAction_ == "Hesitate") {
        // Simulação de erro humano / hesitação intencional controlada
        return SteeringBehaviors::wander(currentPos, currentYaw, 0.5F, 1.0F, rng_, config_.maxSpeed * 0.2F);
    }

    if (activeAction_ == "CombatEngage") {
        SteeringOutput output;
        if (config_.combatTactic == CombatTactic::RangedKeepDistance) {
            if (distToTarget < config_.rangedPreferredMin) {
                output = SteeringBehaviors::flee(currentPos, targetPos, config_.maxSpeed);
            } else if (distToTarget > config_.rangedPreferredMax) {
                const float targetDist = (config_.rangedPreferredMin + config_.rangedPreferredMax) * 0.5F;
                output = SteeringBehaviors::arrive(currentPos, targetPos, config_.maxSpeed, 6.0F, targetDist);
            } else {
                const physics::Vector3 dir = targetPos - currentPos;
                const float yaw = std::atan2(dir.x, dir.z);
                output = {{0.0F, 0.0F, 0.0F}, yaw, true};
            }
        } else {
            output = SteeringBehaviors::arrive(currentPos, targetPos, config_.maxSpeed, 4.0F, config_.engageDistance);
        }

        // Esquiva lateral rítmica (Combat Strafing)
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

    // Default: "PatrolIdle"
    return SteeringBehaviors::wander(currentPos, currentYaw, 1.5F, 3.0F, rng_, config_.maxSpeed * 0.35F);
}

} // namespace nimbo::ai
