/**
 * @file
 * @brief Backend de rede em memória (loopback) para testes determinísticos sem sockets.
 * Permite simular um host e múltiplos clientes no mesmo processo usando exatamente o contrato INetworkSession.
 */
#pragma once

#include "nimbo/networking/Networking.h"

#include <algorithm>
#include <deque>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace nimbo::networking {

class LoopbackNetworkSession;

/// Barramento compartilhado em memória que conecta sessões loopback em um único processo.
class LoopbackNetworkHub {
public:
    /// Registra uma sessão host no endereço virtual informado.
    bool registerHost(const std::string& address,
                      const SessionDescription& description,
                      LoopbackNetworkSession* hostSession);

    /// Remove o host do endereço virtual.
    void unregisterHost(const std::string& address);

    /// Conecta uma sessão cliente ao host registrado.
    bool connectClient(const std::string& address,
                       LoopbackNetworkSession* clientSession,
                       PeerId& outClientPeerId);

    /// Notifica desconexão de um cliente para o host.
    void disconnectClient(const std::string& address, PeerId clientPeerId);

    /// Envia pacote de um peer para outro no mesmo endereço virtual.
    bool route(const std::string& address,
               PeerId senderPeerId,
               PeerId targetPeerId,
               NetworkChannel channel,
               const std::vector<std::uint8_t>& payload,
               bool reliable);

    /// Transmite pacote para todos os peers do endereço virtual exceto o remetente.
    void broadcast(const std::string& address,
                   PeerId senderPeerId,
                   NetworkChannel channel,
                   const std::vector<std::uint8_t>& payload,
                   bool reliable);

private:
    struct Room {
        SessionDescription description{};
        LoopbackNetworkSession* host{nullptr};
        PeerId nextPeerId{kHostPeerId + 1};
        std::unordered_map<PeerId, LoopbackNetworkSession*> clients{};
    };

    std::unordered_map<std::string, Room> rooms_{};
};

/// Implementação em memória de `INetworkSession` sobre `LoopbackNetworkHub`.
class LoopbackNetworkSession final : public INetworkSession {
public:
    explicit LoopbackNetworkSession(std::shared_ptr<LoopbackNetworkHub> hub,
                                    std::string virtualAddress = "loopback://local")
        : hub_(std::move(hub)), virtualAddress_(std::move(virtualAddress)) {}

    ~LoopbackNetworkSession() override { disconnect(); }

    bool host(SessionDescription description) override {
        disconnect();
        if (!hub_) return false;
        if (!hub_->registerHost(virtualAddress_, description, this)) return false;
        connected_ = true;
        isHost_ = true;
        localPeerId_ = kHostPeerId;
        activeAddress_ = virtualAddress_;
        return true;
    }

    bool connect(std::string_view address) override {
        disconnect();
        if (!hub_) return false;
        const std::string target = address.empty() ? virtualAddress_ : std::string(address);
        PeerId assigned = kInvalidPeerId;
        if (!hub_->connectClient(target, this, assigned)) return false;
        connected_ = true;
        isHost_ = false;
        localPeerId_ = assigned;
        activeAddress_ = target;
        return true;
    }

    void disconnect() override {
        if (!connected_ || !hub_) return;
        if (isHost_) {
            hub_->unregisterHost(activeAddress_);
        } else {
            hub_->disconnectClient(activeAddress_, localPeerId_);
        }
        connected_ = false;
        isHost_ = false;
        localPeerId_ = kInvalidPeerId;
        activeAddress_.clear();
    }

    bool isConnected() const noexcept override { return connected_; }
    bool isHost() const noexcept override { return isHost_; }
    PeerId localPeerId() const noexcept override { return localPeerId_; }

    bool send(PeerId peerId,
              NetworkChannel channel,
              const std::vector<std::uint8_t>& payload,
              bool reliable = true) override {
        if (!connected_ || !hub_) return false;
        return hub_->route(activeAddress_, localPeerId_, peerId, channel, payload, reliable);
    }

    void broadcast(NetworkChannel channel,
                   const std::vector<std::uint8_t>& payload,
                   bool reliable = true) override {
        if (!connected_ || !hub_) return;
        hub_->broadcast(activeAddress_, localPeerId_, channel, payload, reliable);
    }

    std::vector<NetworkEvent> poll() override {
        std::vector<NetworkEvent> out;
        out.reserve(inbox_.size());
        while (!inbox_.empty()) {
            out.push_back(std::move(inbox_.front()));
            inbox_.pop_front();
        }
        return out;
    }

