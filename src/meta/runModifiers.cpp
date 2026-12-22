#include "runModifiers.hpp"
#include "factionPassives.hpp"
#include "buildCards.hpp"
#include "equipmentCards.hpp"
#include "flightModel.hpp"
#include "campaignFaction.hpp"
#include "playtestLog.hpp"
#include "bombs.hpp"
#include "effects.hpp"
#include "player.hpp"
#include "globals.hpp"
#include "laserManager.hpp"
#include "game.hpp"
#include <cmath>

extern Game game;

RunModifiers runMods;

bool factionPassives::active(ShipAllegiance faction) {
    return enemiesOn && !asteroidsMode && !wingLeaderChallenge && !runMods.campaignHull
        && player.ship.allegiance == faction;
}

static constexpr float kLaserDrCap = 0.50f;
static constexpr float kMeleeDrCap = 0.50f;
static constexpr float kReflectCap = 0.75f;
static constexpr float kCooldownFloor = 0.45f;
static constexpr float kLaserDamageFloor = 0.25f;

void InitRunModifiers() {
    runMods = {};
}

static bool ArcadeKestrel() {
    return player.ship.type == campaign::kestrel.id && !runMods.campaignHull;
}

static void RestoreBoost(float amount) {
    auto& ship = player.ship;
    const float capacity = GetEffectiveBoostCapacity();
    if (IsBoostDisabled() || ship.boostTimer >= capacity) return;
    ship.boostTimer = std::min(capacity, ship.boostTimer + amount);
    // A normal stall recovery would overwrite the newly earned reserve.
    ship.boostStaller = false;
    ship.boostResetTimer = 0;
}

void RecordPlayerTailshot(bool lethal) {
    if (player.life <= 0) return;
    if (factionPassives::active(ShipAllegiance::REBELLION)) RestoreBoost(25.f);
    if (!lethal || !ArcadeKestrel()) return;
    runMods.kestrelGuardTime = 2.f;
    runMods.kestrelGuardPendingRelease = player.isBoosting;
}

static constexpr float cleanFlightSeconds = 8.f;

float RelayWeaponMultiplier() {
    return runMods.relayCleanTime >= cleanFlightSeconds - .0001f &&
        factionPassives::active(ShipAllegiance::REBELLION) ? 1.15f : 1.f;
}

void UpdateShipPassives(float dt) {
    if (!runMods.playingDead.ready()) runMods.playingDead.age += dt;
    if (factionPassives::active(ShipAllegiance::REBELLION))
        runMods.relayCleanTime = std::min(cleanFlightSeconds,runMods.relayCleanTime + dt);
    if (runMods.kestrelGuardTime <= 0) return;
    // Only the boost in progress at the kill can delay the countdown.
    if (runMods.kestrelGuardPendingRelease && player.isBoosting) return;
    runMods.kestrelGuardPendingRelease = false;
    runMods.kestrelGuardTime -= dt;
    if (runMods.kestrelGuardTime < .0001f) runMods.kestrelGuardTime = 0;
}

bool riftBuild::eligible(const Card& card) {
    if (!riftGear::rack.enabled || runMods.*card.owned) return false;
    if (card.item && !riftGear::level(*card.item)) return false;
    switch (card.draft.upgradeId) {
        case UPGRADE_ADRENALINE: return !IsBoostDisabled() && player.ship.maxBoost > 0;
        case UPGRADE_RELENTLESS: return player.ship.hasLasers;
        case UPGRADE_SALVAGED_PAYLOAD: return !riftGear::fused(riftGear::Fusion::TrojanBeacon);
        default: return true;
    }
}

void UpdateMomentum(float dt) {
    if (!runMods.momentumStacks) return;
    runMods.momentumTime -= dt;
    if (runMods.momentumTime <= .0001f) {
        runMods.momentumTime = 0;
        runMods.momentumStacks = 0;
    }
}

void RecordPlayerRam() {
    if (!runMods.momentum) return;
    runMods.momentumStacks = std::min(5, runMods.momentumStacks + 1);
    runMods.momentumTime = 5.f;
}

