#pragma once
#include "campaignFaction.hpp"
#include "orbitRadar.hpp"

namespace campaign {
enum class System { Hull, Weapon, Engine, Bombs, Radar, Reactor, Count };
inline constexpr int standardUpgradeLevels = 3;
constexpr int maxUpgradeLevel(Faction faction, System system) {
    if (system < System::Hull || system >= System::Count ||
        int(faction) < 0 || int(faction) >= playableFactionCount) return 0;
    if (system==System::Reactor) return standardUpgradeLevels;
    const bool industrial = system == System::Hull || system == System::Engine || system == System::Bombs;
    const bool advanced = industrial ? faction == Faction::Foundry : faction == Faction::Relay;
    return standardUpgradeLevels + advanced;
}
inline constexpr float escortRange = 365.f;

// A ship owns its equipment. Pilot training is applied separately at launch.
struct ShipUpgrades {
    int hull = 0, weapon = 0, engine = 0, bombs = 0, radar = 0, reactor = 0;

    int level(System system) const {
        switch (system) {
        case System::Hull: return hull;
        case System::Weapon: return weapon;
        case System::Engine: return engine;
        case System::Bombs: return bombs;
        case System::Radar: return radar;
        case System::Reactor: return reactor;
        default: return -1;
        }
    }
    bool valid(Faction faction) const {
        for (int i=0;i<int(System::Count);++i) {
            const int value=level(System(i));
            if (value < 0 || value > maxUpgradeLevel(faction,System(i))) return false;
        }
        return true;
    }
    bool empty() const { return !hull && !weapon && !engine && !bombs && !radar && !reactor; }
    bool improve(Faction faction, System system) {
        const int current = level(system);
        if (current < 0 || current >= maxUpgradeLevel(faction,system)) return false;
        switch (system) {
        case System::Hull: ++hull; break;
        case System::Weapon: ++weapon; break;
        case System::Engine: ++engine; break;
        case System::Bombs: ++bombs; break;
        case System::Radar: ++radar; break;
        case System::Reactor: ++reactor; break;
        default: return false;
        }
        return true;
    }

    int maxHull(const CampaignCraft& craft, int training=0) const { return craft.hull + 20*hull + 10*training; }
    int power(const CampaignCraft& craft, int training=0) const { return craft.stats.power + 3*weapon + 2*training; }
    // Foundry engines spend the last level mostly on boost endurance.
    float speedScale() const { return engine > standardUpgradeLevels ? 1.27f : 1.f + .08f*engine; }
    float boostCapacity(const CampaignCraft& craft) const {
        return craft.stats.capacity * (engine > standardUpgradeLevels ? 1.20f : 1.f);
    }
    int capacity(const CampaignCraft& craft) const { return craft.bombs + bombs; }
    int reactorCapacity(const CampaignCraft& craft) const { return craft.baseReactor()+reactor; }
    float sweepSeconds() const { return orbit::starterSweepSeconds - .75f*radar; }
    float detectionBonus() const { return 75.f*radar; }
};

// The system determines the ingredients. Faction specialities extend the tier limit.
struct UpgradePrice {
    int credits, stone, aether, scrap;
};
inline constexpr UpgradePrice upgradePrice(Faction faction, System system, int currentLevel) {
    if (currentLevel < 0 || currentLevel >= maxUpgradeLevel(faction,system)) return {};
    const int tier = currentLevel+1;
    const int credits = 200+150*currentLevel;
    if (system==System::Reactor) return {credits,tier,250*tier,100+50*currentLevel};
    const bool reinforced = system == System::Hull || system == System::Bombs;
    const int scrap = (system == System::Engine ? 20 : 100)*tier;
    return {credits, reinforced ? tier : 0, reinforced ? 0 : 250*tier, scrap};
}
}
