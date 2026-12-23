#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nimbo::core {

/**
 * @brief Barramento síncrono de eventos por nome com suporte a remoção segura (RAII).
 * Assinantes recebem o payload na ordem de inscrição; publicar sem assinantes é uma operação vazia.
 * @see https://gameprogrammingpatterns.com/event-queue.html
 */
class EventBus {
public:
    /// Identificador único de uma inscrição no barramento.
    using SubscriptionId = std::uint64_t;

    /// Callback invocado com o payload textual de um evento.
    using Handler = std::function<void(const std::string&)>;

    /// Handle RAII que remove automaticamente a inscrição ao sair de escopo.
    class SubscriptionHandle {
    public:
        SubscriptionHandle() = default;
        SubscriptionHandle(EventBus* bus, std::string eventName, SubscriptionId id)
            : bus_(bus), eventName_(std::move(eventName)), id_(id) {}

        SubscriptionHandle(const SubscriptionHandle&) = delete;
        SubscriptionHandle& operator=(const SubscriptionHandle&) = delete;

        SubscriptionHandle(SubscriptionHandle&& other) noexcept
            : bus_(std::exchange(other.bus_, nullptr)),
              eventName_(std::move(other.eventName_)),
              id_(std::exchange(other.id_, 0)) {}

        SubscriptionHandle& operator=(SubscriptionHandle&& other) noexcept {
            if (this != &other) {
                reset();
                bus_ = std::exchange(other.bus_, nullptr);
                eventName_ = std::move(other.eventName_);
                id_ = std::exchange(other.id_, 0);
            }
            return *this;
        }

        ~SubscriptionHandle() { reset(); }

        /// Remove a inscrição imediatamente antes do fim do escopo.
        void reset() {
            if (bus_ != nullptr && id_ != 0) {
                bus_->unsubscribe(eventName_, id_);
                bus_ = nullptr;
                id_ = 0;
            }
        }

        bool active() const noexcept { return bus_ != nullptr && id_ != 0; }

    private:
        EventBus* bus_{nullptr};
        std::string eventName_{};
        SubscriptionId id_{0};
    };

    /// Registra um callback para o nome do evento; múltiplos callbacks são permitidos.
    SubscriptionId subscribe(std::string eventName, Handler handler) {
        const SubscriptionId id = nextId_++;
        handlers_[std::move(eventName)].push_back({id, std::move(handler)});
        return id;
    }

    /// Registra um callback e retorna um handle RAII que cancela a inscrição ao ser destruído.
    [[nodiscard]] SubscriptionHandle subscribeScoped(std::string eventName, Handler handler) {
        const SubscriptionId id = subscribe(eventName, std::move(handler));
        return SubscriptionHandle(this, std::move(eventName), id);
    }

    /// Remove uma inscrição previamente registrada.
    bool unsubscribe(const std::string& eventName, SubscriptionId id) {
        const auto found = handlers_.find(eventName);
        if (found == handlers_.end()) {
            return false;
        }
        auto& list = found->second;
        const auto oldSize = list.size();
        list.erase(
            std::remove_if(list.begin(), list.end(),
                           [id](const Entry& entry) { return entry.id == id; }),
            list.end());
        if (list.empty()) {
            handlers_.erase(found);
        }
        return list.size() != oldSize;
    }

    /// Entrega o payload aos assinantes do evento no mesmo thread do chamador.
    /// Copia a lista antes de iterar para permitir subscribe/unsubscribe seguro durante o callback.
    void publish(const std::string& eventName, const std::string& payload) const {
        const auto found = handlers_.find(eventName);
        if (found == handlers_.end()) {
            return;
        }
        const auto snapshot = found->second;
        for (const Entry& entry : snapshot) {
            entry.handler(payload);
        }
    }

private:
    struct Entry {
        SubscriptionId id{0};
        Handler handler{};
    };

    SubscriptionId nextId_{1};
    std::unordered_map<std::string, std::vector<Entry>> handlers_;
};

} // namespace nimbo::core