// Called once per credited enemy ship, after its death has been resolved.
void RecordBuildKill(rift::Kill method) {
    if (method == rift::Kill::None || player.life <= 0) return;
    if (runMods.relentless)
        runMods.relentlessStacks = std::min(10, runMods.relentlessStacks + 1);
    if (runMods.adrenaline) RestoreBoost(15.f);
    if (method == rift::Kill::Blades && runMods.vampiricBlades && player.life < player.maxHealth) {
        const float healed = std::min(2.f, player.maxHealth - player.life);
        player.life += healed;
        riftGear::rack.stats[int(riftGear::Kind::Blades)].restored += healed;
        SpawnHealingText(player.position, healed);
        LogPlaytestEvent("healing", "equipment", "Vampiric Blades", healed, 2);
    }
}

int MomentumBonusPercent() { return 15 * runMods.momentumStacks; }
int RelentlessBonusPercent() { return 5 * runMods.relentlessStacks; }
bool RedlineActive() { return runMods.redline && player.life > 0 && 10.f * player.life < 3.f * player.maxHealth; }
static float RedlineMultiplier() { return RedlineActive() ? 1.35f : 1.f; }

float GrantPickupShield(float amount) {
    if (amount <= 0.0f) return 0.0f;
    const float before = runMods.pickupShield;
    runMods.pickupShield = fminf(10.0f, before + amount);
    runMods.pickupShieldTime = 2.0f;
    return runMods.pickupShield - before;
}

float GrantOverhealShield(float excess, bool fromDrone) {
    const bool convert = fromDrone ? riftGear::rack.mods.conversion : runMods.fieldSurgeon;
    return convert ? GrantPickupShield(excess * 0.5f) : 0.0f;
}

void UpdateOverhealShield(float deltaTime) {
    if (runMods.pickupShieldTime <= 0.0f) return;
    runMods.pickupShieldTime -= deltaTime;
    if (runMods.pickupShieldTime <= 0.0f) runMods.pickupShield = 0.0f;
}

float AbsorbShieldDamage(float damage) {
    const float absorbed = fminf(damage, runMods.pickupShield);
    runMods.pickupShield -= absorbed;
    return damage - absorbed;
}

void RecalculatePlayerMaxHealth(bool healIncrease) {
    float oldMax = player.maxHealth;
    player.maxHealth = GetEffectiveMaxHealth();
    if (healIncrease && player.maxHealth > oldMax) {
        player.life += player.maxHealth - oldMax;
    }
    player.life = fminf(player.life, player.maxHealth);
}

float RunMaxHealth(const RunModifiers& mods) {
    const float hull = mods.campaignHull ? float(mods.campaignHull) : 100.f;
    return (hull + mods.maxHealthFlat) * mods.maxHealthMult;
}

float GetEffectiveMaxHealth() { return RunMaxHealth(runMods); }

float GetEffectiveLaserDamageMult() {
    return fmaxf(kLaserDamageFloor, runMods.laserDamageMult * runMods.laserDamagePenaltyMult);
}

float GetEffectiveLaserRange() {
    return player.ship.laserRange * runMods.laserRangeMult;
}

int GetEffectiveDamage() {
    int damage = (int)(player.damage * GetEffectiveLaserDamageMult() + 0.5f);
    return int(std::round(damage * RedlineMultiplier() * RelayWeaponMultiplier()));
}

float GetEffectiveShotCooldown() {
    return fmaxf(player.shotCooldown * runMods.cooldownMult, player.shotCooldown * kCooldownFloor);
}

float GetPrimaryFireRateScale(bool braking) {
    return flight::fireRateScale(braking,runMods.brakeBarrage) * (1.f + .01f * RelentlessBonusPercent()) *
           (riftGear::active(riftGear::Kind::Drive) ? 1.5f : 1.f);
}

float GetEffectiveEquipmentDamage(float damage) {
    return damage * RedlineMultiplier() * RelayWeaponMultiplier();
}

