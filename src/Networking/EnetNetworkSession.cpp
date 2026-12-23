/**
 * @file
 * @brief Implementação PIMPL do backend UDP real usando ENet (escondendo `<enet/enet.h>` da API pública).
 */
#include "nimbo/networking/EnetNetworkSession.h"

#include "nimbo/core/Logger.h"

#ifdef NIMBO_HAS_ENET
#include <enet/enet.h>
#endif

#include <algorithm>
#include <atomic>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace nimbo::networking {

#ifdef NIMBO_HAS_ENET

namespace {

std::atomic<int> gEnetRefCount{0};

bool ensureEnetInitialized() {
    if (gEnetRefCount.fetch_add(1) == 0) {
        if (enet_initialize() != 0) {
            gEnetRefCount.fetch_sub(1);
            core::logError("ENet: falha ao inicializar subsistema UDP.");
            return false;
        }
    }
    return true;
}

void releaseEnet() {
    if (gEnetRefCount.fetch_sub(1) == 1) {
        enet_deinitialize();
    }
}

void parseHostPort(std::string_view address, std::string& outHost, std::uint16_t& outPort) {
    outHost = "127.0.0.1";
    outPort = 7777;
    if (address.empty()) return;

    const auto colon = address.rfind(':');
    if (colon == std::string_view::npos) {
        outHost = std::string(address);
        return;
    }

    const auto hostPart = address.substr(0, colon);
    const auto portPart = address.substr(colon + 1);
    if (!hostPart.empty()) outHost = std::string(hostPart);

    int parsedPort = 0;
    const auto [ptr, ec] = std::from_chars(portPart.data(), portPart.data() + portPart.size(), parsedPort);
    if (ec == std::errc{} && ptr == portPart.data() + portPart.size() && parsedPort > 0 && parsedPort <= 65535) {
        outPort = static_cast<std::uint16_t>(parsedPort);
    }
}

} // namespace

class EnetNetworkSession final : public INetworkSession {
public:
    EnetNetworkSession() : initialized_(ensureEnetInitialized()) {}

    ~EnetNetworkSession() override {
        disconnect();
        if (initialized_) {
            releaseEnet();
        }
    }

    bool host(SessionDescription description) override {
        disconnect();
        if (!initialized_) return false;

        ENetAddress address{};
        address.host = ENET_HOST_ANY;
        address.port = description.port;

        const std::size_t peerLimit = std::max<std::size_t>(1, description.maxPlayers);
        host_ = enet_host_create(&address, peerLimit, 2, 0, 0);
        if (!host_) {
            core::logError("ENet: não foi possível abrir socket UDP na porta " + std::to_string(description.port) + ".");
            return false;
        }

        isHost_ = true;
        connected_ = true;
        state_ = ConnectionState::Connected;
        localPeerId_ = kHostPeerId;
        nextPeerId_ = kHostPeerId + 1;
        core::logInfo("ENet: servidor UDP ouvindo na porta " + std::to_string(description.port) + ".");
        return true;
    }

    bool connectAsync(std::string_view address) override {
        disconnect();
        if (!initialized_) {
            state_ = ConnectionState::Failed;
            return false;
        }

        std::string hostStr;
        std::uint16_t port = 7777;
        parseHostPort(address, hostStr, port);

        host_ = enet_host_create(nullptr, 1, 2, 0, 0);
        if (!host_) {
            core::logError("ENet: falha ao criar socket cliente UDP.");
            state_ = ConnectionState::Failed;
            return false;
        }

        ENetAddress remote{};
        if (enet_address_set_host(&remote, hostStr.c_str()) != 0) {
            core::logError("ENet: endereço de servidor inválido: " + hostStr);
            disconnect();
            state_ = ConnectionState::Failed;
            return false;
        }
        remote.port = port;

        serverPeer_ = enet_host_connect(host_, &remote, 2, 0);
        if (!serverPeer_) {
            core::logError("ENet: falha ao iniciar conexão UDP com " + hostStr + ":" + std::to_string(port) + ".");
            disconnect();
            state_ = ConnectionState::Failed;
            return false;
        }

        isHost_ = false;
        connected_ = false;
        state_ = ConnectionState::Connecting;
        localPeerId_ = kInvalidPeerId;
        dirtyFlush_ = true;
        return true;
    }

