#pragma once

#include "nimbo/ai/DeterministicRng.h"

#include <Eigen/Dense>

#include <cstddef>
#include <vector>

namespace nimbo::ai::neural {

/**
 * @brief Buffer circular de repetição de experiências (Experience Replay).
 * Permite quebrar a correlação temporal entre amostras sucessivas em tempo real
 * e mitigar o esquecimento catastrófico no aprendizado contínuo do agente.
 */
class ReplayBuffer {
public:
    explicit ReplayBuffer(std::size_t capacity = 1024)
        : capacity_(capacity > 0 ? capacity : 1024) {
        inputs_.reserve(capacity_);
        targets_.reserve(capacity_);
    }

    /**
     * @brief Armazena um par (entrada, alvo) no buffer circular.
     */
    void push(const Eigen::VectorXf& input, const Eigen::VectorXf& target) {
        if (inputs_.size() < capacity_) {
            inputs_.push_back(input);
            targets_.push_back(target);
        } else {
            inputs_[writeIndex_] = input;
            targets_[writeIndex_] = target;
        }
        writeIndex_ = (writeIndex_ + 1) % capacity_;
    }

    /**
     * @brief Amostra aleatoriamente um mini-batch uniforme do buffer.
     * @param batchSize Quantidade de itens a amostrar.
     * @param rng Gerador determinístico.
     * @param outInputs Vetor de destino para as entradas amostradas.
     * @param outTargets Vetor de destino para as saídas amostradas.
     */
    void sample(
        std::size_t batchSize,
        DeterministicRng& rng,
        std::vector<Eigen::VectorXf>& outInputs,
        std::vector<Eigen::VectorXf>& outTargets) const {

        outInputs.clear();
        outTargets.clear();

        if (inputs_.empty()) {
            return;
        }

        const std::size_t n = std::min(batchSize, inputs_.size());
        outInputs.reserve(n);
        outTargets.reserve(n);

        const int maxIdx = static_cast<int>(inputs_.size() - 1);
        for (std::size_t i = 0; i < n; ++i) {
            const int idx = rng.nextInt(0, maxIdx);
            outInputs.push_back(inputs_[static_cast<std::size_t>(idx)]);
            outTargets.push_back(targets_[static_cast<std::size_t>(idx)]);
        }
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return inputs_.size();
    }

    [[nodiscard]] std::size_t capacity() const noexcept {
        return capacity_;
    }

    [[nodiscard]] bool empty() const noexcept {
        return inputs_.empty();
    }

    void clear() noexcept {
        inputs_.clear();
        targets_.clear();
        writeIndex_ = 0;
    }

private:
    std::size_t capacity_{1024};
    std::size_t writeIndex_{0};
    std::vector<Eigen::VectorXf> inputs_{};
    std::vector<Eigen::VectorXf> targets_{};
};

} // namespace nimbo::ai::neural
