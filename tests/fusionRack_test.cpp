#include "riftEquipment.hpp"
#include <cassert>
#include <string_view>

namespace {
using namespace riftGear;

void checkPair(Fusion f, bool reverse) {
    const auto& recipe = fusionRecipes[int(f)];
    const Kind first = reverse ? recipe.partner : recipe.primary;
    const Kind second = reverse ? recipe.primary : recipe.partner;
    reset(true);
    assert(fusionFor(first) == f && fusionFor(second) == f);
    assert(equip(first,2) && equip(Kind::Phase,1));
    assert(availableFusion(first) == Fusion::None && !combine(f));
    assert(equip(second,3) && equip(Kind::Siege,1));
    assert(rack.count == slotCount && !equip(Kind::Swarm,1));
    const int phaseButton = binding(Kind::Phase), siegeButton = binding(Kind::Siege);
    const int control = binding(first) >= 0 ? binding(first) : binding(second);
    const int freed = binding(first) >= 0 ? binding(second) : -1;
    assert(activate(slotFor(Kind::Phase)));
    assert(!activate(slotFor(Kind::Phase)) && performance(rack.slots[1]).uses==1);
    rack.stats[int(first)]={2, .5f, 5, 1};
    rack.stats[int(second)]={3, 7, 4, 2};
    component(first)->recharge = 4;
    component(second)->recharge = 5;
    rack.mods.seconds[int(first)] = 1;
    // Merely checking the offer leaves both slots and their charges intact.
    assert(availableFusion(second) == f && !fused(f) && fusionBinding(f) == control);
    assert(slotFor(first) == 0 && slotFor(second) == 2 && rack.count == 4);
    assert(combine(f) && !combine(f) && fused(f) && rack.count == 3);
    assert(availableFusion(second) == Fusion::None);
    assert(contains(rack.slots[0],first) && contains(rack.slots[0],second));
    assert(slotFor(first) == 0 && slotFor(second) == 0);
    assert(rack.slots[0].type == recipe.primary && rack.slots[0].partner.type == recipe.partner);
    assert(std::string_view(name(rack.slots[0])) == name(f));
    const auto total=performance(rack.slots[0]);
    assert(total.kills==5 && total.restored==7.5f && total.scrap==9 && total.uses==3);
    assert(PerformanceRows{}.count == rack.count); // Both components share one row.
    assert(level(first) == 2 && level(second) == 3);
    assert(binding(recipe.primary) == control && binding(recipe.partner) == -1);
    assert(slotFor(Kind::Phase) == 1 && binding(Kind::Phase) == phaseButton && active(Kind::Phase));
    assert(slotFor(Kind::Siege) == 2 && binding(Kind::Siege) == siegeButton);
    assert(rack.mods.seconds[int(first)] == 1);
    tick(.5f);
    assert(find(first)->recharge == 3.5f && find(second)->recharge == 4.5f);
    assert(equip(Kind::Swarm,1) && rack.count == 4 && slotFor(Kind::Swarm) == 3);
    if (freed >= 0) assert(binding(Kind::Swarm) == freed);
    // Both ingredients can still level up in a full rack, without a fifth entry.
    assert(equip(recipe.partner,2) && equip(recipe.primary,1));
    assert(level(recipe.partner) == (reverse ? 4 : 5));
    assert(level(recipe.primary) == (reverse ? 4 : 3));
    assert(!equip(Kind::Cloak,1) && rack.count == 4);
    // The replacement operation used by captured tech clears both halves.
    rack.slots[0] = {Kind::Cloak,1,control};
    assert(!fused(f) && !find(first) && !find(second) && level(Kind::Cloak));
    assert(!performance(rack.slots[0]).kills && !performance(rack.slots[0]).restored);
    const PerformanceRows report;
    assert(report.count == rack.count + 2 && report.slot(0).type == Kind::Cloak);
    const auto a = report.slot(rack.count), b = report.slot(rack.count + 1);
    assert(!a.rank && !b.rank && a.type != b.type);
    assert(performance(a).kills + performance(b).kills == total.kills);
    assert(performance(a).restored + performance(b).restored == total.restored);
}
}

int main() {
    using namespace riftGear;
    static_assert(fusionRecipes.size() == 7);
    reset(false);
    assert(!equip(Kind::Shield,1) && !combine(Fusion::Juggernaut));
    assert(!combine(Fusion::None) && !combine(Fusion(7)));
    assert(availableFusion(Kind::Phase) == Fusion::None);
    for (int i=0; i<int(fusionRecipes.size()); ++i)
        for (bool reverse : {false,true}) checkPair(Fusion(i),reverse);

    // Local cooldown upgrades already owned apply to the shared trigger.
    reset(true);
    assert(equip(Kind::Gravity,1) && equip(Kind::Mines,1));
    rack.mods.allCooldown = 10;
    rack.mods.faster[int(Kind::Mines)] = rack.mods.faster[int(Kind::Gravity)] = 15;
    component(Kind::Gravity)->recharge = .5f * cooldown(Kind::Gravity);
    assert(reduction(Kind::Gravity) == 25 && combine(Fusion::SingularityMine));
    assert(reduction(Kind::Gravity) == 40 && reduction(Kind::Mines) == 40);
    assert(std::abs(find(Kind::Gravity)->recharge - .5f*cooldown(Kind::Gravity)) < .0001f);
    assert(itemReductionLimit(Kind::Mines,rack.mods) == 25);
    rack.mods.faster[int(Kind::Mines)] = 25;
    assert(reduction(Kind::Gravity) == maxReduction && itemReductionLimit(Kind::Gravity,rack.mods) == 15);

    // Compaction must also move an existing fusion with both states intact.
    reset(true);
    assert(equip(Kind::Shield,1) && equip(Kind::Blades,2) && equip(Kind::Repair,1) && equip(Kind::Scrap,1));
    assert(combine(Fusion::SalvageBay));
    assert(activate(slotFor(Kind::Blades)));
    assert(combine(Fusion::Juggernaut) && activate(slotFor(Kind::Shield)));
    assert(rack.count == 2 && active(Kind::Shield) && active(Kind::Blades));
    rack.mods.bloodthirsty = rack.mods.reconstruction = true;
    const float shield = remaining(Kind::Shield), blades = remaining(Kind::Blades);
    equipmentKill(Kind::Blades);
    assert(remaining(Kind::Blades) == blades+.5f && remaining(Kind::Shield) == shield);
    tick(1,true);
    assert(find(Kind::Repair)->recharge == cooldown(Kind::Repair)-2);
    assert(find(Kind::Scrap)->recharge == 0 && activate(slotFor(Kind::Scrap)));
    assert(equip(Kind::Flame,1) && equip(Kind::Overdrive,2) && combine(Fusion::SolarEngine));
    assert(!activate(slotFor(Kind::Overdrive)) && equip(Kind::Decoy,1) && rack.count == 4);
    int parts = 0;
    forEachComponent([&](const Component& c){ assert(c.rank > 0); ++parts; });
    assert(parts == 7);
    reset(true);
    assert(!rack.count && !fused(Fusion::SalvageBay) && !level(Kind::Repair));
    for (const auto& item : rack.stats)
        assert(!item.kills && !item.restored && !item.scrap && !item.uses);
}
