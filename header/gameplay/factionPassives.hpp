#pragma once
#include "ship.hpp"

namespace factionPassives {
// These bonuses belong to the player's Rift Fight run, never to AI ships
// using the same hulls or to the campaign's separate faction research.
bool active(ShipAllegiance faction);
inline float ramMultiplier() { return active(ShipAllegiance::EMPIRE) ? 1.20f : 1.f; }
inline float explosiveMultiplier() { return active(ShipAllegiance::EMPIRE) ? 1.15f : 1.f; }
inline constexpr float closeRange = 150.f;
inline float closeArmour(float rangeSquared) {
    return rangeSquared <= closeRange * closeRange && active(ShipAllegiance::EMPIRE) ? .85f : 1.f;
}
float armourAgainstAttack(unsigned sourceSpawnId);
}
