#include "bombModel.hpp"
#include "fusionCombat.hpp"
#include "fusions/railCannon.hpp"
#include "fusions/singularityMine.hpp"
#include "fusions/trojanBeacon.hpp"
#include <cassert>
#include <cmath>

namespace {
using namespace riftGear;

void checkOrdinaryEquipment() {
    Rack ordinary{true};
    ordinary.slots[ordinary.count++] = {Kind::Gravity,1};
    ordinary.slots[ordinary.count++] = {Kind::Decoy,1};
    ordinary.slots[ordinary.count++] = {Kind::Sniper,1};
    Owner owner{ordinary};
    assert(owner.start(0) && owner.start(1) && owner.start(2));
    assert(singularityMine::pull(owner,{200,0},false,.25f).x == 102.5f);
    assert(trojanBeacon::attracts(owner,{0,500}));
    assert(!railCannon::charge(owner));
    owner.advance(4.f);
    assert(!singularityMine::implode(owner) && !trojanBeacon::detonate(owner,2,true));
}

void checkSingularity() {
    Rack a, b;
    Owner first{a}, second{b};
    constexpr Fusion f = Fusion::SingularityMine;
    assert(first.mount(f,1,2) && second.mount(f));
    a.well = {15,80};
    a.mods.gravityRangeBonus = 50;
    a.mods.mineBlastBonus = 20;
    a.mods.minePower = 25;
    assert(!singularityMine::implode(first));
    assert(first.start(f) && second.start(f));
    const auto pull = singularityMine::pull(first,{390,0},false,.1f);
    assert(pull.x > 67 && pull.x < 68 && pull.y == 0);
    assert(singularityMine::pull(first,{390,0},true,.1f).x < 16);
    assert(singularityMine::pull(second,{390,0},false,.1f).x == 0);
    assert(singularityMine::pull(first,{-50,0},false,1.f).x == -50);
    assert(!singularityMine::implode(first));
    assert(first.advance(3.5f).ended(f));
    assert(!first.advance(.1f).ended(f));
    const auto blast = singularityMine::implode(first,1.5f);
    assert(blast && blast->centre.x == 15 && blast->centre.y == 80);
    assert(blast->radius == 198 && blast->damage == 131.25f);
    assert(!singularityMine::implode(first));
    assert(singularityMine::pull(first,{80,0},false,.5f).x == 0);
    assert(second.active(Kind::Gravity) && !singularityMine::implode(second));
}

void checkBeacon() {
    Rack a, b;
    Owner first{a}, second{b};
    constexpr Fusion f = Fusion::TrojanBeacon;
    assert(first.mount(f) && second.mount(f));
    a.beacon = {46,50};
    a.mods.decoyRangeBonus = 80;
    assert(!trojanBeacon::detonate(first,3,true));
    assert(first.start(f) && second.start(f));
    assert(trojanBeacon::attracts(first,{600,0}));
    assert(!trojanBeacon::attracts(second,{600,0}));
    assert(!trojanBeacon::attracts(first,{500,500}));
    assert(!first.advance(2.5f).ended(f));
    assert(!trojanBeacon::detonate(first,3,true));
    assert(first.advance(.5f).ended(f));
    assert(!trojanBeacon::attracts(first,{0,0}));
    const auto payload = trojanBeacon::detonate(first,3,true);
    assert(payload && payload->centre.x == 46 && payload->centre.y == 50);
    assert(payload->radius == bomb::blastRadius && std::abs(payload->damage-62.f)<.001f);
    assert(!trojanBeacon::detonate(first,3,true));
    assert(second.advance(3).ended(f));
    const auto base = trojanBeacon::detonate(second,0,false);
    assert(base && base->damage == bomb::targetDamage);
}

void checkRail() {
    Rack a, b;
    Owner first{a}, second{b};
    constexpr Fusion f = Fusion::RailCannon;
    assert(first.mount(f,2,3) && second.mount(f));
    a.mods.sniperPierce = a.mods.sniperKillRefund = true;
    a.mods.sniperDamagePercent = 30;
    assert(!railCannon::discharge(first));
    assert(first.start(0) && first.active(Kind::Sniper));
    assert(!railCannon::charge(first));
    assert(second.start(f) && second.active(Kind::Sniper));
    assert(!first.advance(railChargeSeconds*.5f).ended(f));
    assert(!railCannon::discharge(first));
    assert(first.advance(railChargeSeconds*.5f).ended(f));
    auto shot = railCannon::discharge(first);
    assert(shot && !railCannon::discharge(first));
    assert(second.remaining(Kind::Sniper) == railChargeSeconds);
    assert(shot->damage == railDamage(2,3,a.mods) && shot->limit == 5);
    shot->intercept(8,-.1f);
    shot->intercept(9,1.1f);
    assert(!shot->count && shot->end(2) == 1);
    for (int i : {5,3,6,4,1,2,7}) shot->intercept(i,.1f*i);
    assert(shot->full() && shot->count == 5 && shot->end(2) == .5f);
    for (int i=0; i<5; ++i) assert(shot->hits[i].second == i+1);
    const float recharge = first.part(Kind::Sniper)->recharge;
    railCannon::refundKill(first);
    assert(first.part(Kind::Sniper)->recharge == recharge-sniperKillRefundSeconds);
    assert(second.advance(railChargeSeconds).ended(f));
    auto base = railCannon::discharge(second);
    assert(base && base->limit == 4 && base->damage == 72.f);
    base->intercept(3,.2f);
    assert(!base->full() && base->end(.4f) == .4f);
    assert(second.part(Kind::Sniper)->recharge == recharge);
}
}

int main() {
    checkOrdinaryEquipment();
    checkSingularity();
    checkBeacon();
    checkRail();
    assert(!riftGear::rack.enabled && riftGear::rack.count == 0);
}
