#pragma once
#include "campaignFaction.hpp"
#include <array>
#include <string_view>

namespace campaign {
// Campaign 17 stores these project IDs. Keep them stable, independently of
// display text, equipment catalogue order and the legacy faction slots.
enum class Tech {
    Beacons=0, Drive=1, Network=2, Refinery=3, Sifting=4, Salvage=5,
    Triage=6, Drills=7, Academy=8, Engineering=9, Mining=10, Compression=11,
    RescueContracts=12, ShieldNetwork=13, Lifeline=14, FireControl=15, ArcCannon=16, Cloak=17,
    DeepExtraction=18, Fortifications=19, MassProduction=20, ArmouredConvoys=21, DirectionalShield=22, SiegeCannon=23,
    WreckBrokers=24, RaidingCrews=25, Reconstruction=26, Scrappers=27, RepairDrones=28, SalvageShield=29,
    Count
};
inline constexpr int techCount = int(Tech::Count);
inline constexpr int tiersPerBranch=3;
struct ResearchBranch {
    const char* name;
    Tech nodes[tiersPerBranch];
};
// The tree layout owns membership. Project IDs stay stable when a faction
// is added or a new branch is appended to the shared tree.
inline constexpr ResearchBranch sharedTree[]{
    {"NAVIGATION", {Tech::Beacons,Tech::Drive,Tech::Network}},
    {"INDUSTRY", {Tech::Refinery,Tech::Sifting,Tech::Salvage}},
    {"CREW", {Tech::Triage,Tech::Drills,Tech::Academy}},
    {"ENGINEERING", {Tech::Engineering,Tech::Mining,Tech::Compression}}
};
inline constexpr ResearchBranch factionTrees[][2]{
    {
        {"RESCUE FLEET", {Tech::RescueContracts,Tech::ShieldNetwork,Tech::Lifeline}},
        {"AETHER SYSTEMS", {Tech::FireControl,Tech::ArcCannon,Tech::Cloak}}
    }, {
        {"HEAVY INDUSTRY", {Tech::DeepExtraction,Tech::Fortifications,Tech::MassProduction}},
        {"SIEGE ENGINEERING", {Tech::ArmouredConvoys,Tech::DirectionalShield,Tech::SiegeCannon}}
    }, {
        {"RAIDING", {Tech::WreckBrokers,Tech::RaidingCrews,Tech::Reconstruction}},
        {"FIELD SALVAGE", {Tech::Scrappers,Tech::RepairDrones,Tech::SalvageShield}}
    }
};
inline constexpr int sharedBranches=std::size(sharedTree), factionBranches=std::size(factionTrees[0]);
inline constexpr int researchBranches=sharedBranches+factionBranches;
inline constexpr int techsPerCampaign=researchBranches*tiersPerBranch;
static_assert(std::size(factionTrees)==playableFactionCount);
static_assert(techCount==(sharedBranches+playableFactionCount*factionBranches)*tiersPerBranch);

enum class RewardKind { Blueprint, Fleet, Economy, Ability };
constexpr const char* rewardName(RewardKind kind) {
    switch (kind) {
    case RewardKind::Blueprint: return "BLUEPRINT";
    case RewardKind::Fleet: return "FLEET BONUS";
    case RewardKind::Economy: return "ECONOMY";
    case RewardKind::Ability: return "ABILITY";
    }
    return "";
}

// Additive bonuses can come from several trees. Abilities are single
// permissions, even if more than one technology eventually grants one.
enum class ResearchBonus {
    None, Garrison, RefinePercent, SiftedStone, CaptureCredits, RetrievalDiscount,
    PilotGrade, RecruitmentDiscount, MineAether, RescueCredits, DispatchChance,
    ShipDiscount, MineStone, WreckCredits, RaidStone, RaidCredits, WreckScrap
};
enum class ResearchAbility { None, ExtraBerth, MothershipLab, FreeRetrieval, RebuildEscort };

struct TechReward {
    RewardKind kind;
    ResearchBonus bonus=ResearchBonus::None;
    int amount=0;
    ResearchAbility ability=ResearchAbility::None;
    // Keys refer to designs, independent of catalogue order and inventory.
    const char* blueprintId=nullptr;
};
constexpr TechReward blueprint(const char* key) {
    return {RewardKind::Blueprint,ResearchBonus::None,0,ResearchAbility::None,key};
}

struct TechDef {
    Tech id;
    TechReward reward;
    const char *name, *effect, *description;
    std::array<Tech,2> prerequisites;