    /// Entrega interna de eventos feita pelo hub.
    void enqueueEvent(NetworkEvent event) {
        inbox_.push_back(std::move(event));
    }

    /// Força desconexão local quando o host é encerrado.
    void notifyHostClosed() {
        connected_ = false;
        isHost_ = false;
        localPeerId_ = kInvalidPeerId;
        activeAddress_.clear();
        inbox_.push_back(NetworkEvent{NetworkEventKind::Disconnected, kHostPeerId, NetworkChannel::ReliableEvents, true, {}});
    }

private:
    std::shared_ptr<LoopbackNetworkHub> hub_{};
    std::string virtualAddress_{};
    std::string activeAddress_{};
    bool connected_{false};
    bool isHost_{false};
    PeerId localPeerId_{kInvalidPeerId};
    std::deque<NetworkEvent> inbox_{};
};

inline bool LoopbackNetworkHub::registerHost(const std::string& address,
                                             const SessionDescription& description,
                                             LoopbackNetworkSession* hostSession) {
    if (!hostSession || rooms_.contains(address)) return false;
    Room room;
    room.description = description;
    room.host = hostSession;
    rooms_.emplace(address, std::move(room));
    return true;
}

inline void LoopbackNetworkHub::unregisterHost(const std::string& address) {
    auto it = rooms_.find(address);
    if (it == rooms_.end()) return;
    for (auto& [_, client] : it->second.clients) {
        if (client) client->notifyHostClosed();
    }
    rooms_.erase(it);
}

inline bool LoopbackNetworkHub::connectClient(const std::string& address,
                                              LoopbackNetworkSession* clientSession,
                                              PeerId& outClientPeerId) {
    auto it = rooms_.find(address);
    if (it == rooms_.end() || !clientSession) return false;
    auto& room = it->second;
    if (room.clients.size() + 1 >= std::max<std::size_t>(1, room.description.maxPlayers)) {
        return false; // Sala cheia.
    }
    const PeerId id = room.nextPeerId++;
    room.clients.emplace(id, clientSession);
    outClientPeerId = id;
    if (room.host) {
        room.host->enqueueEvent(NetworkEvent{NetworkEventKind::Connected, id, NetworkChannel::ReliableEvents, true, {}});
    }
    clientSession->enqueueEvent(NetworkEvent{NetworkEventKind::Connected, kHostPeerId, NetworkChannel::ReliableEvents, true, {}});
    return true;
}

inline void LoopbackNetworkHub::disconnectClient(const std::string& address, PeerId clientPeerId) {
    auto it = rooms_.find(address);
    if (it == rooms_.end()) return;
    auto& room = it->second;
    if (room.clients.erase(clientPeerId) > 0 && room.host) {
        room.host->enqueueEvent(NetworkEvent{NetworkEventKind::Disconnected, clientPeerId, NetworkChannel::ReliableEvents, true, {}});
    }
}

inline bool LoopbackNetworkHub::route(const std::string& address,
                                      PeerId senderPeerId,
                                      PeerId targetPeerId,
                                      NetworkChannel channel,
                                      const std::vector<std::uint8_t>& payload,
                                      bool reliable) {
    auto it = rooms_.find(address);
    if (it == rooms_.end()) return false;
    auto& room = it->second;
    NetworkEvent event{NetworkEventKind::Message, senderPeerId, channel, reliable, payload};
    if (targetPeerId == kHostPeerId && room.host) {
        room.host->enqueueEvent(std::move(event));
        return true;
    }
    auto clientIt = room.clients.find(targetPeerId);
    if (clientIt != room.clients.end() && clientIt->second) {
        clientIt->second->enqueueEvent(std::move(event));
        return true;
    }
    return false;
}

inline void LoopbackNetworkHub::broadcast(const std::string& address,
                                          PeerId senderPeerId,
                                          NetworkChannel channel,
                                          const std::vector<std::uint8_t>& payload,
                                          bool reliable) {
    auto it = rooms_.find(address);
    if (it == rooms_.end()) return;
    auto& room = it->second;
    if (room.host && senderPeerId != kHostPeerId) {
        room.host->enqueueEvent(NetworkEvent{NetworkEventKind::Message, senderPeerId, channel, reliable, payload});
    }
    for (auto& [id, client] : room.clients) {
        if (id != senderPeerId && client) {
            client->enqueueEvent(NetworkEvent{NetworkEventKind::Message, senderPeerId, channel, reliable, payload});
        }
    }
}

} // namespace nimbo::networking
