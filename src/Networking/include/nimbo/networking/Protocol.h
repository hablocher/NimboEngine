/**
 * @file
 * @brief Protocolo binário compacto e versionado para comunicação cliente-servidor.
 * Evita dependência de endianness ambígua usando leitura/escrita little-endian explícita.
 */
#pragma once

#include "nimbo/networking/Networking.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace nimbo::networking {

inline constexpr std::uint32_t kProtocolMagic = 0x4F424D4EU; // "NMBO" em little-endian
inline constexpr std::uint16_t kProtocolVersion = 1;

/// Tipos de mensagem do protocolo binário da NimboEngine.
enum class MessageType : std::uint8_t {
    Welcome = 1,          ///< Servidor -> Cliente: confirma PeerId e tick rate.
    PlayerInput = 2,      ///< Cliente -> Servidor: intenções de movimento/ação do frame.
    PlayerSnapshot = 3,   ///< Servidor -> Clientes: posição/rotação/vida autoritativas.
    ServerNotice = 4,     ///< Servidor -> Clientes: aviso textual curto (pt-BR).
    DestructionEvent = 5, ///< Servidor -> Clientes: evento de destruição de alvo.
    MonsterSnapshot = 6,  ///< Host -> Clientes (via Relay): estado e ação sincronizados de um NPC.
    WeaponFire = 7,       ///< Jogador -> Sala (via Relay): efeito/traçante de disparo.
    MonsterSpell = 8      ///< Host -> Clientes (via Relay): projétil mágico disparado por NPC.
};

/// Cabeçalho fixo presente no início de todo pacote binário.
struct PacketHeader {
    std::uint32_t magic{kProtocolMagic};
    std::uint16_t version{kProtocolVersion};
    MessageType type{MessageType::ServerNotice};
    std::uint32_t sequence{0};
};

/// Pacote compacto de entrada do jogador enviado do cliente ao servidor.
struct PlayerInputPacket {
    std::uint32_t tick{0};
    float moveForward{0.0F};
    float moveRight{0.0F};
    float yaw{0.0F};
    float pitch{0.0F};
    std::uint8_t flags{0}; ///< Bits: 1=pulo, 2=corrida, 4=agachado, 8=disparo.
};

/// Pacote compacto de estado autoritativo do jogador enviado pelo servidor.
struct PlayerSnapshotPacket {
    std::uint32_t tick{0};
    PeerId peerId{kInvalidPeerId};
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
    float yaw{0.0F};
    float pitch{0.0F};
    float health{100.0F};
};

/// Snapshot compacto de NPC/monstro replicado pelo host da sala.
struct MonsterSnapshotPacket {
    std::uint32_t monsterId{0};
    std::string type{};
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
    float yaw{0.0F};
    float health{100.0F};
    float maxHealth{100.0F};
    bool alive{true};
    std::uint8_t action{0}; ///< 0=Repouso, 1=Movimento, 2=Ataque, 3=Dano, 4=Derrota.
};

/// Evento de magia/projétil disparado por um NPC no host e replicado aos clientes.
struct MonsterSpellPacket {
    float originX{0.0F};
    float originY{0.0F};
    float originZ{0.0F};
    float dirX{0.0F};
    float dirY{0.0F};
    float dirZ{1.0F};
    float speed{16.0F};
    float damage{16.0F};
    float radius{0.35F};
    float colorR{1.0F};
    float colorG{0.5F};
    float colorB{0.1F};
    std::string material{};
    std::string sourceName{};
};

/// Evento compacto de disparo replicado para efeitos/traçantes nos demais clientes da sala.
struct WeaponFirePacket {
    PeerId peerId{kInvalidPeerId};
    std::uint8_t weaponKind{0};
    float originX{0.0F};
    float originY{0.0F};
    float originZ{0.0F};
    float endX{0.0F};
    float endY{0.0F};
    float endZ{0.0F};
};

/// Pacote de boas-vindas enviado pelo servidor após conexão do cliente.
struct WelcomePacket {
    PeerId assignedPeerId{kInvalidPeerId};
    std::uint16_t tickRateHz{20};
    std::string serverName{};
};

