/**
 * @file
 * @brief Rede neural feedforward, retropropagação e otimizador Adam em C++.
 * @see https://www.deeplearningbook.org/
 */
#include "nimbo/ai/neural/NeuralNetwork.h"

#include <algorithm>
#include <iomanip>
#include <sstream>

namespace nimbo::ai::neural {

float NeuralNetwork::activateScalar(float x, Activation act) {
    switch (act) {
        case Activation::ReLU:
            return std::max(0.0F, x);
        case Activation::LeakyReLU:
            return x > 0.0F ? x : 0.01F * x;
        case Activation::Tanh:
            return std::tanh(x);
        case Activation::Sigmoid: {
            const float clamped = std::clamp(x, -25.0F, 25.0F);
            return 1.0F / (1.0F + std::exp(-clamped));
        }
        case Activation::Linear:
        case Activation::Softmax:
        default:
            return x;
    }
}

float NeuralNetwork::activateDerivative(float z, float a, Activation act) {
    switch (act) {
        case Activation::ReLU:
            return z > 0.0F ? 1.0F : 0.0F;
        case Activation::LeakyReLU:
            return z > 0.0F ? 1.0F : 0.01F;
        case Activation::Tanh:
            return 1.0F - (a * a);
        case Activation::Sigmoid:
            return a * (1.0F - a);
        case Activation::Linear:
        case Activation::Softmax:
        default:
            return 1.0F;
    }
}

void NeuralNetwork::applyActivation(Eigen::VectorXf& vec, Activation act) const {
    if (act == Activation::Softmax) {
        // Subtrair o máximo estabiliza o softmax sem alterar as probabilidades.
        const float maxVal = vec.maxCoeff();
        float sum = 0.0F;
        for (Eigen::Index i = 0; i < vec.size(); ++i) {
            vec[i] = std::exp(vec[i] - maxVal);
            sum += vec[i];
        }
        const float invSum = (sum > 1e-12F) ? (1.0F / sum) : 1.0F;
        vec *= invSum;
        return;
    }

    for (Eigen::Index i = 0; i < vec.size(); ++i) {
        vec[i] = activateScalar(vec[i], act);
    }
}

void NeuralNetwork::applyActivationDerivative(
    const Eigen::VectorXf& z,
    const Eigen::VectorXf& a,
    Activation act,
    Eigen::VectorXf& delta) const {
    for (Eigen::Index i = 0; i < delta.size(); ++i) {
        delta[i] *= activateDerivative(z[i], a[i], act);
    }
}

NeuralNetwork::NeuralNetwork(
    const std::vector<std::size_t>& layerSizes,
    Activation hiddenActivation,
    Activation outputActivation,
    DeterministicRng* rng)
    : layerSizes_(layerSizes),
      hiddenActivation_(hiddenActivation),
      outputActivation_(outputActivation) {

    if (layerSizes_.size() < 2) {
        return;
    }

    DeterministicRng localRng(0x9E3779B97F4A7C15ULL);
    DeterministicRng& activeRng = (rng != nullptr) ? *rng : localRng;

    const std::size_t numLayerTransitions = layerSizes_.size() - 1;
    weights_.resize(numLayerTransitions);
    biases_.resize(numLayerTransitions);
    mWeights_.resize(numLayerTransitions);
    mBiases_.resize(numLayerTransitions);
    vWeights_.resize(numLayerTransitions);
    vBiases_.resize(numLayerTransitions);

    // Buffers de ativações (aBuffers_[0] guarda a entrada)
    aBuffers_.resize(layerSizes_.size());
    zBuffers_.resize(numLayerTransitions);

    for (std::size_t l = 0; l < numLayerTransitions; ++l) {
        const auto inDim = static_cast<Eigen::Index>(layerSizes_[l]);
        const auto outDim = static_cast<Eigen::Index>(layerSizes_[l + 1]);

        weights_[l] = Eigen::MatrixXf(outDim, inDim);
        biases_[l] = Eigen::VectorXf::Zero(outDim);
        mWeights_[l] = Eigen::MatrixXf::Zero(outDim, inDim);
        mBiases_[l] = Eigen::VectorXf::Zero(outDim);
        vWeights_[l] = Eigen::MatrixXf::Zero(outDim, inDim);
        vBiases_[l] = Eigen::VectorXf::Zero(outDim);

        zBuffers_[l] = Eigen::VectorXf::Zero(outDim);
        aBuffers_[l] = Eigen::VectorXf::Zero(inDim);

        // Inicialização He para ReLU/LeakyReLU, Xavier/Glorot para os demais
        const bool isHe = (l + 1 < numLayerTransitions && (hiddenActivation_ == Activation::ReLU || hiddenActivation_ == Activation::LeakyReLU));
        const float stdDev = isHe
            ? std::sqrt(2.0F / static_cast<float>(inDim))
            : std::sqrt(2.0F / static_cast<float>(inDim + outDim));

        for (Eigen::Index r = 0; r < outDim; ++r) {
            for (Eigen::Index c = 0; c < inDim; ++c) {
                // Box-Muller transform para distribuição normal a partir de números pseudo-aleatórios uniformes
                const float u1 = std::max(1e-7F, activeRng.nextFloat());
                const float u2 = activeRng.nextFloat();
                const float normalVal = std::sqrt(-2.0F * std::log(u1)) * std::cos(6.2831853F * u2);
                weights_[l](r, c) = normalVal * stdDev;
            }
        }
    }
    aBuffers_.back() = Eigen::VectorXf::Zero(static_cast<Eigen::Index>(layerSizes_.back()));
}

const Eigen::VectorXf& NeuralNetwork::forward(const Eigen::VectorXf& input) {
    if (weights_.empty()) {
        static const Eigen::VectorXf emptyVec;
        return emptyVec;
    }

    aBuffers_[0] = input;
    const std::size_t numLayerTransitions = weights_.size();

    for (std::size_t l = 0; l < numLayerTransitions; ++l) {
        zBuffers_[l] = (weights_[l] * aBuffers_[l]) + biases_[l];
        aBuffers_[l + 1] = zBuffers_[l];
        const Activation act = (l == numLayerTransitions - 1) ? outputActivation_ : hiddenActivation_;
        applyActivation(aBuffers_[l + 1], act);
    }

    return aBuffers_.back();
}

float NeuralNetwork::trainStep(
    const Eigen::VectorXf& input,
    const Eigen::VectorXf& target,
    const TrainConfig& cfg) {

    std::vector<Eigen::VectorXf> inputs{input};
    std::vector<Eigen::VectorXf> targets{target};
    return trainBatch(inputs, targets, cfg);
}

float NeuralNetwork::trainBatch(
    const std::vector<Eigen::VectorXf>& inputs,
    const std::vector<Eigen::VectorXf>& targets,
    const TrainConfig& cfg) {

    if (inputs.empty() || inputs.size() != targets.size() || weights_.empty()) {
        return 0.0F;
    }

    const std::size_t batchSize = inputs.size();
    const std::size_t numLayers = weights_.size();

    // Acumuladores de gradiente para pesos e vieses
    std::vector<Eigen::MatrixXf> gradW(numLayers);
    std::vector<Eigen::VectorXf> gradB(numLayers);
    for (std::size_t l = 0; l < numLayers; ++l) {
        gradW[l] = Eigen::MatrixXf::Zero(weights_[l].rows(), weights_[l].cols());
        gradB[l] = Eigen::VectorXf::Zero(biases_[l].rows());
    }

    float totalLoss = 0.0F;
    std::vector<Eigen::VectorXf> deltas(numLayers);

    for (std::size_t b = 0; b < batchSize; ++b) {
        const Eigen::VectorXf& pred = forward(inputs[b]);
        const Eigen::VectorXf& tgt = targets[b];

        // 1. Cálculo da perda e gradiente da camada de saída
        const std::size_t lastIdx = numLayers - 1;
        deltas[lastIdx] = pred - tgt;

        float sampleLoss = 0.0F;
        if (cfg.loss == LossType::MeanSquaredError) {
            sampleLoss = 0.5F * (pred - tgt).squaredNorm();
            if (outputActivation_ != Activation::Linear && outputActivation_ != Activation::Softmax) {
                applyActivationDerivative(zBuffers_[lastIdx], pred, outputActivation_, deltas[lastIdx]);
            }
        } else if (cfg.loss == LossType::CrossEntropy || cfg.loss == LossType::BinaryCrossEntropy) {
            for (Eigen::Index i = 0; i < pred.size(); ++i) {
                const float p = std::clamp(pred[i], 1e-7F, 1.0F - 1e-7F);
                sampleLoss -= tgt[i] * std::log(p);
                if (cfg.loss == LossType::BinaryCrossEntropy) {
                    sampleLoss -= (1.0F - tgt[i]) * std::log(1.0F - p);
                }
            }
            // Se saída não for Softmax ou Sigmoid canônica com CrossEntropy, aplica a derivada da ativação
            if (outputActivation_ != Activation::Softmax && outputActivation_ != Activation::Sigmoid) {
                applyActivationDerivative(zBuffers_[lastIdx], pred, outputActivation_, deltas[lastIdx]);
            }
        }
        totalLoss += sampleLoss;

        // 2. Backpropagation nas camadas ocultas
        for (std::size_t l = lastIdx; l > 0; --l) {
            deltas[l - 1] = weights_[l].transpose() * deltas[l];
            applyActivationDerivative(zBuffers_[l - 1], aBuffers_[l], hiddenActivation_, deltas[l - 1]);
        }

        // 3. Acumula gradientes do exemplo
        for (std::size_t l = 0; l < numLayers; ++l) {
            gradW[l] += deltas[l] * aBuffers_[l].transpose();
            gradB[l] += deltas[l];
        }
    }

    // Normaliza os gradientes pelo tamanho do lote
    const float invBatch = 1.0F / static_cast<float>(batchSize);
    float totalGradNormSq = 0.0F;
    for (std::size_t l = 0; l < numLayers; ++l) {
        gradW[l] *= invBatch;
        gradB[l] *= invBatch;
        totalGradNormSq += gradW[l].squaredNorm() + gradB[l].squaredNorm();
    }

    // 4. Gradient Clipping por norma L2 global
    const float gradNorm = std::sqrt(totalGradNormSq);
    if (cfg.gradientClip > 0.0F && gradNorm > cfg.gradientClip) {
        const float scale = cfg.gradientClip / (gradNorm + 1e-8F);
        for (std::size_t l = 0; l < numLayers; ++l) {
            gradW[l] *= scale;
            gradB[l] *= scale;
        }
    }

    // 5. Atualização via Otimizador (SGD com Momentum ou Adam)
    trainStepCounter_++;
    const float lr = cfg.learningRate;
    const float wd = cfg.weightDecay;

    for (std::size_t l = 0; l < numLayers; ++l) {
        if (cfg.optimizer == OptimizerType::Adam) {
            // Decaimento de momentum de primeiro e segundo momentos
            mWeights_[l] = cfg.beta1 * mWeights_[l] + (1.0F - cfg.beta1) * gradW[l];
            mBiases_[l] = cfg.beta1 * mBiases_[l] + (1.0F - cfg.beta1) * gradB[l];

            vWeights_[l] = cfg.beta2 * vWeights_[l] + (1.0F - cfg.beta2) * gradW[l].cwiseProduct(gradW[l]);
            vBiases_[l] = cfg.beta2 * vBiases_[l] + (1.0F - cfg.beta2) * gradB[l].cwiseProduct(gradB[l]);

            // Correção de viés
            const float beta1T = std::pow(cfg.beta1, static_cast<float>(trainStepCounter_));
            const float beta2T = std::pow(cfg.beta2, static_cast<float>(trainStepCounter_));
            const float corr1 = 1.0F - beta1T;
            const float corr2 = 1.0F - beta2T;

            for (Eigen::Index r = 0; r < weights_[l].rows(); ++r) {
                for (Eigen::Index c = 0; c < weights_[l].cols(); ++c) {
                    const float mHat = mWeights_[l](r, c) / corr1;
                    const float vHat = vWeights_[l](r, c) / corr2;
                    const float step = lr * (mHat / (std::sqrt(vHat) + cfg.epsilon) + wd * weights_[l](r, c));
                    weights_[l](r, c) -= step;
                }
                const float mHatB = mBiases_[l](r) / corr1;
                const float vHatB = vBiases_[l](r) / corr2;
                biases_[l](r) -= lr * (mHatB / (std::sqrt(vHatB) + cfg.epsilon));
            }
        } else {
            // SGD com momentum clássico
            mWeights_[l] = cfg.momentum * mWeights_[l] + gradW[l];
            mBiases_[l] = cfg.momentum * mBiases_[l] + gradB[l];

            weights_[l] -= lr * (mWeights_[l] + wd * weights_[l]);
            biases_[l] -= lr * mBiases_[l];
        }
    }

    return totalLoss * invBatch;
}

std::string NeuralNetwork::serialize() const {
    std::ostringstream ss;
    ss << std::setprecision(8);
    ss << "NIMBO_NN v1\n";
    ss << "num_layers " << layerSizes_.size() << "\n";
    ss << "layers ";
    for (std::size_t i = 0; i < layerSizes_.size(); ++i) {
        ss << layerSizes_[i] << (i + 1 < layerSizes_.size() ? " " : "\n");
    }
    ss << "hidden_act " << static_cast<int>(hiddenActivation_) << "\n";
    ss << "output_act " << static_cast<int>(outputActivation_) << "\n";

    for (std::size_t l = 0; l < weights_.size(); ++l) {
        ss << "layer_" << l << "_weights\n";
        for (Eigen::Index r = 0; r < weights_[l].rows(); ++r) {
            for (Eigen::Index c = 0; c < weights_[l].cols(); ++c) {
                ss << weights_[l](r, c) << " ";
            }
            ss << "\n";
        }
        ss << "layer_" << l << "_biases\n";
        for (Eigen::Index r = 0; r < biases_[l].size(); ++r) {
            ss << biases_[l](r) << " ";
        }
        ss << "\n";
    }
    return ss.str();
}

bool NeuralNetwork::deserialize(std::string_view data) {
    if (data.empty()) {
        return false;
    }

    std::istringstream ss{std::string(data)};
    std::string token;
    ss >> token;
    if (token != "NIMBO_NN") {
        return false;
    }
    std::string version;
    ss >> version;
    if (version != "v1") {
        return false;
    }

    std::size_t numLayers = 0;
    std::string key;
    while (ss >> key) {
        if (key == "num_layers") {
            ss >> numLayers;
        } else if (key == "layers") {
            layerSizes_.resize(numLayers);
            for (std::size_t i = 0; i < numLayers; ++i) {
                ss >> layerSizes_[i];
            }
        } else if (key == "hidden_act") {
            int val = 0;
            ss >> val;
            hiddenActivation_ = static_cast<Activation>(val);
        } else if (key == "output_act") {
            int val = 0;
            ss >> val;
            outputActivation_ = static_cast<Activation>(val);
            break;
        }
    }

    if (layerSizes_.size() < 2) {
        return false;
    }

    const std::size_t numTransitions = layerSizes_.size() - 1;
    weights_.resize(numTransitions);
    biases_.resize(numTransitions);
    mWeights_.resize(numTransitions);
    mBiases_.resize(numTransitions);
    vWeights_.resize(numTransitions);
    vBiases_.resize(numTransitions);
    aBuffers_.resize(layerSizes_.size());
    zBuffers_.resize(numTransitions);

    for (std::size_t l = 0; l < numTransitions; ++l) {
        const auto inDim = static_cast<Eigen::Index>(layerSizes_[l]);
        const auto outDim = static_cast<Eigen::Index>(layerSizes_[l + 1]);

        weights_[l] = Eigen::MatrixXf(outDim, inDim);
        biases_[l] = Eigen::VectorXf(outDim);
        mWeights_[l] = Eigen::MatrixXf::Zero(outDim, inDim);
        mBiases_[l] = Eigen::VectorXf::Zero(outDim);
        vWeights_[l] = Eigen::MatrixXf::Zero(outDim, inDim);
        vBiases_[l] = Eigen::VectorXf::Zero(outDim);
        zBuffers_[l] = Eigen::VectorXf::Zero(outDim);
        aBuffers_[l] = Eigen::VectorXf::Zero(inDim);

        std::string tag;
        ss >> tag; // "layer_X_weights"
        for (Eigen::Index r = 0; r < outDim; ++r) {
            for (Eigen::Index c = 0; c < inDim; ++c) {
                if (!(ss >> weights_[l](r, c))) {
                    return false;
                }
            }
        }
        ss >> tag; // "layer_X_biases"
        for (Eigen::Index r = 0; r < outDim; ++r) {
            if (!(ss >> biases_[l](r))) {
                return false;
            }
        }
    }
    aBuffers_.back() = Eigen::VectorXf::Zero(static_cast<Eigen::Index>(layerSizes_.back()));

    return true;
}

} // namespace nimbo::ai::neural
