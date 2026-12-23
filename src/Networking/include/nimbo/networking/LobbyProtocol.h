/**
 * @file
 * @brief Protocolo binário V1 de Lobby e Relay por código de sessão (redes locais).
 * Projetado para que o servidor dedicado não precise de mapas nem assets: o criador
 * da sala informa metadados (gameId, versão, mapId, mapHash) e atua como host lógico.
 */
#pragma once

#include "nimbo/networking/Protocol.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace nimbo::networking {

inline constexpr std::uint16_t kLobbyProtocolVersion = 1;
inline constexpr std::uint8_t kMaxPlayersPerSession = 8;
inline constexpr std::uint16_t kDefaultMaxServerConnections = 32;

/// Tipos de mensagem do protocolo de Lobby + Relay.
enum class LobbyMessageType : std::uint8_t {
    CreateSession = 20,      ///< Cliente -> Servidor: cria sala e envia metadados do mapa.
    SessionCreated = 21,     ///< Servidor -> Criador: retorna o código da sala criada.
    ListSessions = 22,       ///< Cliente -> Servidor: solicita lista de salas públicas ativas.
    SessionList = 23,        ///< Servidor -> Cliente: retorna salas públicas disponíveis.
    JoinSession = 24,        ///< Cliente -> Servidor: solicita entrada em sala por código.
    SessionJoined = 25,      ///< Servidor -> Cliente: confirma entrada com metadados da sala.
    JoinRejected = 26,       ///< Servidor -> Cliente: rejeita entrada com motivo legível (pt-BR).
    LeaveSession = 27,       ///< Cliente -> Servidor: sai da sala atual.
    SessionBroadcast = 28,   ///< Servidor -> Todos: avisa criação/atualização/encerramento de sala pública.
    RelayPacket = 29         ///< Cliente <-> Servidor <-> Cliente: repassa payload apenas dentro da mesma sala.
};

/// Ação anunciada em um evento `SessionBroadcast`.
enum class SessionBroadcastAction : std::uint8_t {
    Created = 0,
    Updated = 1,
    Closed = 2
};

/// Metadados públicos e de compatibilidade de uma sessão.
struct SessionMetadata {
    std::string sessionId{};     ///< Código curto e legível (ex.: "K7M-4P2").
    std::string name{};          ///< Nome exibido no lobby.
    std::string gameId{};        ///< Identificador do jogo (evita misturar clientes diferentes).
    std::string gameVersion{};   ///< Versão do jogo/protocolo de gameplay.
    std::string mapId{};         ///< Identificador/nome do mapa carregado pelo host.
    std::uint32_t mapHash{0};    ///< Hash/CRC32 do mapa para validar compatibilidade.
    PeerId hostPeerId{kInvalidPeerId};
    std::uint8_t playerCount{0};
    std::uint8_t maxPlayers{kMaxPlayersPerSession};
    bool isPublic{true};
};

/// Solicitação de criação de sala enviada pelo cliente.
struct CreateSessionRequest {
    std::string name{};
    std::string gameId{};
    std::string gameVersion{};
    std::string mapId{};
    std::uint32_t mapHash{0};
    std::uint8_t maxPlayers{kMaxPlayersPerSession};
    bool isPublic{true};
};

/// Solicitação de entrada em uma sala existente.
struct JoinSessionRequest {
    std::string sessionId{};
    std::string gameId{};
    std::string gameVersion{};
    std::uint32_t mapHash{0};
};

/// Pacote de relay isolado dentro de uma mesma sala (`targetPeerId == 0` = broadcast para a sala).
struct RelayPacket {
    std::string sessionId{};
    PeerId senderPeerId{kInvalidPeerId};
    PeerId targetPeerId{kInvalidPeerId};
    std::vector<std::uint8_t> data{};
};

/// Gera um código curto legível no formato `XXX-XXX` sem caracteres ambíguos (`0/O/1/I`).
inline std::string generateSessionCode(std::uint64_t seed) {
    static constexpr std::string_view kAlphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    std::string code;
    code.reserve(7);
    std::uint64_t state = seed ^ 0x9E3779B97F4A7C15ULL;
    for (int i = 0; i < 6; ++i) {
        if (i == 3) code.push_back('-');
        state ^= state << 13U;
        state ^= state >> 7U;
        state ^= state << 17U;
        code.push_back(kAlphabet[static_cast<std::size_t>(state % kAlphabet.size())]);
    }
    return code;
}

