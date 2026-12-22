#include "fusions/railCannon.hpp"
#include "fusionCombat.hpp"
#include <raymath.h>

namespace riftGear::railCannon {
bool charge(Owner owner) {
    if (!owner.has(Fusion::RailCannon) || !activate(slotFor(Kind::Sniper,owner.gear),owner.gear))
        return false;
    auto& sniper = *owner.part(Kind::Sniper);
    sniper.left = sniper.span = railChargeSeconds;
    return true;
}

std::optional<Shot> discharge(Owner owner) {
    if (!owner.has(Fusion::RailCannon)) return {};
    auto& sniper = *owner.part(Kind::Sniper);
    if (sniper.left > 0 || sniper.span <= 0) return {};
    sniper.span = 0;
    const auto& mods = owner.gear.mods;
    return Shot{railDamage(sniper.rank,owner.rank(Kind::Plasma),mods),railPenetration(mods)};
}

void Shot::intercept(int target, float entry) {
    if (entry < 0 || entry > 1) return;
    const Hit hit{entry,target};
    if (full() && hit >= hits[count-1]) return;
    if (!full()) ++count;
    int i = count-1;
    while (i > 0 && hit < hits[i-1]) {
        hits[i] = hits[i-1];
        --i;
    }
    hits[i] = hit;
}

float Shot::end(float obstacle) const {
    return full() ? hits[count-1].first : std::min(1.f,obstacle);
}

void refundKill(Owner owner) {
    if (!owner.has(Fusion::RailCannon) || !owner.gear.mods.sniperKillRefund) return;
    auto& sniper = *owner.part(Kind::Sniper);
    sniper.recharge = std::max(0.f,sniper.recharge-sniperKillRefundSeconds);
}

void drawCharge(Owner owner, Vector2 nose, Vector2 forward, Color colour) {
    if (!owner.has(Fusion::RailCannon) || !owner.active(Kind::Sniper)) return;
    const auto& sniper = *owner.part(Kind::Sniper);
    const float progress = 1.f-sniper.left/sniper.span;
    const float radius = 28-18*progress;
    for (int i=0; i<4; ++i) {
        const float angle = i*90+progress*240;
        DrawRing(nose,radius-3,radius,angle,angle+62,12,colour);
        const float distance = 36+26*i;
        DrawLineEx(Vector2Add(nose,Vector2Scale(forward,distance)),
                   Vector2Add(nose,Vector2Scale(forward,distance+8+10*progress)),
                   2.f,Fade(colour,(.5f+.5f*progress)*(1.f-.18f*i)));
    }
    DrawCircleV(nose,4+6*progress,Fade(colour,.6f));
    DrawCircleV(nose,2+4*progress,WHITE);
}

void drawBeam(Vector2 start, Vector2 end, float alpha, Color weapon) {
    DrawLineEx(start,end,26.f,Fade(weapon.a?weapon:Color{43,126,255,255},.55f*alpha));
    DrawLineEx(start,end,11.f,Fade(weapon.a?weapon:Color{103,240,255,255},alpha));
    DrawLineEx(start,end,4.5f,Fade(WHITE,alpha));
}
} // namespace riftGear::railCannon
