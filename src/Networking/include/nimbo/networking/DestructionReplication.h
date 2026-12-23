#pragma once

#include "nimbo/gameplay/Destruction.h"

#include <cstdint>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>

namespace nimbo::networking {

/// Pacote compacto de evento de destruição; sons e efeitos são reconstruídos pelo perfil do material.
struct DestructionEventPacket {
    std::uint64_t sequence{0};
    std::uint32_t targetId{0};
    gameplay::MaterialKind material{gameplay::MaterialKind::Concrete};
    gameplay::DamageType damageType{gameplay::DamageType::Kinetic};
    gameplay::DestructionState previousState{gameplay::DestructionState::Intact};
    gameplay::DestructionState state{gameplay::DestructionState::Intact};
    std::uint32_t fragmentsCreated{0};
};

/// Converte um evento local em pacote serializável.
inline DestructionEventPacket packetFromEvent(const gameplay::DestructionEvent& event) {
    return {
        event.sequence,
        event.targetId,
        event.material,
        event.damageType,
        event.previousState,
        event.state,
        event.fragmentsCreated};
}

/// Serializa o pacote em formato textual versionado.
inline std::string encode(const DestructionEventPacket& packet) {
    std::ostringstream output;
    output << "NIMBO_DESTRUCTION 1 " << packet.sequence << ' ' << packet.targetId << ' '
           << static_cast<unsigned int>(packet.material) << ' '
           << static_cast<unsigned int>(packet.damageType) << ' '
           << static_cast<unsigned int>(packet.previousState) << ' '
           << static_cast<unsigned int>(packet.state) << ' '
           << packet.fragmentsCreated;
    return output.str();
}

/// Decodifica e rejeita cabeçalho, versão, enums ou campos inválidos.
inline bool decode(std::string_view encoded, DestructionEventPacket& packet) {
    std::istringstream input{std::string(encoded)};
    std::string header;
    int version = 0;
    unsigned int material = 0;
    unsigned int damageType = 0;
    unsigned int previousState = 0;
    unsigned int state = 0;
    if (!(input >> header >> version >> packet.sequence >> packet.targetId >> material >> damageType
          >> previousState >> state >> packet.fragmentsCreated)
        || header != "NIMBO_DESTRUCTION" || version != 1
        || material > static_cast<unsigned int>(gameplay::MaterialKind::Glass)
        || damageType >= static_cast<unsigned int>(gameplay::DamageType::Count)
        || previousState > static_cast<unsigned int>(gameplay::DestructionState::Debris)
        || state > static_cast<unsigned int>(gameplay::DestructionState::Debris)) {
        return false;
    }
    std::string trailing;
    if (input >> trailing) {
        return false;
    }
    packet.material = static_cast<gameplay::MaterialKind>(material);
    packet.damageType = static_cast<gameplay::DamageType>(damageType);
    packet.previousState = static_cast<gameplay::DestructionState>(previousState);
    packet.state = static_cast<gameplay::DestructionState>(state);
    return true;
}

/// Reconstitui o evento e recupera sons/efeitos a partir do perfil do material.
inline gameplay::DestructionEvent eventFromPacket(const DestructionEventPacket& packet) {
    const auto profile = gameplay::materialProfile(packet.material);
    return {
        packet.sequence,
        packet.targetId,
        packet.material,
        packet.damageType,
        packet.previousState,
        packet.state,
        packet.fragmentsCreated,
        profile.impactSound,
        profile.destructionSound,
        profile.impactEffect,
        profile.destructionEffect};
}

} // namespace nimbo::networking
