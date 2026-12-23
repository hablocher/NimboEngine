#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace nimbo::gameplay {

/// Buffer circular com controle de capacidade para despacho e consumo desacoplado de eventos.
template <typename EventT, std::size_t Capacity = 64>
class GameplayEventBuffer {
public:
    /// Adiciona um novo evento, descartando o mais antigo se a capacidade máxima for excedida.
    void push(const EventT& event) {
        lastEvent_ = event;
        events_.push_back(event);
        if (events_.size() > Capacity) {
            events_.pop_front();
        }
    }

    /// Retorna todos os eventos com sequência estritamente superior ao valor fornecido.
    std::vector<EventT> eventsSince(std::uint64_t sequence) const {
        std::vector<EventT> result;
        for (const auto& ev : events_) {
            if (ev.sequence > sequence) {
                result.push_back(ev);
            }
        }
        return result;
    }

    /// Último evento registrado no buffer, ou std::nullopt caso vazio.
    const std::optional<EventT>& lastEvent() const noexcept {
        return lastEvent_;
    }

    /// Retorna a lista completa de eventos mantidos no histórico.
    const std::deque<EventT>& events() const noexcept {
        return events_;
    }

    /// Quantidade de eventos no histórico atual.
    std::size_t size() const noexcept {
        return events_.size();
    }

    /// Capacidade máxima suportada pelo buffer.
    static constexpr std::size_t capacity() noexcept {
        return Capacity;
    }

    /// Retorna verdadeiro se o buffer atingiu a capacidade máxima.
    bool full() const noexcept {
        return events_.size() >= Capacity;
    }

    bool empty() const noexcept {
        return events_.empty();
    }

    /// Limpa todos os eventos do histórico.
    void clear() noexcept {
        events_.clear();
        lastEvent_.reset();
    }

private:
    std::deque<EventT> events_{};
    std::optional<EventT> lastEvent_{};
};

} // namespace nimbo::gameplay