float GetEffectiveBladeDamage(float damage) {
    return GetEffectiveOutgoingMeleeDamage(damage) * RelayWeaponMultiplier();
}

float GetEffectiveSpeed() {
    return player.speed * runMods.speedMult * runMods.speedPenaltyMult;
}

float GetEffectiveAllDamageTaken(float damage) {
    return damage * runMods.allDamageTakenMult;
}

float GetEffectiveBlastDamageTaken(float damage) {
    return GetEffectiveAllDamageTaken(damage * runMods.blastTakenMult);
}

float GetEffectiveOutgoingBlastDamage(float damage) {
    return damage * runMods.blastDamageMult * RedlineMultiplier()
        * factionPassives::explosiveMultiplier() * RelayWeaponMultiplier();
}

float GetEffectiveLaserDamageTaken(float damage) {
    const float reduction = fminf(runMods.laserDamageReduction, kLaserDrCap);
    const float mitigated = GetEffectiveAllDamageTaken(damage * (1.0f - reduction));
    if (ArcadeKestrel() && (player.isBoosting || runMods.kestrelGuardTime > 0))
        return mitigated * .50f;
    return mitigated;
}

float GetEffectiveMeleeDamageTaken(float damage) {
    float reduction = fminf(runMods.meleeDamageReduction, kMeleeDrCap);
    return GetEffectiveAllDamageTaken(damage * (1.0f - reduction) * runMods.meleeDamageTakenMult);
}

float GetEffectiveOutgoingMeleeDamage(float baseDamage) {
    return baseDamage * runMods.meleeDamageMult * runMods.collisionDamageMult
        * (1.f + .01f * MomentumBonusPercent()) * RedlineMultiplier();
}

float GetEffectiveReflectChance() {
    return fminf(runMods.reflectChance, kReflectCap);
}

float RunPickupScale(const RunModifiers& mods) {
    return mods.pickupRadiusMult;
}

float GetEffectivePickupRadius(float baseRadius) {
    return baseRadius * COMBAT_SIZE_SCALE * RunPickupScale(runMods);
}

int GetBonusScrap(float baseAmount) {
    const float swarm = riftGear::active(riftGear::Kind::Swarm) ? 1.25f : 1.f;
    return (int)(baseAmount * runMods.scrapMult * swarm + 0.5f);
}

float GetEffectiveHealthPickupAmount(float baseAmount) {
    return baseAmount * runMods.healthPickupMult;
}

float GetEffectiveBoostCapacity() {
    const float bonus = riftGear::level(riftGear::Kind::Overdrive) ? .01f * riftGear::overdriveCapacity() : 0.f;
    return player.ship.maxBoost * (1.f + bonus);
}

float GetEffectiveBoostStallDuration() {
    return fmaxf(0.5f, flight::boostStallSeconds - runMods.boostStallReduction);
}

bool IsBoostDisabled() {
    return runMods.boostDisabled;
}

void UpdatePassiveLaser(float deltaTime) {
    if (runMods.passiveLaserInterval <= 0.0f) return;
    if (game.cardDraftOpen || game.pauseMenuOpen || game.gameOver) return;

    runMods.passiveLaserTimer += deltaTime;
    if (runMods.passiveLaserTimer < runMods.passiveLaserInterval) return;

    runMods.passiveLaserTimer = 0.0f;
    float randomDir = (float)GetRandomValue(0, 359);
    int passiveDamage = (int)(GetEffectiveDamage() * 0.55f + 0.5f);
    if (passiveDamage < 1) passiveDamage = 1;

    FireVolley(player.pose(),flight::forward(randomDir),player.shotSpeed,player.ship.laserSize,
               passiveDamage,GetEffectiveLaserRange());
}

