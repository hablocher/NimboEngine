#pragma once

#include <cstdint>
#include <cmath>

namespace nimbo::ai {

/**
 * @brief Gerador de números pseudoaleatórios determinístico (baseado no algoritmo Xoshiro256**).
 * 
 * Permite reproduzir 100% dos comportamentos de inteligência artificial,
 * decisões táticas e trajetórias de NPCs fornecendo a mesma semente (seed).
 */
class DeterministicRng {
public:
    /**
     * @brief Construtor padrão inicializado com semente fixa determinística.
     */
    explicit DeterministicRng(std::uint64_t seed = 0x853C49E6748FEA9BULL) {
        setSeed(seed);
    }

    /**
     * @brief Define a semente inicial do gerador.
     */
    void setSeed(std::uint64_t seed) {
        initialSeed_ = seed;
        // Inicializador SplitMix64 para preencher o estado interno de 256 bits
        std::uint64_t z = seed;
        for (int i = 0; i < 4; ++i) {
            z += 0x9E3779B97F4A7C15ULL;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
            state_[i] = z ^ (z >> 31);
        }
        if (state_[0] == 0 && state_[1] == 0 && state_[2] == 0 && state_[3] == 0) {
            state_[0] = 1;
        }
    }

    /**
     * @brief Retorna a semente configurada inicialmente.
     */
    [[nodiscard]] std::uint64_t initialSeed() const noexcept {
        return initialSeed_;
    }

    /**
     * @brief Gera o próximo inteiro sem sinal de 64 bits.
     */
    std::uint64_t nextUInt64() {
        const std::uint64_t result = rotl(state_[1] * 5, 7) * 9;
        const std::uint64_t t = state_[1] << 17;

        state_[2] ^= state_[0];
        state_[3] ^= state_[1];
        state_[1] ^= state_[2];
        state_[0] ^= state_[3];

        state_[2] ^= t;
        state_[3] = rotl(state_[3], 45);

        return result;
    }

    /**
     * @brief Gera um valor em ponto flutuante no intervalo [0.0F, 1.0F).
     */
    float nextFloat() {
        // Usa 24 bits superiores para precisão uniforme em float de 32 bits
        return static_cast<float>(nextUInt64() >> 40) * (1.0F / 16777216.0F);
    }

    /**
     * @brief Gera um valor em ponto flutuante dentro do intervalo [minVal, maxVal).
     */
    float nextFloatRange(float minVal, float maxVal) {
        if (minVal >= maxVal) {
            return minVal;
        }
        return minVal + nextFloat() * (maxVal - minVal);
    }

    /**
     * @brief Gera um inteiro dentro do intervalo inclusivo [minVal, maxVal].
     */
    int nextInt(int minVal, int maxVal) {
        if (minVal >= maxVal) {
            return minVal;
        }
        const std::uint64_t range = static_cast<std::uint64_t>(maxVal - minVal + 1);
        return minVal + static_cast<int>(nextUInt64() % range);
    }

    /**
     * @brief Gera um booleano com determinada probabilidade de ser verdadeiro (0.0 a 1.0).
     */
    bool nextBool(float trueProbability = 0.5F) {
        return nextFloat() < trueProbability;
    }

    /**
     * @brief Retorna um ângulo aleatório em radianos no intervalo [-PI, PI].
     */
    float nextAngleRadians() {
        constexpr float pi = 3.14159265358979323846F;
        return nextFloatRange(-pi, pi);
    }

private:
    static inline std::uint64_t rotl(const std::uint64_t x, int k) {
        return (x << k) | (x >> (64 - k));
    }

    std::uint64_t initialSeed_{0x853C49E6748FEA9BULL};
    std::uint64_t state_[4]{};
};

} // namespace nimbo::ai
