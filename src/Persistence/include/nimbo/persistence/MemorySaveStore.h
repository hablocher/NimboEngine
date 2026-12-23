#pragma once

#include "nimbo/persistence/Persistence.h"

#include <string>
#include <string_view>
#include <unordered_map>

namespace nimbo::persistence {

/// Implementação em memória de ISaveStore para testes automatizados e sessões efêmeras.
class MemorySaveStore final : public ISaveStore {
public:
    MemorySaveStore() = default;
    ~MemorySaveStore() override = default;

    /// Armazena uma cópia do payload no slot.
    bool save(std::string_view slot, std::string_view data) override {
        storage_[std::string(slot)] = std::string(data);
        value = std::string(data);
        return true;
    }

    /// Recupera uma cópia do payload, se o slot existir.
    bool load(std::string_view slot, std::string& data) const override {
        const auto it = storage_.find(std::string(slot));
        if (it != storage_.end()) {
            data = it->second;
            return true;
        }
        return false;
    }

    /// Consulta existência no mapa em memória.
    bool exists(std::string_view slot) const override {
        return storage_.find(std::string(slot)) != storage_.end();
    }

    /// Remove todos os slots e limpa o último valor auxiliar.
    void clear() {
        storage_.clear();
        value.clear();
    }

    /// Retorna o número de slots armazenados.
    std::size_t size() const {
        return storage_.size();
    }

    std::string value{};

private:
    std::unordered_map<std::string, std::string> storage_{};
};

} // namespace nimbo::persistence
