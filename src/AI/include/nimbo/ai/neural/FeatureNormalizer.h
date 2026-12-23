#pragma once

#include <Eigen/Dense>

#include <cmath>
#include <cstddef>
#include <iomanip>
#include <sstream>
#include <string>
#include <string_view>

namespace nimbo::ai::neural {

/**
 * @brief Normalizador online de características com base no algoritmo de Welford.
 * Calcula média e variância de forma incremental com estabilidade numérica,
 * permitindo mapear entradas para média 0 e variância unitária durante a partida.
 */
class FeatureNormalizer {
public:
    explicit FeatureNormalizer(std::size_t dimension = 0, float epsilon = 1e-4F)
        : dimension_(dimension), epsilon_(epsilon) {
        if (dimension_ > 0) {
            mean_ = Eigen::VectorXf::Zero(static_cast<Eigen::Index>(dimension_));
            m2_ = Eigen::VectorXf::Zero(static_cast<Eigen::Index>(dimension_));
            stdDev_ = Eigen::VectorXf::Constant(static_cast<Eigen::Index>(dimension_), 1.0F);
        }
    }

    /**
     * @brief Registra uma nova amostra observada e atualiza os momentos estatísticos.
     */
    void update(const Eigen::VectorXf& x) {
        if (dimension_ == 0 || x.size() != static_cast<Eigen::Index>(dimension_)) {
            dimension_ = static_cast<std::size_t>(x.size());
            mean_ = x;
            m2_ = Eigen::VectorXf::Zero(x.size());
            stdDev_ = Eigen::VectorXf::Constant(x.size(), 1.0F);
            count_ = 1;
            return;
        }

        count_++;
        const float invCount = 1.0F / static_cast<float>(count_);
        const Eigen::VectorXf delta = x - mean_;
        mean_ += delta * invCount;
        const Eigen::VectorXf delta2 = x - mean_;
        m2_ += delta.cwiseProduct(delta2);

        if (count_ > 1) {
            const float invVarianceDenom = 1.0F / static_cast<float>(count_ - 1);
            for (Eigen::Index i = 0; i < x.size(); ++i) {
                const float var = m2_[i] * invVarianceDenom;
                stdDev_[i] = std::sqrt(std::max(0.0F, var)) + epsilon_;
            }
        }
    }

    /**
     * @brief Normaliza um vetor de características brutas.
     */
    [[nodiscard]] Eigen::VectorXf normalize(const Eigen::VectorXf& raw) const {
        if (count_ <= 1 || raw.size() != static_cast<Eigen::Index>(dimension_)) {
            return raw;
        }
        return (raw - mean_).cwiseQuotient(stdDev_);
    }

    /**
     * @brief Converte valores normalizados de volta para a escala do mundo real.
     */
    [[nodiscard]] Eigen::VectorXf denormalize(const Eigen::VectorXf& norm) const {
        if (count_ <= 1 || norm.size() != static_cast<Eigen::Index>(dimension_)) {
            return norm;
        }
        return norm.cwiseProduct(stdDev_) + mean_;
    }

    [[nodiscard]] std::uint64_t count() const noexcept {
        return count_;
    }

    [[nodiscard]] std::size_t dimension() const noexcept {
        return dimension_;
    }

    [[nodiscard]] const Eigen::VectorXf& mean() const noexcept {
        return mean_;
    }

    [[nodiscard]] const Eigen::VectorXf& stdDev() const noexcept {
        return stdDev_;
    }

    [[nodiscard]] std::string serialize() const {
        std::ostringstream ss;
        ss << std::setprecision(8);
        ss << "NIMBO_NORM v1\n";
        ss << "dim " << dimension_ << "\n";
        ss << "count " << count_ << "\n";
        ss << "mean ";
        for (Eigen::Index i = 0; i < mean_.size(); ++i) {
            ss << mean_[i] << " ";
        }
        ss << "\nm2 ";
        for (Eigen::Index i = 0; i < m2_.size(); ++i) {
            ss << m2_[i] << " ";
        }
        ss << "\nstddev ";
        for (Eigen::Index i = 0; i < stdDev_.size(); ++i) {
            ss << stdDev_[i] << " ";
        }
        ss << "\n";
        return ss.str();
    }

    bool deserialize(std::string_view data) {
        if (data.empty()) return false;
        std::istringstream ss{std::string(data)};
        std::string tag, ver;
        ss >> tag >> ver;
        if (tag != "NIMBO_NORM" || ver != "v1") {
            return false;
        }
        std::string key;
        while (ss >> key) {
            if (key == "dim") {
                ss >> dimension_;
                mean_ = Eigen::VectorXf::Zero(static_cast<Eigen::Index>(dimension_));
                m2_ = Eigen::VectorXf::Zero(static_cast<Eigen::Index>(dimension_));
                stdDev_ = Eigen::VectorXf::Constant(static_cast<Eigen::Index>(dimension_), 1.0F);
            } else if (key == "count") {
                ss >> count_;
            } else if (key == "mean") {
                for (Eigen::Index i = 0; i < static_cast<Eigen::Index>(dimension_); ++i) {
                    if (!(ss >> mean_[i])) return false;
                }
            } else if (key == "m2") {
                for (Eigen::Index i = 0; i < static_cast<Eigen::Index>(dimension_); ++i) {
                    if (!(ss >> m2_[i])) return false;
                }
            } else if (key == "stddev") {
                for (Eigen::Index i = 0; i < static_cast<Eigen::Index>(dimension_); ++i) {
                    if (!(ss >> stdDev_[i])) return false;
                }
            }
        }
        return true;
    }

private:
    std::size_t dimension_{0};
    float epsilon_{1e-4F};
    std::uint64_t count_{0};
    Eigen::VectorXf mean_{};
    Eigen::VectorXf m2_{};
    Eigen::VectorXf stdDev_{};
};

} // namespace nimbo::ai::neural