namespace detail {

inline void writeU8(std::vector<std::uint8_t>& out, std::uint8_t value) {
    out.push_back(value);
}

inline void writeU16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
}

inline void writeU32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 24U) & 0xFFU));
}

inline void writeF32(std::vector<std::uint8_t>& out, float value) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    writeU32(out, bits);
}

inline bool readU8(const std::vector<std::uint8_t>& in, std::size_t& offset, std::uint8_t& value) {
    if (offset + 1 > in.size()) return false;
    value = in[offset++];
    return true;
}

inline bool readU16(const std::vector<std::uint8_t>& in, std::size_t& offset, std::uint16_t& value) {
    if (offset + 2 > in.size()) return false;
    value = static_cast<std::uint16_t>(in[offset]) |
            (static_cast<std::uint16_t>(in[offset + 1]) << 8U);
    offset += 2;
    return true;
}

inline bool readU32(const std::vector<std::uint8_t>& in, std::size_t& offset, std::uint32_t& value) {
    if (offset + 4 > in.size()) return false;
    value = static_cast<std::uint32_t>(in[offset]) |
            (static_cast<std::uint32_t>(in[offset + 1]) << 8U) |
            (static_cast<std::uint32_t>(in[offset + 2]) << 16U) |
            (static_cast<std::uint32_t>(in[offset + 3]) << 24U);
    offset += 4;
    return true;
}

inline bool readF32(const std::vector<std::uint8_t>& in, std::size_t& offset, float& value) {
    std::uint32_t bits = 0;
    if (!readU32(in, offset, bits)) return false;
    std::memcpy(&value, &bits, sizeof(value));
    return true;
}

inline void writeHeader(std::vector<std::uint8_t>& out, MessageType type, std::uint32_t sequence) {
    writeU32(out, kProtocolMagic);
    writeU16(out, kProtocolVersion);
    writeU8(out, static_cast<std::uint8_t>(type));
    writeU32(out, sequence);
}

inline bool readHeader(const std::vector<std::uint8_t>& in, std::size_t& offset, PacketHeader& header) {
    std::uint8_t rawType = 0;
    if (!readU32(in, offset, header.magic) ||
        !readU16(in, offset, header.version) ||
        !readU8(in, offset, rawType) ||
        !readU32(in, offset, header.sequence)) {
        return false;
    }
    if (header.magic != kProtocolMagic || header.version != kProtocolVersion) return false;
    if (rawType < static_cast<std::uint8_t>(MessageType::Welcome) ||
        rawType > static_cast<std::uint8_t>(MessageType::MonsterSpell)) {
        return false;
    }
    header.type = static_cast<MessageType>(rawType);
    return true;
}

} // namespace detail

/// Inspeciona apenas o cabeçalho do pacote binário sem consumir o payload.
inline bool peekPacketHeader(const std::vector<std::uint8_t>& buffer, PacketHeader& header) {
    std::size_t offset = 0;
    return detail::readHeader(buffer, offset, header);
}

/// Serializa um pacote de boas-vindas do servidor.
inline std::vector<std::uint8_t> encodeWelcome(const WelcomePacket& packet, std::uint32_t sequence = 0) {
    std::vector<std::uint8_t> out;
    detail::writeHeader(out, MessageType::Welcome, sequence);
    detail::writeU32(out, packet.assignedPeerId);
    detail::writeU16(out, packet.tickRateHz);
    const std::uint16_t len = static_cast<std::uint16_t>(std::min<std::size_t>(packet.serverName.size(), 128));
    detail::writeU16(out, len);
    out.insert(out.end(), packet.serverName.begin(), packet.serverName.begin() + len);
    return out;
}

