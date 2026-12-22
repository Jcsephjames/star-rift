#include "fusions/singularityMine.hpp"
#include "fusionCombat.hpp"
#include <raymath.h>

namespace riftGear::singularityMine {
Vector2 pull(Owner owner, Vector2 towardWell, bool heavy, float dt) {
    if (dt <= 0 || !owner.active(Kind::Gravity)) return {};
    const float distance = Vector2Length(towardWell);
    if (distance > gravityRange(owner.gear.mods) || distance < .001f) return {};
    float speed = heavy ? 95.f : 410.f;
    if (owner.has(Fusion::SingularityMine)) speed *= 1.65f;
    // A ship at the core stays there, even during a long frame.
    return Vector2Scale(towardWell,std::min(1.f,speed*dt/distance));
}

std::optional<Blast> implode(Owner owner, float explosiveMultiplier) {
    if (!owner.has(Fusion::SingularityMine)) return {};
    auto& well = *owner.part(Kind::Gravity);
    if (well.left > 0 || well.span <= 0) return {};
    well.span = 0; // Consume this deployment, including on a miss.
    const auto& mods = owner.gear.mods;
    return Blast{owner.gear.well,singularityBlast(mods),
                 singularityDamage(owner.rank(Kind::Mines),mods)*explosiveMultiplier};
}

void drawField(Owner owner, Vector2 centre) {
    const float left = owner.remaining(Kind::Gravity);
    if (left <= 0 || !owner.has(Fusion::SingularityMine)) return;
    constexpr Color violet{165,103,255,255};
    const auto& mods = owner.gear.mods;
    const float blast = singularityBlast(mods);
    const float edge = 12.f + (gravityRange(mods)-12.f)*std::min(1.f,left);
    // The segmented ring marks the actual blast. The outer field contracts
    // through it over the final second before the core implodes.
    for (int i=0; i<8; ++i) {
        const float angle = 45*i - 50*left;
        DrawRing(centre,blast-2,blast,angle,angle+27,12,Fade(violet,left<1 ? .9f : .5f));
    }
    DrawRing(centre,edge-4,edge,0,360,72,Fade(violet,.85f));
    DrawCircleV(centre,28.f,Color{35,14,58,255});
    DrawRing(centre,24,28,0,360,36,Fade(WHITE,.65f));
}
} // namespace riftGear::singularityMine
