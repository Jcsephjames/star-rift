#include "fusions/salvageBay.hpp"
#include <cmath>

namespace riftGear::salvageBay {
float collect(Owner owner, int scrap, float& hull, float maxHull) {
    if (scrap<=0 || hull<=0 || hull>=maxHull || !owner.has(Fusion::SalvageBay)) return 0;
    // 15% of this collection rounded up, even for a single scrap.
    const float repair=std::ceil(scrap*3.0/20.0);
    const float healed=std::min(maxHull-hull,repair);
    hull+=healed;
    return healed;
}

int repairPulse(Owner owner) {
    auto* kit=owner.part(Kind::Repair);
    if (!kit || kit->recharge>0) return 0;
    kit->recharge=owner.cooldown(Kind::Repair);
    return repairAmount(kit->rank,owner.gear.mods);
}
} // namespace riftGear::salvageBay
