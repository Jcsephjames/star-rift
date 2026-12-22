#pragma once
#include "classicRift.hpp"
#include "enemies.hpp"
#include "score.hpp"

namespace score {
inline Voice factionVoice(ShipAllegiance faction) {
    switch (faction) {
        case ShipAllegiance::EMPIRE: return Voice::Foundry;
        case ShipAllegiance::OUTCASTS: return Voice::Outcasts;
        default: return Voice::Relay;
    }
}

inline Cue forWave(int wave, bool hunt, bool challenge, const RiftEncounterStatus& status, bool drafting,
                   ShipAllegiance pilot, ShipAllegiance rival) {
    // A defeated leader can leave time on the wave clock. Resolve the music
    // then, while keeping a living boss at full intensity past the timer.
    const Part encounter = status.boss ? Part::Boss : status.bossIncoming ? Part::Warning : Part::Clear;
    Cue cue{0, encounter, factionVoice(pilot), factionVoice(rival)};
    if (wave < 1) wave = 1;
    if (hunt) {
        // Vex arrives after five patrols, one later than the Arcade wing leader.
        constexpr Part patrol[] = {Part::Drift, Part::Pulse, Part::Chase, Part::Chase, Part::Approach};
        static_assert(std::size(patrol) == RAIDER_HUNT_WAVES);
        cue.theme = 1;
        if (wave <= RAIDER_HUNT_WAVES) cue.part = patrol[wave - 1];
    } else if (challenge) {
        // The challenge jumps straight from the wave 19 patrol to the wave 5 ace.
        if (wave == WING_LEADER_CHALLENGE_SQUAD_WAVE) cue.part = Part::Approach;
    } else {
        const int index = GetRiftCycleWave(wave) - 1;
        const Part arc[] = {Part::Drift, Part::Pulse, Part::Chase, Part::Approach, encounter};
        static_assert(std::size(arc) == RIFT_WING_WAVE);
        cue.theme = static_cast<unsigned char>(index / RIFT_WING_WAVE);
        cue.part = arc[index % RIFT_WING_WAVE];
        // Waves five and fifteen are still patrols in Classic. Never play the
        // boss-clear sting while the player is in the middle of a dogfight.
        if (classicRiftFight && (index + 1 == RIFT_WING_WAVE || index + 1 == RIFT_ADMIRAL_WAVE))
            cue.part = Part::Chase;
    }
    if (cue.part == Part::Warning) {
        // The portal clock stops during choices and can wait for an enemy slot.
        // Keep the faction loop going until the one-shot rise can run in time.
        if (drafting || status.arrivalProgress >= 1.f) cue.part = Part::Approach;
        else cue.warningOffset = status.warningElapsed;
    }
    return cue;
}
}
