#pragma once

#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nimbo::core {

/**
 * @brief Barramento síncrono de eventos por nome.
 * Assinantes recebem o payload na ordem de inscrição; publicar sem assinantes é uma operação vazia.
 * @see https://gameprogrammingpatterns.com/event-queue.html
 */
class EventBus {
public:
    /// Callback invocado com o payload textual de um evento.
    using Handler = std::function<void(const std::string&)>;

    /// Registra um callback para o nome do evento; múltiplos callbacks são permitidos.
    void subscribe(std::string eventName, Handler handler) {
        handlers_[std::move(eventName)].push_back(std::move(handler));
    }

    /// Entrega o payload aos assinantes do evento no mesmo thread do chamador.
    void publish(const std::string& eventName, const std::string& payload) const {
        const auto found = handlers_.find(eventName);
        if (found == handlers_.end()) {
            return;
        }

        for (const Handler& handler : found->second) {
            handler(payload);
        }
    }

private:
    std::unordered_map<std::string, std::vector<Handler>> handlers_;
};

} // namespace nimbo::core
