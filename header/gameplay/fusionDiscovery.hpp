#pragma once
#include "riftEquipment.hpp"
#include <bitset>

namespace riftGear {
// One discovery per recipe across the Arcade fleet. Keep Fusion IDs stable
// when adding new recipes, independent of how the Flight Deck sorts its list.
inline std::bitset<fusionRecipes.size()> fusionDiscoveries;

inline bool discovered(Fusion f) {
    return validFusion(f) && fusionDiscoveries.test(int(f));
}
} // namespace riftGear
