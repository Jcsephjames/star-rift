#include "fusions/trojanBeacon.hpp"
#include "bombModel.hpp"
#include "fusionCombat.hpp"

namespace riftGear::trojanBeacon {
bool attracts(Owner owner, Vector2 towardBeacon) {
    const float range = decoyRange(owner.gear.mods);
    return owner.active(Kind::Decoy) && Vector2LengthSqr(towardBeacon) <= range*range;
}

std::optional<Payload> detonate(Owner owner, int capacity, bool salvagedPayload) {
    if (!owner.has(Fusion::TrojanBeacon)) return {};
    auto& signal = *owner.part(Kind::Decoy);
    if (signal.left > 0 || signal.span <= 0) return {};
    signal.span = 0; // The beacon can only explode once per broadcast.
    const float power = trojanPower(capacity,salvagedPayload);
    return Payload{owner.gear.beacon,bomb::blastRadius,bomb::targetDamage*power,power};
}

void drawSignal(Owner owner, Vector2 centre) {
    if (!owner.has(Fusion::TrojanBeacon) || !owner.active(Kind::Decoy)) return;
    const auto& signal = *owner.part(Kind::Decoy);
    const float progress = 1.f-signal.left/signal.span;
    constexpr Color orange{255,115,77,255};
    constexpr float radius = bomb::blastRadius;
    DrawRing(centre,radius-1.5f,radius,0,360,64,Fade(orange,.22f));
    if (progress > 0)
        DrawRing(centre,radius-3,radius,-90,-90+progress*360,64,Fade(orange,.85f));
    // Four fuse marks close on the transmitter during the final second.
    const float gap = 25.f+(radius-30.f)*std::min(1.f,signal.left);
    for (int i=0; i<4; ++i) {
        const float angle = i*90+progress*180;
        DrawRing(centre,gap-4,gap,angle,angle+24,8,Fade(GOLD,.85f));
    }
}
} // namespace riftGear::trojanBeacon
