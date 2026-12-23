#pragma once

#include "nimbo/ai/neural/PlayerBehaviorModel.h"
#include "nimbo/ai/neural/TacticalBanditPolicy.h"
#include "nimbo/persistence/Persistence.h"

#include <sstream>
#include <string>
#include <string_view>

namespace nimbo::persistence {

/**
 * @brief Gerenciador de persistência para o cérebro neural compartilhado e políticas adaptativas.
 * Salva e restaura o aprendizado contínuo entre sessões de jogo em arquivos ou armazenamento em memória.
 */
class NeuralBrainSave {
public:
    static constexpr std::uint32_t kVersion = 1;
    static constexpr std::string_view kDefaultSlot = "neural_brain";
    static constexpr std::string_view kDefaultTag = "neural-brain";

    /**
     * @brief Serializa e salva o modelo de comportamento e a política tática no repositório persistente.
     */
    static bool save(
        const ai::neural::PlayerBehaviorModel& model,
        const ai::neural::TacticalBanditPolicy& policy,
        ISaveStore& store,
        std::string_view slot = kDefaultSlot,
        std::string_view tag = kDefaultTag) {

        std::ostringstream ss;
        ss << "NIMBO_NEURAL_BRAIN_SAVE " << kVersion << "\n";
        ss << "[SECTION_BEHAVIOR_MODEL]\n";
        ss << model.serialize() << "\n";
        ss << "[SECTION_BANDIT_POLICY]\n";
        ss << policy.serialize() << "\n";
        ss << "[END_NEURAL_BRAIN]\n";

        return SaveRestore::save(store, slot, tag, kVersion, ss.str());
    }

    /**
     * @brief Carrega e desserializa o cérebro neural a partir do repositório persistente.
     */
    static bool load(
        ai::neural::PlayerBehaviorModel& model,
        ai::neural::TacticalBanditPolicy& policy,
        const ISaveStore& store,
        std::string_view slot = kDefaultSlot,
        std::string_view tag = kDefaultTag) {

        SaveRecord record;
        if (!SaveRestore::load(store, slot, tag, record)) {
            return false;
        }

        const std::string& data = record.payload;
        if (data.find("NIMBO_NEURAL_BRAIN_SAVE") == std::string::npos) {
            return false;
        }

        auto findSection = [&](std::string_view startTag, std::string_view endTag) -> std::string {
            auto pos1 = data.find(startTag);
            if (pos1 == std::string::npos) return "";
            pos1 += startTag.size();
            while (pos1 < data.size() && (data[pos1] == '\r' || data[pos1] == '\n')) pos1++;

            auto pos2 = data.find(endTag, pos1);
            if (pos2 == std::string::npos) return "";
            return data.substr(pos1, pos2 - pos1);
        };

        std::string modelData = findSection("[SECTION_BEHAVIOR_MODEL]", "[SECTION_BANDIT_POLICY]");
        std::string policyData = findSection("[SECTION_BANDIT_POLICY]", "[END_NEURAL_BRAIN]");

        if (modelData.empty() || policyData.empty()) {
            return false;
        }

        if (!model.deserialize(modelData) || !policy.deserialize(policyData)) {
            return false;
        }

        return true;
    }
};

} // namespace nimbo::persistence
