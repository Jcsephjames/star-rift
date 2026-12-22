#pragma once
#include "shipHull.hpp"
#include "shipUpgrades.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <string_view>

namespace campaign {
// These IDs are written to campaign and Arcade saves. Append new equipment before Count.
enum class Module { None = 0, Laser = 1, Shield = 2, Tractor = 3, Mining = 4, Salvage = 5, Drones = 6, Count };
inline constexpr int equipmentSlotCount=4;
inline constexpr Module shopItems[]{Module::Drones,Module::Laser,Module::Shield,Module::Tractor};
inline constexpr Module workshopItems[]{Module::Mining,Module::Salvage};
inline constexpr float harvestSeconds = .7f;
inline constexpr float tractorRange=180.f, extraTractorRange=60.f, miningSeconds=.45f;
inline constexpr int salvageBonusPercent=25;
struct ModuleDef {
    const char* name;
    UpgradePrice price;
    int draw, defenceBonus;
    int volleyPercent = 0, shieldHp = 0;
    const char* blueprintId = nullptr; // Only manufacturing requires this design.
};
inline constexpr ModuleDef modules[] = {
    {"Empty", {}, 0, 0},
    {"Extra laser", {300, 0, 0, 0}, 1, 2, 20},
    {"Basic shield", {350, 0, 0, 0}, 1, 2, 0, 25},
    {"Tractor beam", {250, 0, 0, 0}, 1, 0},
    {"Mining laser", {300, 0, 350, 120}, 2, 0},
    {"Salvage processor", {300, 0, 150, 200}, 3, 0, 0, 0, "salvage_processor"},
    {"Repair drones", {250, 0, 0, 0}, 1, 2}
};
static_assert(std::size(modules)==int(Module::Count));
constexpr bool validModule(Module m) { return m>Module::None && m<Module::Count; }
constexpr const ModuleDef& moduleDef(Module m) {
    return modules[validModule(m) ? int(m) : 0];
}
constexpr Module moduleForBlueprint(std::string_view id) {
    for (int i=1;i<int(Module::Count);++i)
        if (modules[i].blueprintId && id==modules[i].blueprintId) return Module(i);
    return Module::None;
}

inline Vector2 laserMuzzle(const flight::hull::Pose& pose) {
    const auto mount=pose.model.expansion.mount;
    return pose.world(mount.x,mount.y);
}

struct Loadout {
    std::array<Module,equipmentSlotCount> slots{};