static void UpdateUpgradeModifiers(RunModifiers& mods, int upgradeId) {
    if (const auto* card = riftBuild::find(upgradeId)) {
        mods.*card->owned = true;
        return;
    }
    switch (upgradeId) {
        // --- Commons ---
        case 1: // Focused Optics
            mods.laserDamageMult += 0.10f;
            break;
        case 2: // Kinetic Ram
            mods.meleeDamageMult += 0.10f;
            break;
        case 3: // Hull Padding
            mods.meleeDamageReduction = fminf(mods.meleeDamageReduction + 0.10f, kMeleeDrCap);
            break;
        case 4: // Deflector Coating
            mods.laserDamageReduction = fminf(mods.laserDamageReduction + 0.10f, kLaserDrCap);
            break;
        case 5: // Quick Trigger
            mods.cooldownMult *= 0.95f;
            break;
        case 6: // Thruster Wash
            mods.speedMult += 0.10f;
            break;
        case 7: // Scrap Sifter
            mods.scrapMult += 0.10f;
            break;
        case 8: // Magnetic Rig
            mods.pickupRadiusMult += 0.50f;
            break;
        case 9: // Reinforced Frame
            mods.maxHealthMult += 0.10f;
            break;
        case 10: // Tailshot Gyro
            mods.tailshotMult += 0.5f;
            break;
        case 11: // Extended Boost Tanks
            mods.maxBoostBonus += (player.ship.maxBoost - mods.maxBoostBonus) * 0.10f;
            break;
        case 12: // Medkit Tuning
            mods.healthPickupMult += 0.50f;
            break;

        // --- Rares ---
        case 13: // Mirror Plating
            mods.reflectChance += 0.10f;
            break;
        case 14: // Erratic Turret
            if (mods.passiveLaserInterval <= 0 || mods.passiveLaserInterval > 4.0f) mods.passiveLaserInterval = 4.0f;
            break;
        case 15: // Rapid Cycle
            mods.cooldownMult *= 0.90f;
            break;
        case 16: // Field Surgeon
            mods.healthPickupMult += 1.00f;
            mods.fieldSurgeon = true;
            break;
        case 17: // Reinforced Ram
            mods.meleeDamageMult += 0.20f;
            break;
        case 18: // Rear Gunner
            mods.rearGunner = true;
            break;
        case 19: // Salvage Tuning
            mods.scrapMult += 0.25f;
            break;
        case 20: // Boost Recovery
            mods.boostStallReduction += 0.625f;
            break;

        case UPGRADE_RANGE_OPTICS:
            mods.laserRangeMult += 0.10f;
            break;
        case UPGRADE_RANGE_LENS:
            mods.laserRangeMult += 0.20f;
            break;
        case UPGRADE_RANGE_ARRAY:
            mods.laserRangeMult += 0.35f;
            break;
        case UPGRADE_RANGE_HORIZON:
            mods.laserRangeMult += 0.75f;
            mods.laserDamagePenaltyMult *= 0.90f;
            break;

        case UPGRADE_BLAST_LINING:
            mods.blastTakenMult *= 0.90f;
            mods.blastDamageMult += 0.10f;
            break;
        case UPGRADE_BLAST_SHIELDING:
            mods.blastTakenMult *= 0.80f;
            mods.blastDamageMult += 0.20f;
            break;
        case UPGRADE_COMPOSITE_PLATING:
            mods.allDamageTakenMult *= 0.96f;
            break;
        case UPGRADE_ADAPTIVE_ARMOUR:
            mods.allDamageTakenMult *= 0.93f;
            break;
        case UPGRADE_SIEGE_PAYLOAD:
            mods.blastDamageMult += 1.00f;
            mods.blastTakenMult *= 0.50f;
            mods.speedPenaltyMult *= 0.85f;
            break;

        case UPGRADE_BRAKE_BARRAGE:
            mods.brakeBarrage = true;
            break;

        // --- Epics ---
        case 21: // Reflect Matrix
            mods.reflectChance += 0.20f;
            break;
        case 22: // Overdrive Package
            mods.boostRegenMult += 0.25f;
            mods.boostStallReduction += 1.0f;
            break;
        case 23: // Scrap Hoarder
            mods.scrapMult += 0.40f;
            break;
        case 24: // Bulkhead Upgrade
            mods.maxHealthFlat += 20.0f;
            break;
        case 25: // Ramming Speed
            mods.collisionDamageMult += 0.30f;
            mods.speedMult += 0.10f;
            break;
        case 26: // Siege Lasers
            mods.laserDamageMult += 0.30f;
            mods.cooldownMult *= 0.90f;
            break;

        // --- Legendaries ---
        case 27: // Juggernaut Protocol
            mods.collisionDamageMult += 1.00f;
            mods.laserDamagePenaltyMult *= 0.50f;
            break;
        case 28: // Scrap Magnate
            mods.scrapMult += 2.00f;
            mods.pickupRadiusMult += 1.00f;
            break;
        case 29: // Fortress Hull
            mods.maxHealthMult += 0.50f;
            mods.boostDisabled = true;
            break;
        case 30: // Mirror Fortress
            mods.reflectChance += 0.50f;
            mods.meleeDamageTakenMult += 0.30f;
            break;
        case 31: // Storm Turret
            if (mods.passiveLaserInterval <= 0 || mods.passiveLaserInterval > 0.75f) mods.passiveLaserInterval = 0.75f;
            break;

        default:
            break;
    }

}

