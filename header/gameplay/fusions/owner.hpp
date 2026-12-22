#pragma once
#include "riftEquipment.hpp"

namespace riftGear {
// A non-owning view of one ship's equipment. Target selection, controls and
// faction bonuses belong to the caller. No ship needs to replace the pilot rack.
struct Owner {
    Rack& gear;
    bool has(Fusion f) const { return fused(f,gear); }
    Component* part(Kind k) const { return component(k,gear); }
    int rank(Kind k) const { const auto* p=part(k); return p?p->rank:0; }
    float remaining(Kind k) const { return riftGear::remaining(k,gear); }
    bool active(Kind k) const { return remaining(k)>0; }
    float elapsed(Kind k) const { return riftGear::elapsed(k,gear); }
    float cooldown(Kind k) const { return riftGear::cooldown(k,gear.mods,gear); }

    // For pre-equipped ships. Real card drafts still use combine() so ranks,
    // bindings, and partial charges survive the merge.
    bool mount(Fusion f,int primaryRank=1,int partnerRank=1) const;
    // Starts the same action for a player input or an AI order. Passive
    // effects react to their own events, such as boosting or collecting scrap.
    bool start(int slot) const;
    bool start(Fusion f) const;
    struct Expirations {
        std::array<bool,fusionRecipes.size()> expired{};
        bool ended(Fusion f) const { return validFusion(f) && expired[int(f)]; }
    };
    Expirations advance(float dt,bool lowHull=false) const;
};
} // namespace riftGear