    int count(Module m) const { return int(std::count(slots.begin(),slots.end(),m)); }
    bool empty() const { return count(Module::None)==equipmentSlotCount; }
    bool has(Module m) const { return validModule(m) && count(m)>0; }
    // The end index means there is no match, including when a hull is full.
    int find(Module m) const { return int(std::find(slots.begin(),slots.end(),m)-slots.begin()); }
    int draw() const {
        int power=0;
        for (auto m:slots) power+=moduleDef(m).draw;
        return power;
    }
    int defenceBonus() const {
        int bonus=0;
        for (auto m:slots) bonus+=moduleDef(m).defenceBonus;
        return bonus;
    }
    bool valid(int capacity) const {
        for (auto m:slots) if (m!=Module::None && !validModule(m)) return false;
        return draw()<=capacity;
    }
    bool valid(const CampaignCraft& craft, const ShipUpgrades& upgrades) const {
        return valid(upgrades.reactorCapacity(craft));
    }
};
enum class FitResult { Ok, Invalid, Occupied, Power, Missing, Unaffordable, Full, Locked };
inline constexpr int firstFreeSlot=-1;
inline FitResult validateFit(int capacity, const Loadout& loadout, Module m, int slot=firstFreeSlot) {
    if (!validModule(m) || !loadout.valid(capacity) ||
        slot<firstFreeSlot || slot>=equipmentSlotCount) return FitResult::Invalid;
    if (slot==firstFreeSlot) slot=loadout.find(Module::None);
    if (slot==equipmentSlotCount || loadout.slots[slot]==m) return FitResult::Occupied;
    const int used=loadout.draw()-moduleDef(loadout.slots[slot]).draw;
    if (used+moduleDef(m).draw>capacity) return FitResult::Power;
    return FitResult::Ok;
}
inline FitResult validateFit(const CampaignCraft& craft, const ShipUpgrades& upgrades,
                             const Loadout& loadout, Module m, int slot=firstFreeSlot) {
    return validateFit(upgrades.reactorCapacity(craft),loadout,m,slot);
}

// Only loose units live in the store. Fitting moves a unit onto one hull.
struct Inventory {
    static constexpr int limit=1'000'000'000;
    int& operator[](Module m) {
        assert(validModule(m));
        return stored[int(m)-1];
    }
    int operator[](Module m) const { return validModule(m) ? stored[int(m)-1] : 0; }
    bool valid() const {
        for (int n : stored) if (n<0 || n>limit) return false;
        return true;
    }
private:
    std::array<int,int(Module::Count)-1> stored{};
};

struct ResolvedLoadout {
    int volley, extraDamage, shield, spare;
    Loadout equipment{};
};
inline ResolvedLoadout resolveLoadout(int base, int capacity, const Loadout& loadout) {
    // One extra bolt gets a fraction of the entire volley, rounded once.
    const int extra=(base*moduleDef(Module::Laser).volleyPercent*loadout.count(Module::Laser)+50)/100;
    return {base+extra,extra,moduleDef(Module::Shield).shieldHp*loadout.count(Module::Shield),
            capacity-loadout.draw(),loadout};
}
inline ResolvedLoadout resolveLoadout(const CampaignCraft& craft, const ShipUpgrades& upgrades,
                                      const Loadout& loadout, int training=0) {
    const int base=upgrades.power(craft,training)*flight::hull::layout(craft.id).guns();
    return resolveLoadout(base,upgrades.reactorCapacity(craft),loadout);
}

// These values belong to a single ship for one sortie, never to the pilot or save.
struct ShipSystems {
    static constexpr float delay=5.f, hpPerSecond=5.f;
    int extraDamage=0, maxShield=0, shield=0;
    Loadout equipment{};
    float rechargeDelay=0, fraction=0;

    static constexpr int dronesPerShip=4, repairHp=4;
    static constexpr float repairSeconds=6.f, repairFlashSeconds=.55f;
    int droneKits=0;
    double droneTime=0;
    float repairFlash=0;

    void launch(const ResolvedLoadout& fit) {
        *this={};
        extraDamage=fit.extraDamage;
        shield=maxShield=fit.shield;
        equipment=fit.equipment;
        droneKits=equipment.count(Module::Drones);
    }
    bool has(Module m) const { return equipment.has(m); }
    float tractorReach() const {
        const int n=equipment.count(Module::Tractor);
        return n ? tractorRange+extraTractorRange*(n-1) : 0.f;
    }
    float miningInterval() const { return miningSeconds/std::max(1,equipment.count(Module::Mining)); }
    int salvagePercent() const { return salvageBonusPercent*equipment.count(Module::Salvage); }
    int scrapYield(int amount) const { return amount+amount*salvagePercent()/100; }

    // Campaign hulls track whole HP. The arena player uses floating-point HP.
    template<class HP> void repair(float dt, HP& hp, HP maxHp) {
        if (!droneKits || hp<=0 || dt<=0) return;
        repairFlash=std::max(0.f,repairFlash-dt);
        droneTime+=dt;
        const int pulses=int((droneTime+1e-6)/repairSeconds);
        if (!pulses) return;
        droneTime=std::max(0.,droneTime-pulses*repairSeconds);
        if (hp>=maxHp) return;
        hp=std::min(maxHp,HP(hp+repairHp*droneKits*pulses));
        repairFlash=std::max(0.f,repairFlashSeconds-float(droneTime));
    }
    int absorb(int damage) {
        if (!maxShield || damage<=0) return 0;
        rechargeDelay=delay;
        fraction=0;
        const int taken=std::min(shield,damage);
        shield-=taken;
        return taken;
    }
    void update(float dt) {
        if (shield==maxShield) return;
        const float wait=std::min(dt,rechargeDelay);
        rechargeDelay-=wait;
        fraction+=(dt-wait)*hpPerSecond;
        const int restored=int(fraction+.0001f);
        shield=std::min(maxShield,shield+restored);
        fraction=shield==maxShield ? 0.f : std::max(0.f,fraction-restored);
    }
};
}
