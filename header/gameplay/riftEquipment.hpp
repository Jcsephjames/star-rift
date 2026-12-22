#pragma once
#include "arcadeInput.hpp"
#include "ship.hpp"
#include <algorithm>
#include <array>
#include <optional>
#include <vector>

namespace riftGear {
// The preference survives a restart. All other state belongs to one Rift Fight.
inline bool cardsEnabled = true;
enum class Kind { Blades, Shield, Scrap, Repair, Bomb, Cloak, Siege, Swarm, Relay, Drive, Siphon, Interceptors, Phase, Plasma, Sniper, Decoy, Overdrive, Missiles, Flame, Gravity, Mines };
inline constexpr int slotCount = 4;
// The first five kinds are shared across all ordinary equipment bags.
inline constexpr int kindCount = int(Kind::Bomb) + 1;
inline constexpr int totalKinds = int(Kind::Mines) + 1;
struct EquipmentInfo {
    const char *name, *label;
    float seconds, cooldown;
};
inline constexpr EquipmentInfo gear[] = {
    {"Orbital Blades", "Blades", 2, 8}, {"Impact Shield", "Shield", 2, 10},
    {"Scrap Drone", "Scrap", 4, 12}, {"Repair Drones", "Repair", 0, 6},
    {"Bomb Bay", "Bomb Bay", 0, 0},
    {"Phase Cloak", "Cloak", 3, 14}, {"Siege Field", "Field", 3, 12},
    {"Salvage Swarm", "Swarm", 5, 14}, {"Arc Relay", "Relay", 3, 15},
    {"Siege Drive", "Drive", 4, 14}, {"Siphon Array", "Siphon", 4, 16},
    {"Interceptor Deployment", "Interceptors", 6, 18},
    {"Phase", "Phase", 2, 10}, {"Plasma Laser", "Plasma", 0, 0},
    {"Sniper Laser", "Sniper", 0, 8},
    {"Decoy Beacon", "Decoy", 3, 12},
    {"Overdrive Boost", "Overdrive", 0, 0},
    {"Missile Swarm", "Missiles", 0, 14},
    {"Flamethrower Exhaust", "Flame", 0, 0},
    {"Gravity Well", "Gravity", 3, 14},
    {"Proximity Mines", "Mines", 0, 8},
};
static_assert(std::size(gear) == totalKinds);
// Keep the four original item IDs and all upgrade IDs (48–68) in saved runs.
inline constexpr int firstId = 44;
inline constexpr int bombId = 69;
inline constexpr int captureId = 77; // Build cards occupy 70–76.
inline constexpr int interceptorId = 83;
inline constexpr int phaseId = 84;
inline constexpr int plasmaId = 89;
inline constexpr int sniperId = 90;
inline constexpr int decoyId = 96;
inline constexpr int overdriveId = 100;
inline constexpr int missileId = 104;
inline constexpr int flameId = 109;
inline constexpr int gravityId = 114, minesId = 115;
constexpr bool isCaptured(Kind k) { return k >= Kind::Cloak && k <= Kind::Siphon; }
constexpr int id(Kind k) {
    if (k == Kind::Gravity) return gravityId;
    if (k == Kind::Mines) return minesId;
    if (k == Kind::Flame) return flameId;
    if (k == Kind::Missiles) return missileId;
    if (k == Kind::Overdrive) return overdriveId;
    if (k == Kind::Decoy) return decoyId;
    if (k == Kind::Sniper) return sniperId;
    if (k == Kind::Plasma) return plasmaId;
    if (k == Kind::Phase) return phaseId;
    if (k == Kind::Interceptors) return interceptorId;
    return isCaptured(k) ? captureId + int(k) - kindCount : k == Kind::Bomb ? bombId : firstId + int(k);
}
constexpr bool isGear(int upgrade) {
    return (upgrade >= firstId && upgrade <= id(Kind::Repair)) || upgrade == bombId || upgrade == interceptorId || upgrade == phaseId ||
           upgrade == plasmaId || upgrade == sniperId || upgrade == decoyId || upgrade == overdriveId ||
           upgrade == missileId || upgrade == flameId || upgrade == gravityId || upgrade == minesId || (upgrade >= captureId && upgrade <= id(Kind::Siphon));
}
constexpr Kind kind(int upgrade) {
    if (upgrade == gravityId) return Kind::Gravity;
    if (upgrade == minesId) return Kind::Mines;
    if (upgrade == flameId) return Kind::Flame;
    if (upgrade == missileId) return Kind::Missiles;
    if (upgrade == overdriveId) return Kind::Overdrive;
    if (upgrade == decoyId) return Kind::Decoy;
    if (upgrade == sniperId) return Kind::Sniper;
    if (upgrade == plasmaId) return Kind::Plasma;
    if (upgrade == phaseId) return Kind::Phase;
    if (upgrade == interceptorId) return Kind::Interceptors;
    return upgrade >= captureId ? Kind(upgrade - captureId + kindCount)
                                : upgrade == bombId ? Kind::Bomb : Kind(upgrade - firstId);
}
constexpr const char* name(Kind k) { return gear[int(k)].name; }
constexpr int draftItemCount(const Ship&) { return kindCount + 9; }

// Keep this order aligned with the original 3D playtest. Primary is the
// action the pilot controls, independent of which card arrived first.
enum class Fusion { None=-1, SingularityMine, SolarEngine, Juggernaut, RailCannon,
                    SalvageBay, TrojanBeacon, CarrierGroup };
struct FusionRecipe {
    const char* name;
    Kind primary, partner;
};
inline constexpr std::array<FusionRecipe,7> fusionRecipes{{
    {"Singularity Mine", Kind::Gravity, Kind::Mines},
    {"Solar Engine", Kind::Overdrive, Kind::Flame},
    {"Juggernaut", Kind::Shield, Kind::Blades},
    {"Rail Cannon", Kind::Sniper, Kind::Plasma},
    {"Salvage Bay", Kind::Scrap, Kind::Repair},
    {"Trojan Beacon", Kind::Decoy, Kind::Bomb},
    {"Carrier Group", Kind::Interceptors, Kind::Missiles}
}};
constexpr bool validFusion(Fusion f) { return unsigned(f) < fusionRecipes.size(); }
constexpr const char* name(Fusion f) { return validFusion(f) ? fusionRecipes[int(f)].name : ""; }
constexpr Fusion fusionFor(Kind k) {
    for (int i=0; i<int(fusionRecipes.size()); ++i) {
        const auto& recipe = fusionRecipes[i];
        if (k == recipe.primary || k == recipe.partner) return Fusion(i);
    }
    return Fusion::None;
}

// Bind buttons to the order the player picks active items, never to an item ID.
struct Control {
    int button, key;
    const char* padText;
    const char* keyText;
};
inline constexpr Control controls[slotCount] = {
    {GAMEPAD_BUTTON_RIGHT_FACE_DOWN,  KEY_ONE,   PAD_SOUTH_TEXT, "1"},
    {GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, KEY_TWO,   PAD_EAST_TEXT,  "2"},
    {GAMEPAD_BUTTON_RIGHT_FACE_LEFT,  KEY_THREE, PAD_WEST_TEXT,  "3"},
    {GAMEPAD_BUTTON_RIGHT_FACE_UP,    KEY_FOUR,  PAD_NORTH_TEXT, "4"}
};
constexpr bool needsBoost(Kind k) { return k == Kind::Overdrive || k == Kind::Flame; }
constexpr bool passive(Kind k) { return k == Kind::Repair || k == Kind::Plasma || needsBoost(k); }
constexpr bool instantWeapon(Kind k) { return k == Kind::Sniper || k == Kind::Missiles || k == Kind::Mines; }
constexpr bool timedActive(Kind k) { return !passive(k) && k != Kind::Bomb && !instantWeapon(k); }

struct Modifiers {
    int allCooldown = 0, durationPercent = 0;
    std::array<int, totalKinds> faster{}, seconds{};
    int phaseTimeMs = 0, phaseFirePercent = 0;
    int sniperDamagePercent = 0;
    int missileRangeBonus = 0, extraMissiles = 0, warheadPercent = 0;
    bool stickyFlames = false;
    int flamePower = 0, flameWidth = 0, flameTime = 0;
    int gravityRangeBonus = 0, mineBlastBonus = 0, minePower = 0;
    int decoyRangeBonus = 0;
    int boostCapacityPercent = 0, dodgeBonus = 0, boostGainPercent = 0;
    int bladePercent = 0, extraBlades = 0, orbit = 0, ramPercent = 0;
    int scrapSpeedPercent = 0, reach = 0;
    bool pickupDrone = false;
    int repairBonus = 0, extraDrones = 0;
    bool conversion = false, reconstruction = false, bloodthirsty = false, overclock = false;
    bool sniperPierce = false, sniperKillRefund = false;
};

struct Component {
    Kind type{};
    int rank = 0;
    int button = -1; // Replacing passive drones must not rebind later items.
    float span = 0, left = 0, recharge = 0, extension = 0;
};
// One physical slot, one button. The partner keeps its own rank and clocks
// (notably Repair Drones) so a fusion never resets charge or merges ranks.
struct Slot : Component {
    Fusion fusion = Fusion::None;
    Component partner{};
    constexpr Slot() = default;
    constexpr Slot(Kind k, int level, int input = -1) : Component{k,level,input} {}
};
constexpr const char* name(const Slot& s) {
    return s.fusion == Fusion::None ? name(s.type) : name(s.fusion);
}
constexpr bool contains(const Slot& s, Kind k) {
    return s.type == k || (s.fusion != Fusion::None && s.partner.type == k);
}
struct Mine { Vector2 position; float age = 0; };
// A wave-five sample never occupies a slot, binds an equipment button or
// qualifies the player for upgrades. A nonzero span means the use was spent.
struct Prototype {
    std::optional<Kind> type;
    float span = 0, left = 0;
    bool ready() const { return type && span == 0; }
};
struct Performance {
    int kills = 0;
    float restored = 0;
    int scrap = 0, uses = 0;
};
struct Rack {
    bool enabled = false;
    int count = 0;
    std::array<Slot, slotCount> slots{};
    Modifiers mods{};
    Vector2 beacon{}, well{};
    std::vector<Mine> mines{};
    Prototype prototype{};
    // Card replacements reuse slots. Credit the item that did the work.
    std::array<Performance, totalKinds> stats{};
};
inline Rack rack;
inline Performance performance(const Slot& slot, const Rack& equipment = rack) {
    auto total = equipment.stats[int(slot.type)];
    if (validFusion(slot.fusion)) {
        const auto& other = equipment.stats[int(slot.partner.type)];
        total.kills += other.kills;
        total.restored += other.restored;
        total.scrap += other.scrap;
        total.uses += other.uses;
    }
    return total;
}
inline bool fused(Fusion f, const Rack& equipment = rack) {
    if (!equipment.enabled || !validFusion(f)) return false;
    for (int i=0; i<equipment.count; ++i) if (equipment.slots[i].fusion == f) return true;
    return false;
}
inline float gravityRange(const Modifiers& m = rack.mods) { return 360.f + m.gravityRangeBonus; }
inline float mineBlast(const Modifiers& m = rack.mods) { return 100.f + m.mineBlastBonus; }
inline float mineDamage(int rank, const Modifiers& m = rack.mods) {
    return (24.f + 4.f*(rank-1)) * (1.f + m.minePower*.01f);
}
inline float flameDamage(int rank, const Modifiers& m = rack.mods) {
    return (4.f + rank) * (1.f + .01f*m.flamePower);
}
inline float flameRadius(const Modifiers& m = rack.mods) { return 16.f + m.flameWidth*.5f; }
inline float flameLifetime(const Modifiers& m = rack.mods) { return 1.5f + .5f*m.flameTime; }
inline constexpr float stickyDuration = 3.f;
inline constexpr float burnInterval = .25f;
inline int missileCount(const Modifiers& m = rack.mods) { return 6 + m.extraMissiles; }
inline int missileRange(const Modifiers& m = rack.mods) { return 600 + m.missileRangeBonus; }
inline float missileDamage(int rank, const Modifiers& m = rack.mods) {
    return (10.f + 2.f*(rank-1)) * (1.f + .01f*m.warheadPercent);
}
inline float decoyRange(const Modifiers& m = rack.mods) { return 520.f + m.decoyRangeBonus; }
inline void reset(bool enabled) { rack = {enabled}; }

// Later levels give diminishing returns so even an endless run has downtime.
constexpr float growth(int rank) { return (rank - 1.f) / (rank + 2.f); }
constexpr float plasmaRangeFraction = .25f;
constexpr float plasmaDamageMultiplier(int rank) { return 1.f + .5f * growth(rank); }
inline int sniperDamage(int rank, const Modifiers& m = rack.mods) {
    return int((48.f + 36.f * growth(rank)) * (1.f + .01f * m.sniperDamagePercent) + .5f);
}
inline constexpr float sniperKillRefundSeconds = 2.f;
inline float duration(Kind k, int rank, const Modifiers& m = rack.mods) {
    if (!timedActive(k)) return 0.f;
    const float base = gear[int(k)].seconds;
    return (base * (1.f + growth(rank)) + m.seconds[int(k)] +
            (k == Kind::Phase ? m.phaseTimeMs * .001f : 0.f)) * (1.f + m.durationPercent * .01f);
}
constexpr int maxReduction = 50;
// These two pairs now fire from a shared activation. Both local cooldown
// upgrades still apply, and the global bonus is counted only once.
inline int sharedReduction(Kind k, const Modifiers& m, const Rack& equipment = rack) {
    const auto f = fusionFor(k);
    if ((f != Fusion::SingularityMine && f != Fusion::Juggernaut) || !fused(f,equipment)) return 0;
    const auto& pair = fusionRecipes[int(f)];
    return m.faster[int(pair.primary == k ? pair.partner : pair.primary)];
}
inline int itemReductionLimit(Kind k, const Modifiers& m) {
    return std::max(0, maxReduction - m.allCooldown - sharedReduction(k,m));
}
inline int reduction(Kind k, const Modifiers& m = rack.mods, const Rack& equipment = rack) {
    return std::min(maxReduction, m.allCooldown + m.faster[int(k)] + sharedReduction(k,m,equipment));
}
inline float cooldown(Kind k, const Modifiers& m = rack.mods, const Rack& equipment = rack) {
    return gear[int(k)].cooldown * (100 - reduction(k,m,equipment)) / 100.f;
}
inline float bladeDamage(int rank, const Modifiers& m = rack.mods) {
    return (10.f + 15.f * growth(rank)) * (1.f + m.bladePercent * .01f);
}
inline int bladeCount(const Modifiers& m = rack.mods) { return 3 + m.extraBlades; }
inline float orbitBonus() { return float(rack.mods.orbit); }
inline int repairAmount(int rank, const Modifiers& m = rack.mods) {
    return 4 + (rank - 1) + m.repairBonus + 2 * m.extraDrones;
}
inline float scrapSpeed(const Modifiers& m = rack.mods) { return 540.f * (1.f + m.scrapSpeedPercent * .01f); }
inline float scrapReach(const Modifiers& m = rack.mods) { return 16.f + m.reach; }

// Slots stay in acquisition order. Repeats preserve the current charge.
inline int slotFor(Kind k, const Rack& equipment = rack) {
    for (int i = 0; i < equipment.count; ++i)
        if (contains(equipment.slots[i],k)) return i;
    return equipment.count;
}
// Show the final loadout first. Captured tech can displace an item or a whole
// fusion. Include earlier contributions only if no current slot covers them.
struct PerformanceRows {
    const Rack& equipment;
    std::array<Kind, totalKinds> earlier{};
    int count = 0;
    explicit PerformanceRows(const Rack& source = rack) : equipment(source) {
        if (!equipment.enabled) return;
        count = equipment.count;
        for (int i = 0; i < totalKinds; ++i) {
            const auto& stats = equipment.stats[i];
            if (!stats.uses && !stats.kills && !stats.scrap && !stats.restored) continue;
            if (slotFor(Kind(i), equipment) == equipment.count) earlier[count++] = Kind(i);
        }
    }
    Slot slot(int i) const {
        return i < equipment.count ? equipment.slots[i] : Slot{earlier[i], 0};
    }
};
inline Component* component(Kind k, Rack& equipment = rack) {
    const int i = slotFor(k,equipment);
    if (i == equipment.count) return nullptr;
    auto& slot = equipment.slots[i];
    return slot.type == k ? static_cast<Component*>(&slot) : &slot.partner;
}
inline const Component* find(Kind k) { return component(k); }
template<class F> inline void forEachComponent(F visit, Rack& equipment = rack) {
    for (int i=0; i<equipment.count; ++i) {
        auto& slot = equipment.slots[i];
        visit(static_cast<Component&>(slot));
        if (slot.fusion != Fusion::None) visit(slot.partner);
    }
}
inline int level(Kind k) { const auto* s = find(k); return s ? s->rank : 0; }

inline Fusion availableFusion(Kind acquired) {
    const Fusion f = fusionFor(acquired);
    if (!rack.enabled || f == Fusion::None || fused(f)) return Fusion::None;
    const auto& recipe = fusionRecipes[int(f)];
    return level(recipe.primary) && level(recipe.partner) ? f : Fusion::None;
}
inline int fusionBinding(Fusion f) {
    if (!validFusion(f)) return -1;
    const auto& recipe = fusionRecipes[int(f)];
    for (int i=0; i<rack.count; ++i) {
        const auto& s = rack.slots[i];
        if ((s.type == recipe.primary || s.type == recipe.partner) && s.button >= 0)
            return s.button;
    }
    return -1;
}
inline bool combine(Fusion f) {
    if (!validFusion(f)) return false;
    const auto& recipe = fusionRecipes[int(f)];
    if (availableFusion(recipe.primary) != f) return false;
    const int a = slotFor(recipe.primary), b = slotFor(recipe.partner);
    const float primaryDelay = cooldown(recipe.primary), partnerDelay = cooldown(recipe.partner);
    auto combined = rack.slots[a];
    combined.fusion = f;
    combined.button = fusionBinding(f);
    combined.partner = rack.slots[b];
    combined.partner.button = -1;
    // Keep acquisition order and the bindings of all unrelated equipment.
    auto& slot = rack.slots[std::min(a,b)];
    slot = combined;
    for (int i=std::max(a,b); i+1<rack.count; ++i) rack.slots[i] = rack.slots[i+1];
    rack.slots[--rack.count] = {};
    if (primaryDelay > 0) slot.recharge *= cooldown(slot.type) / primaryDelay;
    if (partnerDelay > 0) slot.partner.recharge *= cooldown(slot.partner.type) / partnerDelay;
    return true;
}
inline int overdriveCapacity(const Modifiers& m = rack.mods) { return 25 + m.boostCapacityPercent; }
inline int overdriveDistance(const Modifiers& m = rack.mods) { return 120 + m.dodgeBonus; }
inline int overdriveGain(const Modifiers& m = rack.mods) { return 200 + m.boostGainPercent; }
constexpr float overdriveRegen(int rank) { return .5f * growth(rank); }
inline int nextBinding() {
    std::array<bool, slotCount> used{};
    for (int i = 0; i < rack.count; ++i)
        if (rack.slots[i].button >= 0) used[rack.slots[i].button] = true;
    for (int i = 0; i < slotCount; ++i) if (!used[i]) return i;
    return -1;
}
inline int binding(Kind k) {
    if (const auto* s = find(k)) return s->button;
    return passive(k) || rack.count == slotCount ? -1 : nextBinding();
}
inline const char* buttonLabel(Kind k) {
    const int index = binding(k);
    return index >= 0 ? controls[index].padText : "AUTO";
}
inline const char* keyboardLabel(Kind k) {
    const int index = binding(k);
    return index >= 0 ? controls[index].keyText : "AUTO";
}
inline bool pressed(Kind k) {
    if (!level(k)) return false;
    const int index = binding(k);
    return index >= 0 && (PadPressed(controls[index].button) || IsKeyPressed(controls[index].key));
}
inline float remaining(Kind k, Rack& equipment = rack) {
    if (equipment.prototype.type == k && equipment.prototype.left > 0) return equipment.prototype.left;
    const auto* s = component(k,equipment);
    return s ? s->left : 0.f;
}
inline bool active(Kind k) { return remaining(k) > 0.f; }
inline float phaseFireRateScale() { return active(Kind::Phase) ? rack.mods.phaseFirePercent / 100.f : 1.f; }
inline float elapsed(Kind k, Rack& equipment = rack) {
    if (equipment.prototype.type == k && equipment.prototype.left > 0) return equipment.prototype.span - equipment.prototype.left;
    const auto* s = component(k,equipment);
    return s ? s->span - s->left : 0.f;
}

inline int repairDroneCount(const Modifiers& m = rack.mods) {
    return level(Kind::Repair) ? std::min(4,level(Kind::Repair)) + m.extraDrones : 0;
}
inline float shieldRamMultiplier() {
    return (active(Kind::Shield) ? 1.f + rack.mods.ramPercent * .01f : 1.f) *
           (active(Kind::Drive) ? 2.f : 1.f);
}

inline bool equip(Kind k, int levels) {
    if (!rack.enabled || levels <= 0) return false;
    if (auto* part = component(k)) {
        part->rank += levels;
        return true;
    }
    if (rack.count >= slotCount) return false;
    auto& s = rack.slots[rack.count];
    s = {k, levels, binding(k)};
    if (k == Kind::Repair) s.recharge = cooldown(k);
    ++rack.count;
    return true;
}
inline bool activate(int i, Rack& equipment = rack) {
    if (i < 0 || i >= equipment.count) return false;
    auto& s = equipment.slots[i];
    if (passive(s.type) || s.type == Kind::Bomb || remaining(s.type,equipment)>0 || s.recharge > 0) return false;
    s.extension = 0;
    s.span = s.left = duration(s.type,s.rank,equipment.mods);
    s.recharge = cooldown(s.type,equipment.mods,equipment);
    ++equipment.stats[int(s.type)].uses;
    return true;
}
inline void reduceCooldownsOnKill() {
    if (!rack.mods.overclock) return;
    forEachComponent([](Component& s) {
        if (s.type != Kind::Phase) s.recharge = std::max(0.f, s.recharge - 1.f);
    });
}
inline void equipmentKill(Kind source) {
    if (!active(source)) return;
    if (source == Kind::Blades && rack.mods.bloodthirsty) {
        auto& blades = *component(source);
        // Raise the span too so the current orbit never jumps backwards.
        if (blades.extension < 3.f) {
            blades.span += .5f;
            blades.left += .5f;
            blades.extension += .5f;
        }
    }
    reduceCooldownsOnKill();
}

inline float rechargeRate(Kind type, bool lowHull, const Modifiers& m = rack.mods) {
    return type == Kind::Repair && lowHull && m.reconstruction ? 2.f : 1.f;
}
inline void tick(float dt, bool lowHull = false, Rack& equipment = rack) {
    forEachComponent([&](Component& s) {
        const float rechargeTime = std::max(0.f, dt - s.left);
        s.recharge -= rechargeRate(s.type,lowHull,equipment.mods) * rechargeTime;
        if (s.recharge < 0.0001f) s.recharge = 0;
        s.left = std::max(0.f, s.left - dt);
    },equipment);
}
}