    ConnectionState connectionState() const noexcept override { return state_; }

    bool connect(std::string_view address) override {
        if (!connectAsync(address)) {
            return false;
        }

        // Aguarda handshake inicial por até 3 segundos.
        ENetEvent event{};
        if (enet_host_service(host_, &event, 3000) > 0 && event.type == ENET_EVENT_TYPE_CONNECT) {
            isHost_ = false;
            connected_ = true;
            state_ = ConnectionState::Connected;
            localPeerId_ = kInvalidPeerId; // Será atribuído pelo pacote Welcome do servidor.
            idToPeer_[kHostPeerId] = serverPeer_;
            peerToId_[serverPeer_] = kHostPeerId;
            dirtyFlush_ = false;
            core::logInfo("ENet: conectado ao servidor em " + std::string(address) + ".");
            return true;
        }

        if (serverPeer_) {
            enet_peer_reset(serverPeer_);
            serverPeer_ = nullptr;
        }
        disconnect();
        state_ = ConnectionState::Failed;
        core::logError("ENet: tempo esgotado ao conectar em " + std::string(address) + ".");
        return false;
    }

    void disconnect() override {
        if (host_) {
            if (dirtyFlush_) {
                enet_host_flush(host_);
                dirtyFlush_ = false;
            }
            if (!isHost_ && serverPeer_) {
                enet_peer_disconnect(serverPeer_, 0);
                ENetEvent event{};
                while (enet_host_service(host_, &event, 150) > 0) {
                    if (event.type == ENET_EVENT_TYPE_RECEIVE) {
                        enet_packet_destroy(event.packet);
                    } else if (event.type == ENET_EVENT_TYPE_DISCONNECT) {
                        break;
                    }
                }
                serverPeer_ = nullptr;
            }
            enet_host_destroy(host_);
            host_ = nullptr;
        }
        idToPeer_.clear();
        peerToId_.clear();
        connected_ = false;
        isHost_ = false;
        state_ = ConnectionState::Disconnected;
        localPeerId_ = kInvalidPeerId;
    }

    bool isConnected() const noexcept override { return connected_; }
    bool isHost() const noexcept override { return isHost_; }
    PeerId localPeerId() const noexcept override { return localPeerId_; }

    bool send(PeerId peerId,
              NetworkChannel channel,
              const std::vector<std::uint8_t>& payload,
              bool reliable = true) override {
        if (!host_ || !connected_) return false;
        auto it = idToPeer_.find(peerId);
        if (it == idToPeer_.end() || !it->second) return false;
        const enet_uint32 flags = reliable ? ENET_PACKET_FLAG_RELIABLE : 0U;
        ENetPacket* packet = enet_packet_create(payload.data(), payload.size(), flags);
        if (!packet) return false;
        const int rc = enet_peer_send(it->second, static_cast<enet_uint8>(channel), packet);
        if (rc != 0) {
            enet_packet_destroy(packet);
            return false;
        }
        // Acumula pacotes para flush único no próximo poll() do tick.
        dirtyFlush_ = true;
        return true;
    }

    void broadcast(NetworkChannel channel,
                   const std::vector<std::uint8_t>& payload,
                   bool reliable = true) override {
        if (!host_ || !connected_) return;
        const enet_uint32 flags = reliable ? ENET_PACKET_FLAG_RELIABLE : 0U;
        ENetPacket* packet = enet_packet_create(payload.data(), payload.size(), flags);
        if (!packet) return;
        enet_host_broadcast(host_, static_cast<enet_uint8>(channel), packet);
        dirtyFlush_ = true;
    }

