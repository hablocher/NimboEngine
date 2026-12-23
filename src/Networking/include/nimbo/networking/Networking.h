/**
 * @file
 * @brief Contratos agnósticos de sessão e transporte de rede da NimboEngine.
 * Permite trocar backends (Loopback em memória, ENet/UDP, etc.) sem acoplar o jogo ou servidor.
 */
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace nimbo::networking {

/// Identificador numérico de um participante (host = 1; clientes >= 2; inválido = 0).
using PeerId = std::uint32_t;
inline constexpr PeerId kInvalidPeerId = 0;
inline constexpr PeerId kHostPeerId = 1;

/// Canais lógicos recomendados para tráfego de rede.
enum class NetworkChannel : std::uint8_t {
    ReliableEvents = 0,   ///< Eventos críticos ordenados (handshake, dano, destruição, missão).
    UnreliableState = 1   ///< Snapshots frequentes de posição/orientação (interpolados no cliente).
};

/// Estado atual da conexão em sessões síncronas ou assíncronas.
enum class ConnectionState : std::uint8_t {
    Disconnected = 0,
    Connecting,
    Connected,
    Failed
};

/// Tipos de evento recebidos ao drenar a fila de rede via `poll()`.
enum class NetworkEventKind : std::uint8_t {
    Connected = 0,
    Disconnected,
    Message
};

/// Evento de rede entregue à aplicação durante `poll()`.
struct NetworkEvent {
    NetworkEventKind kind{NetworkEventKind::Message};
    PeerId peerId{kInvalidPeerId};
    NetworkChannel channel{NetworkChannel::ReliableEvents};
    bool reliable{true};
    std::vector<std::uint8_t> payload{};
};

/// Parâmetros de hospedagem de uma sessão de rede.
struct SessionDescription {
    std::string name{"NimboSession"};
    std::uint8_t maxPlayers{8};
    std::uint16_t port{7777};
};

/**
 * @brief Contrato agnóstico de hospedagem, conexão e troca de mensagens em sessão de rede.
 * @see https://gafferongames.com/categories/game-networking/
 */
class INetworkSession {
public:
    virtual ~INetworkSession() = default;

    /// Hospeda uma sessão autoritativa com os parâmetros informados.
    virtual bool host(SessionDescription description) = 0;

    /// Conecta a uma sessão existente no endereço informado.
    virtual bool connect(std::string_view address) = 0;

    /// Inicia conexão assíncrona (não bloqueante); acompanhe via `connectionState()` e `poll()`.
    virtual bool connectAsync(std::string_view address) { return connect(address); }

    /// Estado detalhado atual da conexão.
    virtual ConnectionState connectionState() const noexcept {
        return isConnected() ? ConnectionState::Connected : ConnectionState::Disconnected;
    }

    /// Encerra a sessão ativa e notifica participantes conectados.
    virtual void disconnect() = 0;

    /// Indica se há sessão ativa (host ou cliente conectado).
    virtual bool isConnected() const noexcept = 0;

    /// Indica se esta instância atua como host/servidor autoritativo.
    virtual bool isHost() const noexcept = 0;

    /// Retorna o identificador local desta instância na sessão.
    virtual PeerId localPeerId() const noexcept = 0;

    /// Envia uma mensagem para um participante específico.
    virtual bool send(PeerId peerId,
                      NetworkChannel channel,
                      const std::vector<std::uint8_t>& payload,
                      bool reliable = true) = 0;

    /// Transmite uma mensagem para todos os participantes conectados (exceto o próprio remetente).
    virtual void broadcast(NetworkChannel channel,
                           const std::vector<std::uint8_t>& payload,
                           bool reliable = true) = 0;

    /// Processa a fila de transporte e retorna os eventos pendentes.
    virtual std::vector<NetworkEvent> poll() = 0;
};

} // namespace nimbo::networking