    constexpr TechDef(Tech id, TechReward reward, const char* name, const char* effect,
                      const char* description, Tech first=Tech::Count, Tech second=Tech::Count)
        : id(id), reward(reward), name(name), effect(effect), description(description),
          prerequisites{first,second} {}
};

inline constexpr TechDef technologyDefs[] = {
    // Shared navigation, industry, crew and engineering.
    {Tech::Beacons, {RewardKind::Fleet,ResearchBonus::Garrison,1},
     "Survey beacons", "3  →  5 regions",
     "Chart two new routes and add one point to garrison defence."},
    {Tech::Drive, {RewardKind::Ability}, "Jump drive", "5  →  7 regions",
     "Extend survey range to reach two more regions.", Tech::Beacons},
    {Tech::Network, {RewardKind::Ability}, "Rift network", "7  →  10 regions",
     "Link the last three routes and open the entire map to your fleet.", Tech::Drive},
    {Tech::Refinery, {RewardKind::Economy,ResearchBonus::RefinePercent,25,ResearchAbility::MothershipLab},
     "Refinery", "+25% Aether",
     "Refine extracted Aether and gain one extra research point each round."},
    {Tech::Sifting, {RewardKind::Economy,ResearchBonus::SiftedStone,1},
     "Stone sifters", "+1 Veilstone",
     "Bring back at least one Veilstone and the sifters recover one more.", Tech::Refinery},
    {Tech::Salvage, {RewardKind::Economy,ResearchBonus::CaptureCredits,150,ResearchAbility::None,"salvage_processor"},
     "Salvage teams", "+150 CR per capture",
     "Earn credits for each new site and learn the salvage processor design.",
     Tech::Sifting},
    {Tech::Triage, {RewardKind::Economy,ResearchBonus::RetrievalDiscount,50},
     "Triage", "100  →  50 CR",
     "Halve the cost of retrieving a missing pilot before the next flight."},
    {Tech::Drills, {RewardKind::Fleet,ResearchBonus::PilotGrade,1,ResearchAbility::ExtraBerth},
     "Flight drills", "+1 pilot grade",
     "Train hired pilots up to Grade 4 and open the fourth hangar berth.", Tech::Triage},
    {Tech::Academy, {RewardKind::Economy,ResearchBonus::RecruitmentDiscount,50},
     "Academy", "50% off recruitment",
     "Train recruits on the mothership to halve their hiring cost.", Tech::Drills},
    {Tech::Engineering, blueprint("reinforced_plating"), "Basic engineering", "Reinforced plating",
     "Learn to reinforce a hull with layers of Veilstone. Opens faction engineering."},
    {Tech::Mining, {RewardKind::Economy,ResearchBonus::MineAether,50},
     "Mining", "+50 Aether per mine",
     "Recover extra Aether on every successful mine operation.", Tech::Engineering},
    {Tech::Compression, blueprint("cargo_compression"), "Cargo compression", "Cargo compression",
     "Pack more resources into the hold for the return flight.",
     Tech::Mining},

    // Relay
    {Tech::RescueContracts, {RewardKind::Economy,ResearchBonus::RescueCredits,100},
     "Rescue contracts", "+100 CR per rescue",
     "Earn extra credits for every successful rescue contract."},
    {Tech::ShieldNetwork, {RewardKind::Fleet,ResearchBonus::Garrison,1},
     "Shield network", "+1 garrison defence",
     "Shield projectors protect held sites against enemy raids.", Tech::RescueContracts},
    {Tech::Lifeline, {RewardKind::Ability,ResearchBonus::RecruitmentDiscount,50,ResearchAbility::FreeRetrieval},
     "Lifeline", "Free pilot retrieval",
     "Recover missing pilots for free and halve recruitment fees.", Tech::ShieldNetwork},
    {Tech::FireControl, {RewardKind::Fleet,ResearchBonus::DispatchChance,5},
     "Linked targeting", "+5% dispatch chance",
     "Share targeting data when escorts defend a site. Success still caps at 95%.", Tech::Engineering},
    {Tech::ArcCannon, blueprint("arc_cannon"), "Arc cannon", "Chain lightning",
     "Channel Aether through a chain of fighters flying in close formation.",
     Tech::FireControl, Tech::Refinery},
    {Tech::Cloak, blueprint("cloak"), "Phase cloak", "Break enemy targeting",
     "Hide a ship from enemy targeting for a short escape window.",
     Tech::ArcCannon, Tech::ShieldNetwork},

    // Foundry
    {Tech::DeepExtraction, {RewardKind::Economy,ResearchBonus::MineAether,100},
     "Deep extraction", "+100 Aether per mine",
     "Recover extra Aether on mine operations. Stacks with Mining."},
    {Tech::Fortifications, {RewardKind::Fleet,ResearchBonus::Garrison,2},
     "Fortifications", "+2 garrison defence",
     "Reinforce your garrisons with industrial armour.", Tech::DeepExtraction},
    {Tech::MassProduction, {RewardKind::Economy,ResearchBonus::ShipDiscount,25},
     "Mass production", "25% off new ships",
     "Reduce the credit cost of hulls. Scrap prices stay the same.", Tech::Fortifications},
    {Tech::ArmouredConvoys, {RewardKind::Economy,ResearchBonus::MineStone,1},
     "Armoured convoys", "+1 Veilstone per mine",
     "Escort an extra shipment of Veilstone home after a successful mine operation.", Tech::Engineering},
    {Tech::DirectionalShield, blueprint("directional_shield"), "Directional shield", "Forward protection",
     "Concentrate shields over the nose of a heavy ship, leaving the tail exposed.",
     Tech::ArmouredConvoys, Tech::Sifting},
    {Tech::SiegeCannon, blueprint("siege_cannon"), "Siege cannon", "Structure damage",
     "Breach fortified structures with a slow, powerful shot on approach.",
     Tech::DirectionalShield, Tech::Fortifications},

    // Outcasts
    {Tech::WreckBrokers, {RewardKind::Economy,ResearchBonus::WreckCredits,50},
     "Wreck brokers", "+50 CR per wreck",
     "Magpies earn extra credits for each wreck they salvage."},
    {Tech::RaidingCrews, {RewardKind::Economy,ResearchBonus::RaidStone,1},
     "Raiding crews", "+1 Veilstone per raid",
     "Strip one extra Veilstone from each hostile site you capture.", Tech::WreckBrokers},
    {Tech::Reconstruction, {RewardKind::Ability,ResearchBonus::RaidCredits,250,ResearchAbility::RebuildEscort},
     "Reconstruction", "+250 CR per raid",
     "Extract with three wrecks to rebuild one lost escort hull. Raids also earn credits.", Tech::RaidingCrews},
    {Tech::Scrappers, {RewardKind::Economy,ResearchBonus::WreckScrap,20},
     "Scrap sorting", "+20 scrap per wreck",
     "Dismantle each recovered wreck for extra scrap on extraction.", Tech::Engineering},
    {Tech::RepairDrones, blueprint("repair_drones"), "Salvage drones", "Allied repairs",
     "Use loose scrap to repair nearby allies during a flight.",
     Tech::Scrappers, Tech::Triage},
    {Tech::SalvageShield, blueprint("salvage_shield"), "Salvage shield", "Scrap-powered shield",
     "Restore shield charge by collecting scrap in flight.",
     Tech::RepairDrones, Tech::RaidingCrews}
};
static_assert(std::size(technologyDefs)==techCount);

constexpr bool validTech(Tech tech) { return tech >= Tech::Beacons && tech < Tech::Count; }
constexpr const ResearchBranch& researchBranch(Faction faction, int row) {
    return row<sharedBranches ? sharedTree[row] : factionTrees[int(faction)][row-sharedBranches];
}
constexpr Tech techAt(Faction faction, int row, int tier) {
    if (int(faction)<0 || int(faction)>=playableFactionCount || row<0 || row>=researchBranches ||
        tier<0 || tier>=tiersPerBranch) return Tech::Count;
    return researchBranch(faction,row).nodes[tier];
}

struct TechPosition { int branch, tier; };
inline constexpr auto techPositions=[] {
    std::array<TechPosition,techCount> positions{};
    for (int f=0; f<playableFactionCount; ++f)
        for (int row=f ? sharedBranches : 0; row<researchBranches; ++row)
            for (int tier=0; tier<tiersPerBranch; ++tier)
                positions[int(techAt(Faction(f),row,tier))]={row,tier};
    return positions;
}();
constexpr int branchOf(Tech tech) { return validTech(tech) ? techPositions[int(tech)].branch : -1; }
constexpr int tierOf(Tech tech) { return validTech(tech) ? techPositions[int(tech)].tier : -1; }
constexpr bool availableTo(Tech tech, Faction faction) {
    return validTech(tech) && techAt(faction,branchOf(tech),tierOf(tech))==tech;
}
constexpr Tech blueprintResearch(Faction faction, std::string_view id) {
    for (const auto& def : technologyDefs)
        if (def.reward.blueprintId && id==def.reward.blueprintId && availableTo(def.id,faction))
            return def.id;
    return Tech::Count;
}
inline constexpr TechDef noTech{Tech::Count,{RewardKind::Fleet},"","",""};
constexpr const TechDef& techDef(Tech tech) { return validTech(tech) ? technologyDefs[int(tech)] : noTech; }
constexpr const char* techName(Tech tech, Faction faction) {
    return availableTo(tech,faction) ? techDef(tech).name : "";
}

// A saved tier counts a contiguous prefix of a branch. Every non-root node
// must require its predecessor and every additional edge must lead backwards
// to a reachable node. This also rules out cycles and rival prerequisites.
constexpr bool validTrees() {
    for (const auto& def:technologyDefs) {
        int owners=0;
        for (int f=0; f<playableFactionCount; ++f) owners+=availableTo(def.id,Faction(f));
        if (owners!=(branchOf(def.id)<sharedBranches ? playableFactionCount : 1)) return false;
    }
    for (int f=0; f<playableFactionCount; ++f) {
        for (int row=0; row<researchBranches; ++row) for (int tier=0; tier<tiersPerBranch; ++tier) {
            const auto tech=techAt(Faction(f),row,tier);
            const auto& def=techDef(tech);
            if (def.id!=tech || branchOf(tech)!=row || tierOf(tech)!=tier) return false;
            if (def.reward.kind==RewardKind::Blueprint && !def.reward.blueprintId) return false;
            if ((def.reward.bonus==ResearchBonus::None)!=(def.reward.amount==0)) return false;
            if (def.reward.blueprintId && !*def.reward.blueprintId) return false;
            if (tier && def.prerequisites[0]!=techAt(Faction(f),row,tier-1)) return false;
            for (auto req:def.prerequisites) {
                if (req==Tech::Count) continue;
                if (!availableTo(req,Faction(f)) || branchOf(req)>row ||
                    (branchOf(req)==row && tierOf(req)>=tier)) return false;
            }
        }
    }
    return true;
}
static_assert(validTrees());

constexpr int researchDuration(Tech tech) {
    constexpr int shared[] = {3, 5, 8}, unique[] = {10, 15, 20};
    if (!validTech(tech)) return 0;
    return (branchOf(tech)<sharedBranches ? shared : unique)[tierOf(tech)];
}
constexpr int researchCost(Tech tech, bool useStone) {
    constexpr int aether[] = {500, 1750, 3500}, stone[] = {3, 9, 17};
    if (!validTech(tech)) return 0;
    const int base = useStone ? stone[tierOf(tech)] : aether[tierOf(tech)];
    return branchOf(tech)>=sharedBranches ? 2*base : base;
}

// Starting research is free. An immediate purchase costs full price, while
// rushing an active project charges only for the unfinished part, rounded up.
constexpr int rushCost(Tech tech, bool useStone, Tech project, int remaining) {
    const int price = researchCost(tech, useStone);
    if (!validTech(tech) || project != tech) return price;
    const int duration = researchDuration(tech);
    return (price * remaining + duration - 1) / duration;
}

// Chart coordinates also determine which regions are closest to the home port.
struct ChartPoint { int x, y; };
inline constexpr ChartPoint regionCentres[] = {
    {114,204}, {222,83}, {188,344}, {305,229}, {423,103},
    {408,367}, {522,229}, {629,84}, {633,346}, {737,204}
};
}
