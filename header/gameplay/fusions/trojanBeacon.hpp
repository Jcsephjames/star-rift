#pragma once
#include "owner.hpp"

namespace riftGear::trojanBeacon {
// Ordinary and armed broadcasts lure the same targets until the signal ends.
// Pass the observer's shortest displacement to this beacon in its arena.
bool attracts(Owner owner, Vector2 towardBeacon);

struct Payload {
    Vector2 centre;
    float radius, damage, power;
};
// A beacon carries its own charge. Capacity and Salvaged Payload strengthen
// the blast, without consuming ammunition or requiring a separate bomb input.
std::optional<Payload> detonate(Owner owner, int capacity, bool salvagedPayload);
void drawSignal(Owner owner, Vector2 centre);
} // namespace riftGear::trojanBeacon