/// Decodifica um pacote de boas-vindas validando cabeçalho e tamanho.
inline bool decodeWelcome(const std::vector<std::uint8_t>& buffer, WelcomePacket& packet) {
    std::size_t offset = 0;
    PacketHeader header{};
    if (!detail::readHeader(buffer, offset, header) || header.type != MessageType::Welcome) return false;
    std::uint16_t len = 0;
    if (!detail::readU32(buffer, offset, packet.assignedPeerId) ||
        !detail::readU16(buffer, offset, packet.tickRateHz) ||
        !detail::readU16(buffer, offset, len)) {
        return false;
    }
    if (offset + len != buffer.size()) return false;
    packet.serverName.assign(reinterpret_cast<const char*>(buffer.data() + offset), len);
    return true;
}

/// Serializa um pacote de entrada do jogador.
inline std::vector<std::uint8_t> encodePlayerInput(const PlayerInputPacket& packet, std::uint32_t sequence = 0) {
    std::vector<std::uint8_t> out;
    detail::writeHeader(out, MessageType::PlayerInput, sequence);
    detail::writeU32(out, packet.tick);
    detail::writeF32(out, packet.moveForward);
    detail::writeF32(out, packet.moveRight);
    detail::writeF32(out, packet.yaw);
    detail::writeF32(out, packet.pitch);
    detail::writeU8(out, packet.flags);
    return out;
}

/// Decodifica um pacote de entrada do jogador validando cabeçalho e tamanho exato.
inline bool decodePlayerInput(const std::vector<std::uint8_t>& buffer, PlayerInputPacket& packet) {
    std::size_t offset = 0;
    PacketHeader header{};
    if (!detail::readHeader(buffer, offset, header) || header.type != MessageType::PlayerInput) return false;
    if (!detail::readU32(buffer, offset, packet.tick) ||
        !detail::readF32(buffer, offset, packet.moveForward) ||
        !detail::readF32(buffer, offset, packet.moveRight) ||
        !detail::readF32(buffer, offset, packet.yaw) ||
        !detail::readF32(buffer, offset, packet.pitch) ||
        !detail::readU8(buffer, offset, packet.flags)) {
        return false;
    }
    return offset == buffer.size();
}

/// Serializa um snapshot autoritativo de jogador.
inline std::vector<std::uint8_t> encodePlayerSnapshot(const PlayerSnapshotPacket& packet, std::uint32_t sequence = 0) {
    std::vector<std::uint8_t> out;
    detail::writeHeader(out, MessageType::PlayerSnapshot, sequence);
    detail::writeU32(out, packet.tick);
    detail::writeU32(out, packet.peerId);
    detail::writeF32(out, packet.x);
    detail::writeF32(out, packet.y);
    detail::writeF32(out, packet.z);
    detail::writeF32(out, packet.yaw);
    detail::writeF32(out, packet.pitch);
    detail::writeF32(out, packet.health);
    return out;
}

/// Decodifica um snapshot autoritativo de jogador validando cabeçalho e tamanho exato.
inline bool decodePlayerSnapshot(const std::vector<std::uint8_t>& buffer, PlayerSnapshotPacket& packet) {
    std::size_t offset = 0;
    PacketHeader header{};
    if (!detail::readHeader(buffer, offset, header) || header.type != MessageType::PlayerSnapshot) return false;
    if (!detail::readU32(buffer, offset, packet.tick) ||
        !detail::readU32(buffer, offset, packet.peerId) ||
        !detail::readF32(buffer, offset, packet.x) ||
        !detail::readF32(buffer, offset, packet.y) ||
        !detail::readF32(buffer, offset, packet.z) ||
        !detail::readF32(buffer, offset, packet.yaw) ||
        !detail::readF32(buffer, offset, packet.pitch) ||
        !detail::readF32(buffer, offset, packet.health)) {
        return false;
    }
    return offset == buffer.size();
}

/// Serializa um aviso textual curto enviado pelo servidor.
inline std::vector<std::uint8_t> encodeServerNotice(std::string_view message, std::uint32_t sequence = 0) {
    std::vector<std::uint8_t> out;
    detail::writeHeader(out, MessageType::ServerNotice, sequence);
    const std::uint16_t len = static_cast<std::uint16_t>(std::min<std::size_t>(message.size(), 512));
    detail::writeU16(out, len);
    out.insert(out.end(), message.begin(), message.begin() + len);
    return out;
}

