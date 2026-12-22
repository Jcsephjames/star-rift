#pragma once
#include "owner.hpp"

namespace riftGear::salvageBay {
// Supply the final value of a physical pickup once, for either pilot or drone.
float collect(Owner owner, int scrap, float& hull, float maxHull);

// Ordinary and fused repair drones keep their own clock. The caller decides
// how to apply excess repair (e.g. an overheal shield).
int repairPulse(Owner owner);
} // namespace riftGear::salvageBay