    std::vector<NetworkEvent> poll() override {
        std::vector<NetworkEvent> out;
        if (!host_) return out;

        if (dirtyFlush_) {
            enet_host_flush(host_);
            dirtyFlush_ = false;
        }

        ENetEvent event{};
        while (enet_host_service(host_, &event, 0) > 0) {
            switch (event.type) {
                case ENET_EVENT_TYPE_CONNECT: {
                    if (isHost_) {
                        const PeerId newId = nextPeerId_++;
                        idToPeer_[newId] = event.peer;
                        peerToId_[event.peer] = newId;
                        out.push_back(NetworkEvent{NetworkEventKind::Connected, newId, NetworkChannel::ReliableEvents, true, {}});
                    } else if (state_ == ConnectionState::Connecting) {
                        connected_ = true;
                        state_ = ConnectionState::Connected;
                        idToPeer_[kHostPeerId] = event.peer;
                        peerToId_[event.peer] = kHostPeerId;
                        out.push_back(NetworkEvent{NetworkEventKind::Connected, kHostPeerId, NetworkChannel::ReliableEvents, true, {}});
                    }
                    break;
                }
                case ENET_EVENT_TYPE_RECEIVE: {
                    PeerId senderId = kInvalidPeerId;
                    if (auto it = peerToId_.find(event.peer); it != peerToId_.end()) {
                        senderId = it->second;
                    }
                    NetworkEvent netEv;
                    netEv.kind = NetworkEventKind::Message;
                    netEv.peerId = senderId;
                    netEv.channel = (event.channelID == static_cast<enet_uint8>(NetworkChannel::UnreliableState))
                        ? NetworkChannel::UnreliableState
                        : NetworkChannel::ReliableEvents;
                    netEv.reliable = (event.packet->flags & ENET_PACKET_FLAG_RELIABLE) != 0U;
                    netEv.payload.assign(event.packet->data, event.packet->data + event.packet->dataLength);
                    enet_packet_destroy(event.packet);
                    out.push_back(std::move(netEv));
                    break;
                }
                case ENET_EVENT_TYPE_DISCONNECT: {
                    PeerId goneId = kInvalidPeerId;
                    if (auto it = peerToId_.find(event.peer); it != peerToId_.end()) {
                        goneId = it->second;
                        idToPeer_.erase(goneId);
                        peerToId_.erase(it);
                    }
                    if (!isHost_) {
                        const bool estavaConectando = (state_ == ConnectionState::Connecting);
                        serverPeer_ = nullptr;
                        connected_ = false;
                        state_ = estavaConectando ? ConnectionState::Failed : ConnectionState::Disconnected;
                        localPeerId_ = kInvalidPeerId;
                    }
                    out.push_back(NetworkEvent{NetworkEventKind::Disconnected, goneId, NetworkChannel::ReliableEvents, true, {}});
                    break;
                }
                case ENET_EVENT_TYPE_NONE:
                    break;
            }
        }
        return out;
    }

private:
    bool initialized_{false};
    bool isHost_{false};
    bool connected_{false};
    bool dirtyFlush_{false};
    ConnectionState state_{ConnectionState::Disconnected};
    PeerId localPeerId_{kInvalidPeerId};
    PeerId nextPeerId_{kHostPeerId + 1};
    ENetHost* host_{nullptr};
    ENetPeer* serverPeer_{nullptr};
    std::unordered_map<PeerId, ENetPeer*> idToPeer_{};
    std::unordered_map<ENetPeer*, PeerId> peerToId_{};
};

bool isEnetAvailable() noexcept {
    return true;
}

std::unique_ptr<INetworkSession> createEnetNetworkSession() {
    return std::make_unique<EnetNetworkSession>();
}

#else

bool isEnetAvailable() noexcept {
    return false;
}

std::unique_ptr<INetworkSession> createEnetNetworkSession() {
    return nullptr;
}

#endif

} // namespace nimbo::networking
