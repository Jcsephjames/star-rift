#pragma once
#include "riftEquipment.hpp"

namespace riftGear {
// Keep the live effects and the equipment card comparisons on the same
// numbers. Apply the run's outgoing damage multiplier at the point of use.
inline float singularityDamage(int rank, const Modifiers& m = rack.mods) {
    return 2.5f*mineDamage(rank,m);
}
inline float singularityBlast(const Modifiers& m = rack.mods) {
    return 1.65f*mineBlast(m);
}
inline float solarDamage(int rank, const Modifiers& m = rack.mods) {
    return 1.5f*flameDamage(rank,m);
}
inline float solarRadius(float age, const Modifiers& m = rack.mods) {
    return flameRadius(m)*(1.f + 1.8f*std::min(1.f,age/.8f));
}
inline constexpr float railChargeSeconds = .8f;
inline int railPenetration(const Modifiers& m = rack.mods) {
    return 4 + int(m.sniperPierce);
}
inline float railDamage(int sniperRank, int plasmaRank, const Modifiers& m = rack.mods) {
    return 1.5f*sniperDamage(sniperRank,m)*plasmaDamageMultiplier(plasmaRank);
}
inline float trojanPower(int capacity, bool salvagedPayload) {
    return 1.f + .10f*capacity + (salvagedPayload ? .25f : 0.f);
}
inline float carrierSalvoDelay(const Modifiers& m = rack.mods, const Rack& equipment = rack) {
    return cooldown(Kind::Missiles,m,equipment)/missileCount(m);
}
} // namespace riftGear