namespace lobby_detail {

inline void writeString(std::vector<std::uint8_t>& out, std::string_view value, std::size_t maxLen = 128) {
    const std::uint16_t len = static_cast<std::uint16_t>(std::min(value.size(), maxLen));
    detail::writeU16(out, len);
    out.insert(out.end(), value.begin(), value.begin() + len);
}

inline bool readString(const std::vector<std::uint8_t>& in, std::size_t& offset, std::string& out, std::size_t maxLen = 128) {
    std::uint16_t len = 0;
    if (!detail::readU16(in, offset, len) || len > maxLen || offset + len > in.size()) return false;
    out.assign(reinterpret_cast<const char*>(in.data() + offset), len);
    offset += len;
    return true;
}

inline void writeLobbyHeader(std::vector<std::uint8_t>& out, LobbyMessageType type, std::uint32_t sequence) {
    detail::writeU32(out, kProtocolMagic);
    detail::writeU16(out, kLobbyProtocolVersion);
    detail::writeU8(out, static_cast<std::uint8_t>(type));
    detail::writeU32(out, sequence);
}

inline bool readLobbyHeader(const std::vector<std::uint8_t>& in, std::size_t& offset, LobbyMessageType& type, std::uint32_t& sequence) {
    std::uint32_t magic = 0;
    std::uint16_t version = 0;
    std::uint8_t rawType = 0;
    if (!detail::readU32(in, offset, magic) ||
        !detail::readU16(in, offset, version) ||
        !detail::readU8(in, offset, rawType) ||
        !detail::readU32(in, offset, sequence)) {
        return false;
    }
    if (magic != kProtocolMagic || version != kLobbyProtocolVersion) return false;
    if (rawType < static_cast<std::uint8_t>(LobbyMessageType::CreateSession) ||
        rawType > static_cast<std::uint8_t>(LobbyMessageType::RelayPacket)) {
        return false;
    }
    type = static_cast<LobbyMessageType>(rawType);
    return true;
}

inline void writeMetadata(std::vector<std::uint8_t>& out, const SessionMetadata& meta) {
    writeString(out, meta.sessionId, 16);
    writeString(out, meta.name, 64);
    writeString(out, meta.gameId, 64);
    writeString(out, meta.gameVersion, 32);
    writeString(out, meta.mapId, 64);
    detail::writeU32(out, meta.mapHash);
    detail::writeU32(out, meta.hostPeerId);
    detail::writeU8(out, meta.playerCount);
    detail::writeU8(out, meta.maxPlayers);
    detail::writeU8(out, meta.isPublic ? 1U : 0U);
}

inline bool readMetadata(const std::vector<std::uint8_t>& in, std::size_t& offset, SessionMetadata& meta) {
    std::uint8_t pub = 0;
    if (!readString(in, offset, meta.sessionId, 16) ||
        !readString(in, offset, meta.name, 64) ||
        !readString(in, offset, meta.gameId, 64) ||
        !readString(in, offset, meta.gameVersion, 32) ||
        !readString(in, offset, meta.mapId, 64) ||
        !detail::readU32(in, offset, meta.mapHash) ||
        !detail::readU32(in, offset, meta.hostPeerId) ||
        !detail::readU8(in, offset, meta.playerCount) ||
        !detail::readU8(in, offset, meta.maxPlayers) ||
        !detail::readU8(in, offset, pub)) {
        return false;
    }
    meta.isPublic = (pub != 0U);
    return true;
}

} // namespace lobby_detail

/// Inspeciona o tipo de mensagem de lobby sem consumir o payload.
inline bool peekLobbyMessageType(const std::vector<std::uint8_t>& buffer, LobbyMessageType& type) {
    std::size_t offset = 0;
    std::uint32_t seq = 0;
    return lobby_detail::readLobbyHeader(buffer, offset, type, seq);
}

inline std::vector<std::uint8_t> encodeCreateSession(const CreateSessionRequest& req, std::uint32_t seq = 0) {
    std::vector<std::uint8_t> out;
    lobby_detail::writeLobbyHeader(out, LobbyMessageType::CreateSession, seq);
    lobby_detail::writeString(out, req.name, 64);
    lobby_detail::writeString(out, req.gameId, 64);
    lobby_detail::writeString(out, req.gameVersion, 32);
    lobby_detail::writeString(out, req.mapId, 64);
    detail::writeU32(out, req.mapHash);
    detail::writeU8(out, req.maxPlayers);
    detail::writeU8(out, req.isPublic ? 1U : 0U);
    return out;
}