/// Decodifica um aviso textual enviado pelo servidor.
inline bool decodeServerNotice(const std::vector<std::uint8_t>& buffer, std::string& message) {
    std::size_t offset = 0;
    PacketHeader header{};
    if (!detail::readHeader(buffer, offset, header) || header.type != MessageType::ServerNotice) return false;
    std::uint16_t len = 0;
    if (!detail::readU16(buffer, offset, len) || offset + len != buffer.size()) return false;
    message.assign(reinterpret_cast<const char*>(buffer.data() + offset), len);
    return true;
}

/// Serializa snapshot de NPC/monstro replicado pelo host da sala.
inline std::vector<std::uint8_t> encodeMonsterSnapshot(const MonsterSnapshotPacket& packet, std::uint32_t sequence = 0) {
    std::vector<std::uint8_t> out;
    detail::writeHeader(out, MessageType::MonsterSnapshot, sequence);
    detail::writeU32(out, packet.monsterId);
    const std::uint16_t len = static_cast<std::uint16_t>(std::min<std::size_t>(packet.type.size(), 64));
    detail::writeU16(out, len);
    out.insert(out.end(), packet.type.begin(), packet.type.begin() + len);
    detail::writeF32(out, packet.x);
    detail::writeF32(out, packet.y);
    detail::writeF32(out, packet.z);
    detail::writeF32(out, packet.yaw);
    detail::writeF32(out, packet.health);
    detail::writeF32(out, packet.maxHealth);
    detail::writeU8(out, packet.alive ? 1U : 0U);
    detail::writeU8(out, packet.action);
    return out;
}

/// Decodifica snapshot de NPC/monstro validando cabeçalho e tamanho exato.
inline bool decodeMonsterSnapshot(const std::vector<std::uint8_t>& buffer, MonsterSnapshotPacket& packet) {
    std::size_t offset = 0;
    PacketHeader header{};
    if (!detail::readHeader(buffer, offset, header) || header.type != MessageType::MonsterSnapshot) return false;
    std::uint16_t len = 0;
    std::uint8_t alive = 0;
    if (!detail::readU32(buffer, offset, packet.monsterId) ||
        !detail::readU16(buffer, offset, len) || len > 64 || offset + len > buffer.size()) {
        return false;
    }
    packet.type.assign(reinterpret_cast<const char*>(buffer.data() + offset), len);
    offset += len;
    if (!detail::readF32(buffer, offset, packet.x) ||
        !detail::readF32(buffer, offset, packet.y) ||
        !detail::readF32(buffer, offset, packet.z) ||
        !detail::readF32(buffer, offset, packet.yaw) ||
        !detail::readF32(buffer, offset, packet.health) ||
        !detail::readF32(buffer, offset, packet.maxHealth) ||
        !detail::readU8(buffer, offset, alive) ||
        !detail::readU8(buffer, offset, packet.action)) {
        return false;
    }
    packet.alive = (alive != 0U);
    return offset == buffer.size();
}

/// Serializa evento de disparo para traçantes/efeitos nos demais clientes da sala.
inline std::vector<std::uint8_t> encodeWeaponFire(const WeaponFirePacket& packet, std::uint32_t sequence = 0) {
    std::vector<std::uint8_t> out;
    detail::writeHeader(out, MessageType::WeaponFire, sequence);
    detail::writeU32(out, packet.peerId);
    detail::writeU8(out, packet.weaponKind);
    detail::writeF32(out, packet.originX);
    detail::writeF32(out, packet.originY);
    detail::writeF32(out, packet.originZ);
    detail::writeF32(out, packet.endX);
    detail::writeF32(out, packet.endY);
    detail::writeF32(out, packet.endZ);
    return out;
}

