#include "fusions/carrierGroup.hpp"
#include <raymath.h>
#include "fusionCombat.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
using namespace riftGear;

void checkOwners() {
    reset(true);
    rack.mods.allCooldown=50; // Ship-local timers must ignore the player's bonuses.
    assert(equip(Kind::Phase,1));
    for (int i=0;i<int(fusionRecipes.size());++i) {
        const auto f=Fusion(i);
        const auto& pair=fusionRecipes[i];
        Rack a,b;
        Owner first{a},other{b};
        a.mods.allCooldown=20;
        assert(first.mount(f,2,3) && other.mount(f));
        assert(a.count==1 && !first.mount(f) && !first.mount(Fusion::None));
        assert(first.has(f) && other.has(f) && !fused(f));
        assert(first.rank(pair.primary)==2 && first.rank(pair.partner)==3);
        assert(other.rank(pair.primary)==1 && other.rank(pair.partner)==1);
        assert(other.cooldown(pair.primary)==gear[int(pair.primary)].cooldown);
        assert(first.start(f)==!passive(pair.primary));
        assert(!other.active(pair.primary));
        if (!timedActive(pair.primary)) continue;
        const float left=first.remaining(pair.primary);
        assert(left>0 && !first.advance(0).ended(f));
        assert(first.advance(left).ended(f) && !first.advance(1).ended(f));
        assert(!first.start(f) && other.start(f));
    }
    Rack full;
    Owner rig{full};
    for (int i=0;i<slotCount;++i) assert(rig.mount(Fusion(i)));
    assert(!rig.mount(Fusion::SalvageBay) && full.count==slotCount);
    assert(rack.count==1 && level(Kind::Phase)==1 && !active(Kind::Phase));
    reset(false);
}

void checkCarrier() {
    Rack a,b;
    Owner first{a},other{b};
    a.mods.warheadPercent=50;
    a.mods.missileRangeBonus=200;
    a.mods.extraMissiles=2;
    a.mods.faster[int(Kind::Missiles)]=20;
    const auto pair=Fusion::CarrierGroup;
    assert(first.mount(pair,1,3) && other.mount(pair));
    carrierGroup::Launcher left,right,reserve;
    const flight::hull::Pose body{0,{100,100},{0,-1}};
    assert(!left.ready(first,.05f) && !left.fire(first,body));
    assert(first.start(pair) && other.start(pair));
    assert(left.ready(first,.05f) && right.ready(first,.05f));
    auto shot=left.fire(first,body);
    assert(shot && !left.fire(first,body));
    assert(shot->damage==21 && shot->lockRange==800);
    assert(shot->position.x<100 && shot->direction.x<0);
    assert(!left.ready(first,.1f) && left.ready(first,.05f));
    auto next=left.fire(first,body);
    assert(next && next->position.x>100 && next->direction.x>0);
    // A second escort that had no target is free to fire immediately.
    assert(right.fire(first,body));
    auto base=reserve.fire(other,body);
    assert(base && base->damage==10 && base->lockRange==600);
    assert(std::abs(carrierSalvoDelay(a.mods,a)-1.4f)<.001f);
    assert(!left.ready(first,1.2f) && left.ready(first,.07f));
    const Vector2 target{100,-385};
    for (int i=0;i<90;++i) {
        auto toTarget=Vector2Subtract(target,shot->position);
        if (Vector2Length(toTarget)<.01f) break;
        shot->advance(toTarget,1.f/60.f);
        if (i==6) assert(shot->position.x<body.centre.x-25);
    }
    assert(Vector2Distance(shot->position,target)<.01f);
    assert(first.advance(6.f).ended(pair) && !left.fire(first,body));
    assert(other.active(Kind::Interceptors) && reserve.ready(other,.16f));
}
}

int main() {
    checkOwners();
    checkCarrier();
    std::puts("Independent ship equipment, carrier salvo timing, upgrades and guidance passed");
}