inline bool decodeCreateSession(const std::vector<std::uint8_t>& buffer, CreateSessionRequest& req) {
    std::size_t offset = 0;
    LobbyMessageType type{};
    std::uint32_t seq = 0;
    std::uint8_t pub = 0;
    if (!lobby_detail::readLobbyHeader(buffer, offset, type, seq) || type != LobbyMessageType::CreateSession) return false;
    if (!lobby_detail::readString(buffer, offset, req.name, 64) ||
        !lobby_detail::readString(buffer, offset, req.gameId, 64) ||
        !lobby_detail::readString(buffer, offset, req.gameVersion, 32) ||
        !lobby_detail::readString(buffer, offset, req.mapId, 64) ||
        !detail::readU32(buffer, offset, req.mapHash) ||
        !detail::readU8(buffer, offset, req.maxPlayers) ||
        !detail::readU8(buffer, offset, pub)) {
        return false;
    }
    req.isPublic = (pub != 0U);
    return offset == buffer.size();
}

inline std::vector<std::uint8_t> encodeSessionCreated(const SessionMetadata& meta, std::uint32_t seq = 0) {
    std::vector<std::uint8_t> out;
    lobby_detail::writeLobbyHeader(out, LobbyMessageType::SessionCreated, seq);
    lobby_detail::writeMetadata(out, meta);
    return out;
}

inline bool decodeSessionCreated(const std::vector<std::uint8_t>& buffer, SessionMetadata& meta) {
    std::size_t offset = 0;
    LobbyMessageType type{};
    std::uint32_t seq = 0;
    if (!lobby_detail::readLobbyHeader(buffer, offset, type, seq) || type != LobbyMessageType::SessionCreated) return false;
    return lobby_detail::readMetadata(buffer, offset, meta) && offset == buffer.size();
}

inline std::vector<std::uint8_t> encodeListSessions(std::uint32_t seq = 0) {
    std::vector<std::uint8_t> out;
    lobby_detail::writeLobbyHeader(out, LobbyMessageType::ListSessions, seq);
    return out;
}

inline std::vector<std::uint8_t> encodeSessionList(const std::vector<SessionMetadata>& sessions, std::uint32_t seq = 0) {
    std::vector<std::uint8_t> out;
    lobby_detail::writeLobbyHeader(out, LobbyMessageType::SessionList, seq);
    const std::uint16_t count = static_cast<std::uint16_t>(std::min<std::size_t>(sessions.size(), 64));
    detail::writeU16(out, count);
    for (std::size_t i = 0; i < count; ++i) {
        lobby_detail::writeMetadata(out, sessions[i]);
    }
    return out;
}

inline bool decodeSessionList(const std::vector<std::uint8_t>& buffer, std::vector<SessionMetadata>& sessions) {
    std::size_t offset = 0;
    LobbyMessageType type{};
    std::uint32_t seq = 0;
    std::uint16_t count = 0;
    if (!lobby_detail::readLobbyHeader(buffer, offset, type, seq) || type != LobbyMessageType::SessionList) return false;
    if (!detail::readU16(buffer, offset, count) || count > 64) return false;
    sessions.clear();
    sessions.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        SessionMetadata meta;
        if (!lobby_detail::readMetadata(buffer, offset, meta)) return false;
        sessions.push_back(std::move(meta));
    }
    return offset == buffer.size();
}

inline std::vector<std::uint8_t> encodeJoinSession(const JoinSessionRequest& req, std::uint32_t seq = 0) {
    std::vector<std::uint8_t> out;
    lobby_detail::writeLobbyHeader(out, LobbyMessageType::JoinSession, seq);
    lobby_detail::writeString(out, req.sessionId, 16);
    lobby_detail::writeString(out, req.gameId, 64);
    lobby_detail::writeString(out, req.gameVersion, 32);
    detail::writeU32(out, req.mapHash);
    return out;
}

inline bool decodeJoinSession(const std::vector<std::uint8_t>& buffer, JoinSessionRequest& req) {
    std::size_t offset = 0;
    LobbyMessageType type{};
    std::uint32_t seq = 0;
    if (!lobby_detail::readLobbyHeader(buffer, offset, type, seq) || type != LobbyMessageType::JoinSession) return false;
    if (!lobby_detail::readString(buffer, offset, req.sessionId, 16) ||
        !lobby_detail::readString(buffer, offset, req.gameId, 64) ||
        !lobby_detail::readString(buffer, offset, req.gameVersion, 32) ||
        !detail::readU32(buffer, offset, req.mapHash)) {
        return false;
    }
    return offset == buffer.size();
}