/// Decodifica evento de disparo validando cabeçalho e tamanho exato.
inline bool decodeWeaponFire(const std::vector<std::uint8_t>& buffer, WeaponFirePacket& packet) {
    std::size_t offset = 0;
    PacketHeader header{};
    if (!detail::readHeader(buffer, offset, header) || header.type != MessageType::WeaponFire) return false;
    if (!detail::readU32(buffer, offset, packet.peerId) ||
        !detail::readU8(buffer, offset, packet.weaponKind) ||
        !detail::readF32(buffer, offset, packet.originX) ||
        !detail::readF32(buffer, offset, packet.originY) ||
        !detail::readF32(buffer, offset, packet.originZ) ||
        !detail::readF32(buffer, offset, packet.endX) ||
        !detail::readF32(buffer, offset, packet.endY) ||
        !detail::readF32(buffer, offset, packet.endZ)) {
        return false;
    }
    return offset == buffer.size();
}

/// Serializa evento de magia/projétil de NPC disparado pelo host.
inline std::vector<std::uint8_t> encodeMonsterSpell(const MonsterSpellPacket& packet, std::uint32_t sequence = 0) {
    std::vector<std::uint8_t> out;
    detail::writeHeader(out, MessageType::MonsterSpell, sequence);
    detail::writeF32(out, packet.originX);
    detail::writeF32(out, packet.originY);
    detail::writeF32(out, packet.originZ);
    detail::writeF32(out, packet.dirX);
    detail::writeF32(out, packet.dirY);
    detail::writeF32(out, packet.dirZ);
    detail::writeF32(out, packet.speed);
    detail::writeF32(out, packet.damage);
    detail::writeF32(out, packet.radius);
    detail::writeF32(out, packet.colorR);
    detail::writeF32(out, packet.colorG);
    detail::writeF32(out, packet.colorB);
    const std::uint16_t matLen = static_cast<std::uint16_t>(std::min<std::size_t>(packet.material.size(), 64));
    detail::writeU16(out, matLen);
    out.insert(out.end(), packet.material.begin(), packet.material.begin() + matLen);
    const std::uint16_t srcLen = static_cast<std::uint16_t>(std::min<std::size_t>(packet.sourceName.size(), 64));
    detail::writeU16(out, srcLen);
    out.insert(out.end(), packet.sourceName.begin(), packet.sourceName.begin() + srcLen);
    return out;
}

/// Decodifica evento de magia/projétil de NPC validando cabeçalho e tamanho exato.
inline bool decodeMonsterSpell(const std::vector<std::uint8_t>& buffer, MonsterSpellPacket& packet) {
    std::size_t offset = 0;
    PacketHeader header{};
    if (!detail::readHeader(buffer, offset, header) || header.type != MessageType::MonsterSpell) return false;
    std::uint16_t matLen = 0;
    std::uint16_t srcLen = 0;
    if (!detail::readF32(buffer, offset, packet.originX) ||
        !detail::readF32(buffer, offset, packet.originY) ||
        !detail::readF32(buffer, offset, packet.originZ) ||
        !detail::readF32(buffer, offset, packet.dirX) ||
        !detail::readF32(buffer, offset, packet.dirY) ||
        !detail::readF32(buffer, offset, packet.dirZ) ||
        !detail::readF32(buffer, offset, packet.speed) ||
        !detail::readF32(buffer, offset, packet.damage) ||
        !detail::readF32(buffer, offset, packet.radius) ||
        !detail::readF32(buffer, offset, packet.colorR) ||
        !detail::readF32(buffer, offset, packet.colorG) ||
        !detail::readF32(buffer, offset, packet.colorB) ||
        !detail::readU16(buffer, offset, matLen) || matLen > 64 || offset + matLen > buffer.size()) {
        return false;
    }
    packet.material.assign(reinterpret_cast<const char*>(buffer.data() + offset), matLen);
    offset += matLen;
    if (!detail::readU16(buffer, offset, srcLen) || srcLen > 64 || offset + srcLen > buffer.size()) {
        return false;
    }
    packet.sourceName.assign(reinterpret_cast<const char*>(buffer.data() + offset), srcLen);
    offset += srcLen;
    return offset == buffer.size();
}

} // namespace nimbo::networking
