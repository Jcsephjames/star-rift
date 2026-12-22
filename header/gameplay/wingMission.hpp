#pragma once

#include "enemies.hpp"
#include <chrono>
#include <iterator>
#include <random>

namespace wingMission {

struct Posting {
    ShipAllegiance rival;
    const char *fleet, *ship;
    const RiftCaptain* pilot;
    const char* briefing;
};

inline constexpr Posting bell{ShipAllegiance::REBELLION, "RELAY", "Dispatch", &ianBell,
                              "Evade his return volley and strike."};
inline constexpr Posting sayer{ShipAllegiance::REBELLION, "RELAY", "Lifeline", &nellSayer,
                              "Track her slide after a close shot."};
inline constexpr Posting krail{ShipAllegiance::EMPIRE, "FOUNDRY", "Black Warrant", &captainKrail,
                              "Flank him during his strafing run."};
inline constexpr Posting harker{ShipAllegiance::EMPIRE, "FOUNDRY", "Furnace Door", &captainHarker,
                              "Dodge his split volley, then strike."};
inline constexpr Posting mox{ShipAllegiance::OUTCASTS, "OUTCASTS", "Loose Change", &captainMox,
                              "Ignore the decoy. Watch your flank."};
inline constexpr Posting dace{ShipAllegiance::OUTCASTS, "OUTCASTS", "Short Count", &captainDace,
                              "Ignore the decoy. Lead his fast pass."};
inline constexpr const Posting* roster[]{&bell, &sayer, &krail, &harker, &mox, &dace};

inline bool eligible(int hull, const Posting* posting) {
    const auto side = Ship::GetAllegianceForType(hull);
    return posting && side != ShipAllegiance::NEUTRAL && side != posting->rival;
}

// Draw only when the board refreshes. Browsing missions must leave combat's RNG alone.
inline const Posting* draw(int hull, const Posting* previous = nullptr) {
    const Posting* choices[std::size(roster)];
    int count = 0;
    for (const auto* posting : roster)
        if (posting != previous && eligible(hull, posting)) choices[count++] = posting;
    if (!count) return eligible(hull, previous) ? previous : nullptr;
    static std::minstd_rand random(static_cast<unsigned>(
        std::chrono::system_clock::now().time_since_epoch().count()));
    return choices[std::uniform_int_distribution<int>(0, count - 1)(random)];
}

// A retry reinitializes combat but keeps the assignment until the pilot returns to the deck.
inline const Posting* active = nullptr;
inline void latch(const Posting* posting) { active = posting; }
inline const Posting* forHull(int hull) { return eligible(hull, active) ? active : nullptr; }

} // namespace wingMission
