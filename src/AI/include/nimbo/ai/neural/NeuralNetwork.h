#pragma once

#include "nimbo/ai/DeterministicRng.h"

#include <Eigen/Dense>

#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace nimbo::ai::neural {

/**
 * @brief Funções de ativação suportadas pelas camadas neurais.
 */
enum class Activation {
    ReLU,
    LeakyReLU,
    Tanh,
    Sigmoid,
    Linear,
    Softmax
};

/**
 * @brief Tipos de otimizador para atualização dos gradientes.
 */
enum class OptimizerType {
    SGD,      ///< Gradiente descendente estocástico com momentum
    Adam      ///< Adaptive Moment Estimation
};

/**
 * @brief Funções de custo/perda.
 */
enum class LossType {
    MeanSquaredError,
    BinaryCrossEntropy,
    CrossEntropy
};

/**
 * @brief Hiperparâmetros de treinamento da rede neural.
 */
struct TrainConfig {
    float learningRate{0.005F};
    float momentum{0.9F};           ///< Usado se OptimizerType::SGD
    float beta1{0.9F};              ///< Usado se OptimizerType::Adam
    float beta2{0.999F};            ///< Usado se OptimizerType::Adam
    float epsilon{1e-8F};
    float weightDecay{1e-4F};       ///< Regularização L2
    float gradientClip{5.0F};       ///< Limite máximo de norma para corte de gradiente
    OptimizerType optimizer{OptimizerType::Adam};
    LossType loss{LossType::MeanSquaredError};
};

/**
 * @brief Implementação moderna, compacta e eficiente de Multi-Layer Perceptron (MLP) baseada em Eigen.
 * Totalmente agnóstica e otimizada para inferência rápida e treino online contínuo em tempo de jogo.
 */
class NeuralNetwork {
public:
    NeuralNetwork() = default;

    /**
     * @brief Cria uma rede neural com topologia e ativações especificadas.
     * @param layerSizes Lista com as dimensões [entradas, oculta_1, ..., saidas].
     * @param hiddenActivation Ativação para camadas ocultas (padrão: LeakyReLU).
     * @param outputActivation Ativação para a camada de saída (padrão: Linear).
     * @param rng Gerador determinístico para inicialização Xavier/He dos pesos.
     */
    NeuralNetwork(
        const std::vector<std::size_t>& layerSizes,
        Activation hiddenActivation = Activation::LeakyReLU,
        Activation outputActivation = Activation::Linear,
        DeterministicRng* rng = nullptr);

    /**
     * @brief Executa a inferência direta (forward pass) sem alocações dinâmicas no hot path.
     * @param input Vetor de características de entrada.
     * @return Vetor de ativações da camada final de saída.
     */
    [[nodiscard]] const Eigen::VectorXf& forward(const Eigen::VectorXf& input);

    /**
     * @brief Executa um passo de treino supervisionado (forward + backpropagation + optimizer update).
     * @param input Entrada observada.
     * @param target Rótulo ou alvo esperado.
     * @param cfg Hiperparâmetros de treino.
     * @return Valor da perda calculada para esta amostra.
     */
    float trainStep(const Eigen::VectorXf& input, const Eigen::VectorXf& target, const TrainConfig& cfg);

    /**
     * @brief Treina um mini-batch de amostras acumulando os gradientes.
     * @param inputs Lote de entradas.
     * @param targets Lote de saídas esperadas.
     * @param cfg Hiperparâmetros de treino.
     * @return Perda média do lote.
     */
    float trainBatch(
        const std::vector<Eigen::VectorXf>& inputs,
        const std::vector<Eigen::VectorXf>& targets,
        const TrainConfig& cfg);

    /**
     * @brief Retorna as dimensões da topologia [in, h1, ..., out].
     */
    [[nodiscard]] const std::vector<std::size_t>& layerSizes() const noexcept {
        return layerSizes_;
    }

    [[nodiscard]] std::size_t inputSize() const noexcept {
        return layerSizes_.empty() ? 0 : layerSizes_.front();
    }

    [[nodiscard]] std::size_t outputSize() const noexcept {
        return layerSizes_.empty() ? 0 : layerSizes_.back();
    }

    [[nodiscard]] std::size_t numLayers() const noexcept {
        return weights_.size();
    }

    [[nodiscard]] Activation hiddenActivation() const noexcept {
        return hiddenActivation_;
    }

    [[nodiscard]] Activation outputActivation() const noexcept {
        return outputActivation_;
    }

    /**
     * @brief Serializa toda a estrutura e pesos da rede em formato texto versionado.
     */
    [[nodiscard]] std::string serialize() const;

    /**
     * @brief Reconstrói a rede a partir de uma representação de texto serializada.
     * @return true se o formato for válido e compatível.
     */
    bool deserialize(std::string_view data);

    /**
     * @brief Acesso aos pesos de uma camada específica (útil para testes de gradiente numérico).
     */
    [[nodiscard]] const Eigen::MatrixXf& layerWeights(std::size_t idx) const {
        return weights_[idx];
    }
    [[nodiscard]] Eigen::MatrixXf& layerWeights(std::size_t idx) {
        return weights_[idx];
    }

    [[nodiscard]] const Eigen::VectorXf& layerBiases(std::size_t idx) const {
        return biases_[idx];
    }
    [[nodiscard]] Eigen::VectorXf& layerBiases(std::size_t idx) {
        return biases_[idx];
    }

    /**
     * @brief Aplica função de ativação escalar.
     */
    static float activateScalar(float x, Activation act);

    /**
     * @brief Derivada da ativação escalar dado x (ou a ativação já calculada).
     */
    static float activateDerivative(float z, float a, Activation act);

private:
    void applyActivation(Eigen::VectorXf& vec, Activation act) const;
    void applyActivationDerivative(const Eigen::VectorXf& z, const Eigen::VectorXf& a, Activation act, Eigen::VectorXf& delta) const;

    std::vector<std::size_t> layerSizes_{};
    Activation hiddenActivation_{Activation::LeakyReLU};
    Activation outputActivation_{Activation::Linear};

    // Parâmetros do modelo: weights_[l] tem shape (layerSizes[l+1], layerSizes[l])
    std::vector<Eigen::MatrixXf> weights_{};
    std::vector<Eigen::VectorXf> biases_{};

    // Buffers pré-alocados para reutilização rápida sem malloc no forward e backward
    mutable std::vector<Eigen::VectorXf> zBuffers_{}; // pré-ativações
    mutable std::vector<Eigen::VectorXf> aBuffers_{}; // pós-ativações

    // Estado do otimizador (Momentum / Adam)
    std::vector<Eigen::MatrixXf> mWeights_{};
    std::vector<Eigen::VectorXf> mBiases_{};
    std::vector<Eigen::MatrixXf> vWeights_{};
    std::vector<Eigen::VectorXf> vBiases_{};
    std::uint64_t trainStepCounter_{0};
};

} // namespace nimbo::ai::neural
