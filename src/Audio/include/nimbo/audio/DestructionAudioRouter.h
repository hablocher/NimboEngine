#pragma once

#include "nimbo/audio/Audio.h"
#include "nimbo/gameplay/Destruction.h"

#include <cstdint>
#include <vector>

namespace nimbo::audio {

/// Traduz eventos de destruição em sons de impacto e destruição sem acoplar gameplay ao backend de áudio.
class DestructionAudioRouter {
public:
    /// Consome eventos e retorna a última sequência processada.
    std::uint64_t consume(
        const std::vector<gameplay::DestructionEvent>& events,
        std::uint64_t lastSequence,
        IAudio& audio) const {
        std::uint64_t consumedSequence = lastSequence;
        for (const gameplay::DestructionEvent& event : events) {
            audio.play(event.impactSound, AudioProperties{});
            if (event.state == gameplay::DestructionState::Destroyed) {
                audio.play(event.destructionSound, AudioProperties{});
            }
            consumedSequence = event.sequence;
        }
        return consumedSequence;
    }
};

} // namespace nimbo::audio
