#pragma once
#include "bombs.hpp"
#include "cardDraft.hpp"
#include "riftEquipment.hpp"
#include <optional>

namespace riftGear {
// These IDs are stored in Arcade run history. Bomb Bay follows them at 69.
enum class Perk {
    Edges = 48, Deployment, BladeTime, ExtraBlade, Orbit, Bloodthirsty,
    Repairs, ExtraDrone, RepairSpeed, Conversion, Reconstruction,
    ShieldSpeed, ShieldTime, Ram,
    Thrusters, Winch, Recall, ScrapTime,
    Recharge, Operation, Overclock,
    PhaseCycle = 85, PhaseWindow, PhaseFire = 88,
    SniperCycle = 91, SniperCharge, SniperPierce, SniperRefund,
    PickupDrone = 95,
    DecoyCycle = 97, DecoyRange, DecoyTime,
    OverdriveTank = 101, OverdriveDodge, OverdriveThrust,
    MissileCycle = 105, MissileRange, Warheads, MissilePods,
    HotFuel = 110, WideNozzles, SlowBurn, StickyFlames,
    GravityCycle = 116, GravityRange, GravityTime, MineCycle, MineBlast, MinePower
};
static_assert(int(Perk::Overclock) < bombId);
inline constexpr int retiredPhaseImpactId = 87;

// These existing cards still use the ordinary run modifiers and artwork.
// Legacy capacity cards can also fit a bay to an unarmed hull in Raider Hunt.
inline constexpr DraftCard bombUpgrades[] = {
    {UPGRADE_BLAST_LINING, "Blast Lining", "+10% bomb damage\n-10% blast damage taken", UpgradeRarity::COMMON},
    {UPGRADE_BLAST_SHIELDING, "Blast Shielding", "+20% bomb damage\n-20% blast damage taken", UpgradeRarity::RARE},
    {UPGRADE_BOMB_RACK, "Spare Bomb Rack", "+1 bomb capacity and ammo", UpgradeRarity::RARE},
    {UPGRADE_BOMB_BAY, "Expanded Bomb Bay", "+2 bomb capacity and ammo", UpgradeRarity::EPIC},
    {UPGRADE_SIEGE_PAYLOAD, "Siege Payload", "+100% blast damage\n-50% blast damage taken", UpgradeRarity::LEGENDARY},
};
inline const DraftCard* bombUpgrade(int upgrade) {
    for (const auto& card : bombUpgrades) if (card.upgradeId == upgrade) return &card;
    return nullptr;
}

inline bool canUpgradeBombs(int upgrade) {
    if (rack.enabled) return level(Kind::Bomb) > 0;
    return GetBombCapacity() > 0 || upgrade == UPGRADE_BOMB_RACK || upgrade == UPGRADE_BOMB_BAY;
}

inline int bombCapacityGain(int levels) {
    return levels + (level(Kind::Bomb) ? 0 : bomb::standardCapacity - 1);
}

struct PerkCard {
    Perk perk;
    UpgradeRarity rarity;
    std::optional<Kind> item; // Empty for upgrades shared across equipment.
    const char* title;
    const char* amount;
    const char* effect;
    const char* detail;
};

inline constexpr PerkCard perks[] = {
    {Perk::Edges, UpgradeRarity::COMMON, Kind::Blades, "Sharpened Edges", "+20%", "Blade damage", "Stacks with melee upgrades"},
    {Perk::Deployment, UpgradeRarity::COMMON, Kind::Blades, "Rapid Deployment", "-15%", "Blade cooldown", "Up to 50% total reduction"},
    {Perk::BladeTime, UpgradeRarity::RARE, Kind::Blades, "Extended Deployment", "+1s", "Blade duration", "Applies on the next activation"},
    {Perk::ExtraBlade, UpgradeRarity::RARE, Kind::Blades, "Additional Blade", "+1", "Orbiting blade", "More strikes per revolution"},
    {Perk::Orbit, UpgradeRarity::EPIC, Kind::Blades, "Expanding Orbit", "+12", "Extra blade reach", "Cut ships farther from your hull"},
    {Perk::Bloodthirsty, UpgradeRarity::LEGENDARY, Kind::Blades, "Bloodthirsty Blades", "+0.5s", "Per blade kill", "Up to 3s extra per activation"},
    {Perk::Repairs, UpgradeRarity::COMMON, Kind::Repair, "Efficient Repairs", "+2 HP", "Healing per cycle", "Applies to every repair pulse"},
    {Perk::ExtraDrone, UpgradeRarity::RARE, Kind::Repair, "Additional Repair Drone", "+1", "Repair drone", "Adds 2 HP to each pulse"},
    {Perk::RepairSpeed, UpgradeRarity::RARE, Kind::Repair, "Accelerated Repairs", "-20%", "Repair interval", "Shorter wait between pulses"},
    {Perk::Conversion, UpgradeRarity::EPIC, Kind::Repair, "Shield Conversion", "50%", "Excess repairs to shield", "Up to 10 shield HP for 2s"},
    {Perk::Reconstruction, UpgradeRarity::LEGENDARY, Kind::Repair, "Reconstruction", "2x", "Repair speed", "While hull is below 30%"},
    {Perk::ShieldSpeed, UpgradeRarity::COMMON, Kind::Shield, "Shield Cycling", "-15%", "Shield cooldown", "Up to 50% total reduction"},
    {Perk::ShieldTime, UpgradeRarity::EPIC, Kind::Shield, "Sustained Barrier", "+1s", "Shield duration", "Applies on the next activation"},
    {Perk::Ram, UpgradeRarity::RARE, Kind::Shield, "Impact Drive", "+25%", "Ram damage", "While Impact Shield is active"},
    {Perk::Thrusters, UpgradeRarity::COMMON, Kind::Scrap, "Drone Thrusters", "+25%", "Scrap drone speed", "Reach distant drops faster"},
    {Perk::Winch, UpgradeRarity::RARE, Kind::Scrap, "Salvage Winch", "+12", "Drone pickup radius", "Stacks with pickup range"},
    {Perk::Recall, UpgradeRarity::COMMON, Kind::Scrap, "Fast Recall", "-15%", "Scrap drone cooldown", "Launch the drone more often"},
    {Perk::ScrapTime, UpgradeRarity::EPIC, Kind::Scrap, "Long Haul", "+2s", "Scrap drone duration", "Applies on the next activation"},
    {Perk::PickupDrone, UpgradeRarity::RARE, Kind::Scrap, "Pickup Drone", "ALL", "Collect all pickup types", "Skip repairs and bombs when full"},
    {Perk::Recharge, UpgradeRarity::COMMON, {}, "Rapid Recharge", "-10%", "All equipment cooldowns", "Includes automatic repairs"},
    {Perk::Operation, UpgradeRarity::RARE, {}, "Extended Operation", "+15%", "Active equipment duration", "Includes captured technology"},
    {Perk::Overclock, UpgradeRarity::EPIC, {}, "Overclocked Systems", "-1s", "Other cooldowns per kill", "Phase is excluded"},
    {Perk::PhaseCycle, UpgradeRarity::COMMON, Kind::Phase, "Phase Cycling", "-15%", "Phase cooldown", "Up to 50% total reduction"},
    {Perk::PhaseWindow, UpgradeRarity::RARE, Kind::Phase, "Phase Wake", "+0.15s", "Phase duration", "Up to +0.45s"},
    {Perk::PhaseFire, UpgradeRarity::EPIC, Kind::Phase, "Phase Fire", "+10%", "Normal laser fire rate in Phase", "Stacks up to 100% of normal fire rate"},
    {Perk::SniperCycle, UpgradeRarity::COMMON, Kind::Sniper, "Quick Chamber", "-15%", "Sniper cooldown", "Up to 50% total reduction"},
    {Perk::SniperCharge, UpgradeRarity::RARE, Kind::Sniper, "Capacitor Bank", "+25%", "Sniper damage", "Stacks up to +100% damage"},
    {Perk::SniperPierce, UpgradeRarity::EPIC, Kind::Sniper, "Piercing Shot", "+1", "Targets per shot", "Pass through the first regular fighter"},
    {Perk::SniperRefund, UpgradeRarity::LEGENDARY, Kind::Sniper, "Kill Confirm", "-2s", "Cooldown refund on a kill", "Refunds once per shot"},
    {Perk::DecoyCycle, UpgradeRarity::COMMON, Kind::Decoy, "Beacon Cycling", "-15%", "Beacon cooldown", "Up to 50% total reduction"},
    {Perk::DecoyRange, UpgradeRarity::RARE, Kind::Decoy, "Signal Amplifier", "+100 m", "Attraction radius", "Draw in fighters from farther away"},
    {Perk::DecoyTime, UpgradeRarity::EPIC, Kind::Decoy, "Long Broadcast", "+1s", "Beacon duration", "Applies on the next activation"},
    {Perk::OverdriveTank, UpgradeRarity::COMMON, Kind::Overdrive, "Reserve Cells", "+10%", "Boost capacity bonus", "Up to +55% total from Overdrive"},
    {Perk::OverdriveDodge, UpgradeRarity::RARE, Kind::Overdrive, "Vector Jets", "+10 m", "Roll and dodge distance", "Up to 150 m"},
    {Perk::OverdriveThrust, UpgradeRarity::EPIC, Kind::Overdrive, "Afterburners", "+0.25×", "Boost speed gain", "Up to 3× the usual speed gain"},
    {Perk::MissileCycle, UpgradeRarity::COMMON, Kind::Missiles, "Rapid Reload", "-15%", "Swarm cooldown", "Up to 50% total reduction"},
    {Perk::MissileRange, UpgradeRarity::RARE, Kind::Missiles, "Long Range Radar", "+100 m", "Targeting radius", "Up to 900 m"},
    {Perk::Warheads, UpgradeRarity::EPIC, Kind::Missiles, "Heavy Warheads", "+25%", "Damage per missile", "Up to +100% damage"},
    {Perk::MissilePods, UpgradeRarity::LEGENDARY, Kind::Missiles, "Twin Launchers", "+2", "Missiles per swarm", "Up to 12 missiles"},
    {Perk::HotFuel, UpgradeRarity::COMMON, Kind::Flame, "Hot Fuel", "+20%", "Flame damage", "Up to +100% damage"},
    {Perk::WideNozzles, UpgradeRarity::RARE, Kind::Flame, "Wide Nozzles", "+8 m", "Trail width", "Up to 56 m wide"},
    {Perk::SlowBurn, UpgradeRarity::EPIC, Kind::Flame, "Slow Burn", "+0.5s", "Trail lifetime", "Up to 3 seconds"},
    {Perk::GravityCycle, UpgradeRarity::COMMON, Kind::Gravity, "Flux Capacitor", "-15%", "Well cooldown", "Up to 50% total reduction"},
    {Perk::GravityRange, UpgradeRarity::RARE, Kind::Gravity, "Event Horizon", "+60 m", "Pull radius", "Up to 540 m"},
    {Perk::GravityTime, UpgradeRarity::EPIC, Kind::Gravity, "Time Dilation", "+1s", "Well duration", "Applies on the next activation"},
    {Perk::MineCycle, UpgradeRarity::COMMON, Kind::Mines, "Quick Release", "-15%", "Mine cooldown", "Up to 50% total reduction"},
    {Perk::MineBlast, UpgradeRarity::RARE, Kind::Mines, "Blast Radius", "+20 m", "Mine blast radius", "Up to 160 m"},
    {Perk::MinePower, UpgradeRarity::EPIC, Kind::Mines, "Shaped Charges", "+25%", "Mine damage", "Up to +100% damage"},
    {Perk::StickyFlames, UpgradeRarity::LEGENDARY, Kind::Flame, "Sticky Flames", "3s", "Burn after leaving fire", "Also sticks to your ship"},
};

inline const PerkCard* perkCard(int upgrade) {
    if (upgrade < int(Perk::Edges)) return nullptr;
    for (const auto& card : perks) if (int(card.perk) == upgrade) return &card;
    return nullptr;
}

// Draft eligibility, previews and purchases all use the same capped change.
inline bool improve(const PerkCard& card, Modifiers& m) {
    if (!rack.enabled || !rack.count || (card.item && !level(*card.item))) return false;
    auto add = [](int& field, int amount, int limit) {
        if (field >= limit) return false;
        field = std::min(limit, field + amount);
        return true;
    };
    auto unlock = [](bool& field) {
        if (field) return false;
        field = true;
        return true;
    };
    switch (card.perk) {
        case Perk::GravityRange: return add(m.gravityRangeBonus,60,180);
        case Perk::MineBlast: return add(m.mineBlastBonus,20,60);
        case Perk::MinePower: return add(m.minePower,25,100);
        case Perk::StickyFlames: return unlock(m.stickyFlames);
        case Perk::HotFuel: return add(m.flamePower,20,100);
        case Perk::WideNozzles: return add(m.flameWidth,8,24);
        case Perk::SlowBurn: return add(m.flameTime,1,3);
        case Perk::MissileRange: return add(m.missileRangeBonus,100,300);
        case Perk::Warheads: return add(m.warheadPercent,25,100);
        case Perk::MissilePods: return add(m.extraMissiles,2,6);
        case Perk::OverdriveTank: return add(m.boostCapacityPercent,10,30);
        case Perk::OverdriveDodge: return add(m.dodgeBonus,10,30);
        case Perk::OverdriveThrust: return add(m.boostGainPercent,25,100);
        case Perk::Edges: m.bladePercent += 20; return true;
        case Perk::GravityCycle: case Perk::MineCycle:
        case Perk::MissileCycle: case Perk::DecoyCycle: case Perk::SniperCycle: case Perk::PhaseCycle: case Perk::Deployment:
        case Perk::ShieldSpeed: case Perk::Recall: case Perk::RepairSpeed:
            return add(m.faster[int(*card.item)], card.perk == Perk::RepairSpeed ? 20 : 15,
                       itemReductionLimit(*card.item,m));
        case Perk::GravityTime: case Perk::DecoyTime: case Perk::BladeTime: case Perk::ShieldTime: return add(m.seconds[int(*card.item)],1,3);
        case Perk::DecoyRange: return add(m.decoyRangeBonus,100,300);
        case Perk::ScrapTime: return add(m.seconds[int(Kind::Scrap)],2,6);
        case Perk::ExtraBlade: return add(m.extraBlades,1,3);
        case Perk::Orbit: return add(m.orbit,12,36);
        case Perk::Bloodthirsty: return unlock(m.bloodthirsty);
        case Perk::Repairs: m.repairBonus += 2; return true;
        case Perk::ExtraDrone: return add(m.extraDrones,1,2);
        case Perk::Conversion: return unlock(m.conversion);
        case Perk::Reconstruction: return unlock(m.reconstruction);
        case Perk::Ram: m.ramPercent += 25; return true;
        case Perk::Thrusters: return add(m.scrapSpeedPercent,25,100);
        case Perk::PickupDrone: return unlock(m.pickupDrone);
        case Perk::Winch: return add(m.reach,12,48);
        case Perk::Recharge: {
            bool rechargeable = false;
            forEachComponent([&](const Component& c) {
                if (cooldown(c.type,m) > 0 && reduction(c.type,m) < maxReduction) rechargeable = true;
            });
            return rechargeable && add(m.allCooldown,10,maxReduction);
        }
        case Perk::Operation: {
            bool timed = false;
            forEachComponent([&](const Component& c) { timed |= timedActive(c.type); });
            return timed && add(m.durationPercent,15,60);
        }
        case Perk::PhaseWindow: return add(m.phaseTimeMs,150,450);
        case Perk::PhaseFire: return add(m.phaseFirePercent,10,100);
        case Perk::SniperCharge: return add(m.sniperDamagePercent,25,100);
        case Perk::SniperPierce: return unlock(m.sniperPierce);
        case Perk::SniperRefund: return unlock(m.sniperKillRefund);
        case Perk::Overclock:
            return (level(Kind::Blades) || level(Kind::Shield) || level(Kind::Siege) ||
                    level(Kind::Relay) || level(Kind::Siphon) || level(Kind::Drive)) && unlock(m.overclock);
    }
    return false;
}

inline bool applyPerk(const PerkCard& card) {
    auto next = rack.mods;
    if (!improve(card,next)) return false;
    // Preserve the fraction already charged, including the passive repair cycle.
    forEachComponent([&](Component& s) {
        const float previous = cooldown(s.type);
        if (previous > 0) s.recharge *= cooldown(s.type,next) / previous;
    });
    rack.mods = next;
    return true;
}
}
