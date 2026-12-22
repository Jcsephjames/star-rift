#pragma once
#include "owner.hpp"

namespace riftGear::singularityMine {
// The caller supplies the shortest displacement to the well in its arena.
// Ordinary gravity wells use the same pull without the fusion's extra force.
Vector2 pull(Owner owner, Vector2 towardWell, bool heavy, float dt);

struct Blast {
    Vector2 centre;
    float radius, damage;
};
std::optional<Blast> implode(Owner owner, float explosiveMultiplier = 1.f);
void drawField(Owner owner, Vector2 centre);
} // namespace riftGear::singularityMine