inline std::vector<std::uint8_t> encodeSessionJoined(const SessionMetadata& meta, std::uint32_t seq = 0) {
    std::vector<std::uint8_t> out;
    lobby_detail::writeLobbyHeader(out, LobbyMessageType::SessionJoined, seq);
    lobby_detail::writeMetadata(out, meta);
    return out;
}

inline bool decodeSessionJoined(const std::vector<std::uint8_t>& buffer, SessionMetadata& meta) {
    std::size_t offset = 0;
    LobbyMessageType type{};
    std::uint32_t seq = 0;
    if (!lobby_detail::readLobbyHeader(buffer, offset, type, seq) || type != LobbyMessageType::SessionJoined) return false;
    return lobby_detail::readMetadata(buffer, offset, meta) && offset == buffer.size();
}

inline std::vector<std::uint8_t> encodeJoinRejected(std::string_view reason, std::uint32_t seq = 0) {
    std::vector<std::uint8_t> out;
    lobby_detail::writeLobbyHeader(out, LobbyMessageType::JoinRejected, seq);
    lobby_detail::writeString(out, reason, 256);
    return out;
}

inline bool decodeJoinRejected(const std::vector<std::uint8_t>& buffer, std::string& reason) {
    std::size_t offset = 0;
    LobbyMessageType type{};
    std::uint32_t seq = 0;
    if (!lobby_detail::readLobbyHeader(buffer, offset, type, seq) || type != LobbyMessageType::JoinRejected) return false;
    return lobby_detail::readString(buffer, offset, reason, 256) && offset == buffer.size();
}

inline std::vector<std::uint8_t> encodeLeaveSession(std::uint32_t seq = 0) {
    std::vector<std::uint8_t> out;
    lobby_detail::writeLobbyHeader(out, LobbyMessageType::LeaveSession, seq);
    return out;
}

inline std::vector<std::uint8_t> encodeSessionBroadcast(SessionBroadcastAction action,
                                                        const SessionMetadata& meta,
                                                        std::uint32_t seq = 0) {
    std::vector<std::uint8_t> out;
    lobby_detail::writeLobbyHeader(out, LobbyMessageType::SessionBroadcast, seq);
    detail::writeU8(out, static_cast<std::uint8_t>(action));
    lobby_detail::writeMetadata(out, meta);
    return out;
}

inline bool decodeSessionBroadcast(const std::vector<std::uint8_t>& buffer,
                                   SessionBroadcastAction& action,
                                   SessionMetadata& meta) {
    std::size_t offset = 0;
    LobbyMessageType type{};
    std::uint32_t seq = 0;
    std::uint8_t rawAction = 0;
    if (!lobby_detail::readLobbyHeader(buffer, offset, type, seq) || type != LobbyMessageType::SessionBroadcast) return false;
    if (!detail::readU8(buffer, offset, rawAction) ||
        rawAction > static_cast<std::uint8_t>(SessionBroadcastAction::Closed)) {
        return false;
    }
    action = static_cast<SessionBroadcastAction>(rawAction);
    return lobby_detail::readMetadata(buffer, offset, meta) && offset == buffer.size();
}

inline std::vector<std::uint8_t> encodeRelayPacket(const RelayPacket& packet, std::uint32_t seq = 0) {
    std::vector<std::uint8_t> out;
    lobby_detail::writeLobbyHeader(out, LobbyMessageType::RelayPacket, seq);
    lobby_detail::writeString(out, packet.sessionId, 16);
    detail::writeU32(out, packet.senderPeerId);
    detail::writeU32(out, packet.targetPeerId);
    const std::uint16_t len = static_cast<std::uint16_t>(std::min<std::size_t>(packet.data.size(), 1200));
    detail::writeU16(out, len);
    out.insert(out.end(), packet.data.begin(), packet.data.begin() + len);
    return out;
}

inline bool decodeRelayPacket(const std::vector<std::uint8_t>& buffer, RelayPacket& packet) {
    std::size_t offset = 0;
    LobbyMessageType type{};
    std::uint32_t seq = 0;
    std::uint16_t len = 0;
    if (!lobby_detail::readLobbyHeader(buffer, offset, type, seq) || type != LobbyMessageType::RelayPacket) return false;
    if (!lobby_detail::readString(buffer, offset, packet.sessionId, 16) ||
        !detail::readU32(buffer, offset, packet.senderPeerId) ||
        !detail::readU32(buffer, offset, packet.targetPeerId) ||
        !detail::readU16(buffer, offset, len) ||
        len > 1200 || offset + len != buffer.size()) {
        return false;
    }
    packet.data.assign(buffer.begin() + static_cast<std::ptrdiff_t>(offset), buffer.end());
    return true;
}

} // namespace nimbo::networking
