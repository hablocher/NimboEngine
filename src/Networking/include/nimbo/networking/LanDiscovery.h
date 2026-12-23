/**
 * @file
 * @brief Descoberta automática de servidores NimboServer na rede local (UDP broadcast).
 * Agnóstico de jogo: anuncia apenas IP, porta de jogo, contagem de jogadores/sessões e nome do servidor.
 */
#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace nimbo::networking {

inline constexpr std::uint32_t kLanBeaconMagic = 0x4E4D424CU; // "NMBL"
inline constexpr std::uint16_t kLanBeaconVersion = 1;
inline constexpr std::uint16_t kDefaultLanDiscoveryPort = 7778;
inline constexpr std::size_t kMaxLanServerNameLength = 64;

/// Dados anunciados por um servidor na rede local.
struct LanServerInfo {
    std::string address{};      ///< Preenchido pelo browser com o IP de origem do beacon.
    std::uint16_t gamePort{7777};
    std::uint16_t playerCount{0};
    std::uint16_t maxConnections{32};
    std::uint16_t activeSessions{0};
    std::string serverName{};
};

/// Registro retornado pelo browser com o instante da última resposta recebida.
struct DiscoveredLanServer {
    LanServerInfo info{};
    std::chrono::steady_clock::time_point lastSeen{};
};

/// Serializa um beacon LAN em formato binário compacto (little-endian).
std::vector<std::uint8_t> encodeLanBeacon(const LanServerInfo& info);

/// Desserializa um beacon LAN validando assinatura mágica e versão.
bool decodeLanBeacon(const std::vector<std::uint8_t>& bytes, LanServerInfo& outInfo);

/// Emissor UDP não bloqueante usado pelo servidor dedicado para anunciar presença na LAN.
class LanDiscoveryAdvertiser {
public:
    LanDiscoveryAdvertiser();
    ~LanDiscoveryAdvertiser();

    LanDiscoveryAdvertiser(const LanDiscoveryAdvertiser&) = delete;
    LanDiscoveryAdvertiser& operator=(const LanDiscoveryAdvertiser&) = delete;

    /// Abre o socket UDP de broadcast.
    bool start(std::uint16_t discoveryPort = kDefaultLanDiscoveryPort);

    /// Fecha o socket UDP.
    void stop();

    /// Indica se o emissor está ativo.
    bool isRunning() const noexcept;

    /// Envia um beacon com o estado atual do servidor (`255.255.255.255`, ou `targetAddress` em testes).
    bool broadcast(const LanServerInfo& info, std::string_view targetAddress = "255.255.255.255");

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

/// Receptor UDP não bloqueante usado pelo cliente para descobrir servidores na LAN sem digitar IP.
class LanDiscoveryBrowser {
public:
    LanDiscoveryBrowser();
    ~LanDiscoveryBrowser();

    LanDiscoveryBrowser(const LanDiscoveryBrowser&) = delete;
    LanDiscoveryBrowser& operator=(const LanDiscoveryBrowser&) = delete;

    /// Abre o socket UDP ouvindo na porta de descoberta com `SO_REUSEADDR`.
    bool start(std::uint16_t discoveryPort = kDefaultLanDiscoveryPort);

    /// Fecha o socket e limpa a lista de servidores.
    void stop();

    /// Indica se o receptor está ativo.
    bool isRunning() const noexcept;

    /// Drena beacons recebidos sem bloquear e remove servidores expirados (`ttl`).
    void poll(std::chrono::seconds ttl = std::chrono::seconds(8));

    /// Lista atual de servidores descobertos na rede local.
    std::vector<DiscoveredLanServer> servers() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nimbo::networking
