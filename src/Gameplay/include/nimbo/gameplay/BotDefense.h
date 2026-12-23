#pragma once

#include "nimbo/physics/Physics.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>

namespace nimbo::gameplay {

/// Categoria da reação defensiva tática executada pelo bot.
enum class DefenseReactionKind : std::uint8_t {
    None,   ///< Nenhuma reação defensiva acionada; o ataque atinge normalmente com dano pleno.
    Dodge,  ///< Esquiva / Desvio evasivo (dash lateral/reverso, teleporte ou salto rápido que faz o tiro errar).
    Block,  ///< Bloqueio / Absorção (escudo protetor, carapaça pesada, barreira elemental que dissipa o impacto).
    Parry   ///< Aparo / Contra-ataque reflexivo.
};

/// Informações do ataque recebido para avaliação da reação defensiva do bot.
struct AttackContext {
    physics::Vector3 attackerPosition{}; ///< Posição de origem do agressor (ex.: jogador).
    physics::Vector3 targetPosition{};   ///< Posição atual do bot atacado.
    physics::Vector3 attackDirection{};  ///< Vetor normalizado da direção do ataque.
    bool isHitscan{false};               ///< True se hitscan instantâneo, false se projétil balístico físico.
    float rawDamage{35.0F};              ///< Dano base bruto do ataque recebido.
};

/// Resultado consolidado da tentativa de defesa do bot.
struct DefenseResult {
    bool defended{false};                                   ///< Se a defesa foi ativada com sucesso.
    DefenseReactionKind reaction{DefenseReactionKind::None};///< Categoria da reação (Dodge, Block, etc.).
    float damageMultiplier{1.0F};                           ///< Multiplicador de dano residual (0.0F em esquiva total, 0.10F-0.30F em bloqueio).
    physics::Vector3 dodgeOffset{};                         ///< Vetor de deslocamento instantâneo no espaço para esquiva.
    std::string abilityName{};                              ///< Nome descritivo da habilidade usada (ex.: "Passos Invertidos", "Carapaça de Ferro").
    std::string feedbackMessage{};                          ///< Mensagem de combate para exibição no HUD.
    std::string soundEffect{};                              ///< Efeito sonoro temático disparado na defesa.
};

/// Perfil de configuração agnóstico de defesa para qualquer bot/NPC.
struct BotDefenseProfile {
    bool enabled{true};                     ///< Se o sistema de defesa está ativo para este bot.
    float triggerChance{0.30F};             ///< Probabilidade esporádica de ativação quando atacado (0.0F a 1.0F, padrão 30%).
    float cooldownTime{2.2F};               ///< Tempo de recarga mínimo em segundos entre ativações defensivas.
    float currentCooldownTimer{0.0F};       ///< Contador decrescente do cooldown.
    DefenseReactionKind defaultReaction{DefenseReactionKind::Dodge};
    std::string abilityName{"Esquiva Tática"};
    std::string soundEffect{};
    float blockDamageMultiplier{0.20F};     ///< Em caso de bloqueio, percentual de dano residual aplicado (20%).
    float dodgeDistance{2.5F};              ///< Distância padrão do salto/dash lateral de esquiva.

    /// Callback customizável opcional para lógica de defesa específica (fornecido pela demo ou mods).
    std::function<DefenseResult(const AttackContext& ctx, float randomRoll01)> customReactionHandler{};

    /// Atualiza o temporizador de cooldown a cada frame.
    void update(float dt) noexcept {
        if (currentCooldownTimer > 0.0F) {
            currentCooldownTimer = std::max(0.0F, currentCooldownTimer - dt);
        }
    }

    /// Reinicia o estado de cooldown do bot.
    void resetCooldown() noexcept {
        currentCooldownTimer = 0.0F;
    }

    /// Avalia se a reação defensiva é engatilhada diante de um ataque.
    [[nodiscard]] DefenseResult tryDefend(const AttackContext& ctx, float randomRoll01) {
        if (!enabled || currentCooldownTimer > 0.0F) {
            return {};
        }

        // Verifica chance esporádica
        if (randomRoll01 > triggerChance) {
            return {};
        }

        // Se houver callback customizado da aplicação/demo, avalia-o
        if (customReactionHandler) {
            auto res = customReactionHandler(ctx, randomRoll01);
            if (res.defended) {
                currentCooldownTimer = cooldownTime;
                return res;
            }
        }

        // Ativa cooldown padrão
        currentCooldownTimer = cooldownTime;

        // Caso padrão agnóstico da engine:
        DefenseResult res;
        res.defended = true;
        res.reaction = defaultReaction;
        res.abilityName = abilityName;
        res.soundEffect = soundEffect;

        if (defaultReaction == DefenseReactionKind::Dodge) {
            res.damageMultiplier = 0.0F; // Esquiva desvia 100% do dano

            // Calcula direção perpendicular ao ataque no plano horizontal (XZ) para esquiva lateral
            physics::Vector3 side{-ctx.attackDirection.z, 0.0F, ctx.attackDirection.x};
            float sideLen = std::sqrt(side.x * side.x + side.z * side.z);
            if (sideLen > 1e-4F) {
                side = side * (1.0F / sideLen);
            } else {
                side = {1.0F, 0.0F, 0.0F};
            }

            // Alterna esquerda ou direita com base no roll
            float sideSign = (randomRoll01 < triggerChance * 0.5F) ? 1.0F : -1.0F;
            res.dodgeOffset = side * (dodgeDistance * sideSign);
            res.feedbackMessage = "ESQUIVOU! Bot usou " + abilityName;
        } else if (defaultReaction == DefenseReactionKind::Block) {
            res.damageMultiplier = blockDamageMultiplier;
            res.dodgeOffset = physics::Vector3{0.0F, 0.0F, 0.0F};
            res.feedbackMessage = "BLOQUEOU! Bot usou " + abilityName;
        }

        return res;
    }
};

} // namespace nimbo::gameplay
