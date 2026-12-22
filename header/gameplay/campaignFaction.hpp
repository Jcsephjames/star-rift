#pragma once
#include "flightModel.hpp"
#include <iterator>

namespace campaign {
enum class Faction { Relay, Foundry, Outcasts, Count };
// Relations are symmetric and stay the same whichever faction the player commands.
enum class Relation { Friendly, AtWar, Hostile };
constexpr Relation relation(Faction a, Faction b) {
    if (a == b) return Relation::Friendly;
    return a == Faction::Outcasts || b == Faction::Outcasts ? Relation::Hostile : Relation::AtWar;
}

// A ship keeps its duty when pilots transfer. These IDs are stored in campaign saves.
enum class Role { Escort, Wing, Miner };
constexpr const char* roleName(Role role) {
    switch (role) {
    case Role::Wing: return "WING";
    case Role::Miner: return "MINER";
    case Role::Escort: return "ESCORT";
    }
    return "ESCORT";
}
inline constexpr int factionCount = static_cast<int>(Faction::Count);
inline constexpr int maxCraftCount = 4, pilotCount = 3;
constexpr Faction primaryRival(Faction player) {
    return player == Faction::Relay ? Faction::Foundry : Faction::Relay;
}
constexpr Faction secondaryRival(Faction player) {
    return player == Faction::Outcasts ? Faction::Foundry : Faction::Outcasts;
}

// Ship IDs match the registry used for sprites and hangar models.
struct CampaignCraft {
    int id, hull, bombs, price, scrapPrice;
    const flight::Fighter& stats;

    // Class follows the unmodified hull. Pilot bonuses and armour cannot
    // change reactor class when a crew moves between ships.
    enum class Class { Light, Medium, Heavy };
    constexpr Class hullClass() const {
        return hull<100 ? Class::Light : hull<120 ? Class::Medium : Class::Heavy;
    }
    constexpr const char* hullClassName() const {
        return hullClass()==Class::Light ? "Light" : hullClass()==Class::Medium ? "Medium" : "Heavy";
    }
    static constexpr int reactorFor(Class size) { return 4+int(size); }
    constexpr int baseReactor() const { return reactorFor(hullClass()); }
};
inline constexpr CampaignCraft kestrel{0, 100, 2, 250, 220, flight::kestrel};
inline constexpr CampaignCraft quickDraft{5, 75, 1, 200, 160, flight::courier};
inline constexpr CampaignCraft boilerLance{1, 125, 4, 400, 320, flight::boilerLance};
inline constexpr int lifelineId = 13; // Arcade prototype, outside the campaign roster.
inline constexpr CampaignCraft blackDraft{6, 120, 2, 250, 220, flight::blackDraft};
inline constexpr CampaignCraft sootMoth{2, 75, 1, 200, 160, flight::sootMoth};
inline constexpr CampaignCraft cinderHauler{3, 140, 4, 400, 320, flight::cinderHauler};

// Append to the original nine Arcade ships to preserve saved unlocks and records.
inline constexpr flight::Fighter shrikeRig{235,1.5f,7,680,.19f,480,{3,9},300};
inline constexpr flight::Fighter magpieRig{175,1.25f,10,560,.38f,590,{4,10},250};
inline constexpr flight::Fighter jackdawRig{225,1.65f,9,740,.27f,640,{3,12},375};
inline constexpr flight::Fighter rookRig{165,1.3f,13,550,.46f,740,{5,14},325};
inline constexpr CampaignCraft shrike{9, 70, 1, 175, 100, shrikeRig};
inline constexpr CampaignCraft magpie{10, 105, 2, 250, 140, magpieRig};
inline constexpr CampaignCraft jackdaw{11, 90, 2, 325, 200, jackdawRig};
inline constexpr CampaignCraft rook{12, 135, 4, 400, 240, rookRig};

// Refitted commanders can have different names from the same underlying hull.
constexpr bool isBomber(int shipType) {
    return shipType == boilerLance.id || shipType == cinderHauler.id || shipType == rook.id;
}

// Hostile swarms use the same models but the enemy damage scale.
inline constexpr flight::Fighter salvageRig{175,1.2f,3,520,.7f,440,{3,8},200};
inline constexpr flight::Fighter raiderRig{235,1.5f,4,610,.45f,470,{3,9},250};
inline constexpr CampaignCraft salvager{magpie.id, 8, 0, 0, 0, salvageRig};
inline constexpr CampaignCraft raider{shrike.id, 4, 0, 0, 0, raiderRig};

struct Squadron {
    const CampaignCraft& lead;
    const CampaignCraft& wing;
};
struct PilotSpec {
    const char *name, *callsign;
    int price, level; // Starting training is zero-based. Each level adds 10 hull and 2 power.
    bool female;
};
struct FactionRoster {
    const char* saveKey;
    const CampaignCraft* craft[maxCraftCount];
    PilotSpec pilots[pilotCount];
};
// Save files use faction-local indices. Preserve the order of these lists.
inline constexpr FactionRoster rosters[] = {
    {"relay", {&kestrel, &quickDraft, &boilerLance},
     {{"Mara Voss", "MARA", 0, 0, true}, {"Eli Cross", "CROSS", 150, 1, false}, {"Nia Vale", "VALE", 300, 2, true}}},
    {"foundry", {&blackDraft, &sootMoth, &cinderHauler},
     {{"Rook", "ROOK", 0, 0, false}, {"Tess Flint", "FLINT", 150, 1, true}, {"Bram Pike", "PIKE", 300, 2, false}}},
    {"outcasts", {&magpie, &shrike, &jackdaw, &rook},
     {{"Kit Ravel", "KIT", 0, 0, true}, {"Jax Bell", "JAX", 150, 1, false}, {"Ora Flint", "ORA", 300, 2, true}}}
};
// Only commanders with a roster can start a campaign or own a save slot.
inline constexpr int playableFactionCount = std::size(rosters);
static_assert(playableFactionCount == factionCount);

constexpr const FactionRoster& roster(Faction faction) {
    return rosters[static_cast<int>(faction)];
}
constexpr int craftCountFor(Faction faction) {
    int count = 0;
    for (const auto* craft : roster(faction).craft) if (craft) ++count;
    return count;
}
constexpr const CampaignCraft& craftFor(Faction faction, int index) {
    return *roster(faction).craft[index];
}
constexpr int shipPrice(Faction faction, int index) {
    return craftFor(faction,index).price;
}
constexpr const PilotSpec& pilotFor(Faction faction, int index) {
    return roster(faction).pilots[index];
}
constexpr Squadron squadron(Faction faction, bool swapped = false) {
    return {craftFor(faction,swapped ? 1 : 0), craftFor(faction,swapped ? 0 : 1)};
}
}