RunModifiers PreviewRunUpgrade(int upgradeId) {
    RunModifiers preview = runMods;
    UpdateUpgradeModifiers(preview, upgradeId);
    return preview;
}

void RecordRunUpgrade(int upgradeId, UpgradeRarity rarity) {
    if (runMods.acquiredCount < MAX_ACQUIRED_UPGRADES)
        runMods.acquired[runMods.acquiredCount++] = { upgradeId, rarity };
    if (upgradeId != 0) ++runMods.upgradeCount;
}

bool ApplyRunUpgrade(int upgradeId, UpgradeRarity rarity) {
    if (upgradeId == 29 && (riftGear::level(riftGear::Kind::Overdrive) || riftGear::level(riftGear::Kind::Flame))) return false;
    const float oldCapacity = GetEffectiveBoostCapacity();
    if (const auto* card = riftBuild::find(upgradeId); card && !riftBuild::eligible(*card)) return false;
    if (riftGear::bombUpgrade(upgradeId) && !riftGear::canUpgradeBombs(upgradeId)) return false;
    if (const auto* perk = riftGear::perkCard(upgradeId)) {
        if (!riftGear::applyPerk(*perk)) return false;
    }
    if (riftGear::isGear(upgradeId)) {
        const auto type = riftGear::kind(upgradeId);
        if (riftGear::needsBoost(type) && IsBoostDisabled()) return false;
        const int levels = 1 + int(rarity);
        const int ammo = type == riftGear::Kind::Bomb
            ? riftGear::bombCapacityGain(levels) : 0;
        if (!riftGear::equip(type, levels)) return false;
        if (ammo) AddBombCapacity(ammo);
    }
    RecordRunUpgrade(upgradeId, rarity);

    const float previousBoostBonus = runMods.maxBoostBonus;
    UpdateUpgradeModifiers(runMods, upgradeId);
    switch (upgradeId) {
        case 0: { // Full Repair
            const float before = player.life;
            player.life = GetEffectiveMaxHealth();
            SpawnHealingText(player.position, player.life - before);
            LogPlaytestEvent("repair", "full_repair", "Full Repair", player.life - before);
            break;
        }

        case 29:
            player.isBoosting = false;
            [[fallthrough]];
        case 9: case 24:
            RecalculatePlayerMaxHealth(true);
            break;
        case 11:
            player.ship.maxBoost += runMods.maxBoostBonus - previousBoostBonus;
            player.ship.boostTimer = fminf(player.ship.boostTimer, GetEffectiveBoostCapacity());
            break;
        case riftGear::overdriveId:
        case int(riftGear::Perk::OverdriveTank):
            if (!player.ship.boostStaller)
                player.ship.boostTimer += GetEffectiveBoostCapacity() - oldCapacity;
            break;
        case UPGRADE_BOMB_RACK: AddBombCapacity(1); break;
        case UPGRADE_BOMB_BAY: AddBombCapacity(2); break;
    }
    return true;
}
