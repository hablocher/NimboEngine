/**
 * @file
 * @brief Fábrica e contrato público do backend de rede UDP baseado em ENet.
 * Nenhum cabeçalho do ENet é exposto aqui; os detalhes ficam isolados em PIMPL.
 */
#pragma once

#include "nimbo/networking/Networking.h"

#include <memory>

namespace nimbo::networking {

/// Indica se o backend UDP (ENet) foi compilado nesta build da engine.
bool isEnetAvailable() noexcept;

/// Cria uma sessão UDP real (ENet). Retorna `nullptr` se `NIMBO_USE_ENET=OFF`.
std::unique_ptr<INetworkSession> createEnetNetworkSession();

} // namespace nimbo::networking
