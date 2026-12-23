#pragma once

#include <cstdint>
#include <string_view>

namespace nimbo::networking {

/// Parâmetros de uma sessão de rede; a engine ainda fornece apenas o contrato.
struct SessionDescription {
    std::string_view name{};
    std::uint8_t maxPlayers{8};
};

/** @brief Contrato de hospedagem e conexão de sessões; não há backend multiplayer implementado. */
class INetworkSession {
public:
    virtual ~INetworkSession() = default;
    /// Hospeda uma sessão com os parâmetros informados.
    virtual bool host(SessionDescription description) = 0;
    /// Conecta ao endereço informado.
    virtual bool connect(std::string_view address) = 0;
    /// Encerra a sessão ativa.
    virtual void disconnect() = 0;
};

} // namespace nimbo::networking
