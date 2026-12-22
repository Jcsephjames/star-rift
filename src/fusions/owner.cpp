#include "fusions/owner.hpp"
#include "fusions/railCannon.hpp"

namespace riftGear {
bool Owner::mount(Fusion f,int primaryRank,int partnerRank) const {
    if (!validFusion(f) || gear.count>=slotCount || primaryRank<1 || partnerRank<1) return false;
    const auto& pair=fusionRecipes[int(f)];
    if (part(pair.primary) || part(pair.partner)) return false;
    auto& slot=gear.slots[gear.count++];
    slot={pair.primary,primaryRank};
    slot.fusion=f;
    slot.partner={pair.partner,partnerRank};
    gear.enabled=true;
    if (pair.partner==Kind::Repair) slot.partner.recharge=cooldown(Kind::Repair);
    return true;
}

bool Owner::start(int index) const {
    if (!gear.enabled || index<0 || index>=gear.count) return false;
    if (gear.slots[index].fusion==Fusion::RailCannon) return railCannon::charge(*this);
    return activate(index,gear);
}

bool Owner::start(Fusion f) const {
    if (!has(f)) return false;
    return start(slotFor(fusionRecipes[int(f)].primary,gear));
}

Owner::Expirations Owner::advance(float dt,bool lowHull) const {
    Expirations result;
    if (!gear.enabled || dt<=0) return result;
    // Only the primary owns the attack trigger. A partner timer (such as
    // the orbit after a ram) expiring cannot dispatch another attack.
    for (int i=0;i<gear.count;++i) {
        const auto& slot=gear.slots[i];
        if (validFusion(slot.fusion) && slot.left>0 && slot.left<=dt)
            result.expired[int(slot.fusion)]=true;
    }
    tick(dt,lowHull,gear);
    return result;
}
} // namespace riftGear
