#pragma once

namespace campaign {
// The mothership is a separate campaign objective. Site missions top out at five.
inline constexpr int mothershipThreat = 10, assaultMinRegions = 4, assaultRegions = 6;

// The briefing is locked in at launch. A change of control on return must not
// reprice the contract, or change which encounter the player just flew.
struct Operation {
    int region = 0, area = 0, mission = 0;
    int difficulty = 1, credits = 0, defenders = 0;
    bool defence = false;
    bool outcasts = false;
    bool contested = false; // Another fleet is competing for this neutral area.
    int round = 0; // Completed rounds when the briefing was issued.
    bool finale = false;    // Mothership assault in the patrol slot.
    bool retrieval = false; // Cargo run in the rescue slot.
};

// Round numbers in saves count completed rounds. The first signal is on
// the player's third turn. Each region cycles through all ten locations.
inline constexpr int relicPeriod = 4;
inline constexpr int roundsToRelic(int round) {
    return (2 + relicPeriod - round % relicPeriod) % relicPeriod;
}
inline constexpr bool hasRelic(const Operation& op, int round) {
    return !op.finale && !roundsToRelic(round) &&
           (op.area + 3*op.region + 7*(round/relicPeriod) + 1) % 10 == 0;
}
}
