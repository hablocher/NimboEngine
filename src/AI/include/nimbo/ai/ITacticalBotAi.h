#pragma once

#include "nimbo/ai/AiStateMachine.h"
#include "nimbo/ai/TacticalBotConfig.h"
#include "nimbo/physics/Physics.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace nimbo::ai {

/**
 * @brief Contrato substituível de decisão e locomoção de bots.
 * A aplicação pode trocar FSM e BehaviorTree sem alterar o gameplay.
 * @see https://en.wikipedia.org/wiki/Finite-state_machine
 */
class ITacticalBotAi {
public:
    virtual ~ITacticalBotAi() = default;
    /// Retorna configuração somente leitura.
    virtual const TacticalBotConfig& config() const noexcept = 0;
    /// Retorna configuração mutável para ajustar perfis em runtime.
    virtual TacticalBotConfig& config() noexcept = 0;
    /// Retorna o estado tático atual.
    virtual AiState state() const noexcept = 0;
    /// Seleciona o backend de decisão.
    virtual void setBackend(AiBackendKind backend) = 0;
    /// Atualiza a saúde percentual usada por decisões defensivas.
    virtual void setHealthRatio(float ratio) = 0;
    /// Notifica dano causado pelo jogador e pode forçar engajamento.
    virtual void onDamagedByPlayer(const physics::Vector3& position) = 0;
    /// Recebe pedido de socorro de outro bot.
    virtual void receiveCallForHelp(const physics::Vector3& position) = 0;
    /// Define callback para propagar pedidos de socorro.
    virtual void setCallForHelpCallback(std::function<void(const physics::Vector3&)> callback) = 0;
    /// Indica se a distância permite disparo.
    virtual bool canShoot(float distance) const noexcept = 0;
    /// Executa um passo de decisão e retorna velocidade/direção de locomoção.
    virtual SteeringOutput tick(const physics::Vector3& position, float yaw, const physics::Vector3& target,
                                const physics::Vector3& targetForward, float dt, const physics::Vector3& origin,
                                const std::function<bool(const physics::Vector3&, const physics::Vector3&)>& visibility = nullptr) = 0;
    /// Injeta avaliação neural opcional na decisão atual.
    virtual void setNeuralEvaluation(float vulnerability, float threat, const physics::Vector3& predictedPosition,
                                     std::string_view action, float confidence = 0.5F) = 0;
    /// Carrega uma árvore de comportamento de arquivo, se suportado.
    virtual bool loadBehaviorTreeFile(const std::string& path) { (void)path; return false; }
    /// Instala uma árvore de comportamento em memória, se suportado.
    virtual bool setBehaviorTreeXml(std::string_view xml) { (void)xml; return false; }
};

// Cria a implementação padrão de IA tática com semente determinística.
std::unique_ptr<ITacticalBotAi> createDefaultTacticalBotAi(TacticalBotConfig config, std::uint64_t seed);

} // namespace nimbo::ai
