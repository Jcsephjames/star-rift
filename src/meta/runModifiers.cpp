#include "runModifiers.hpp"
#include "playtestLog.hpp"
#include "bombs.hpp"
#include "effects.hpp"
#include "player.hpp"
#include "metaProgression.hpp"
#include "globals.hpp"
#include "laserManager.hpp"
#include "game.hpp"
#include <cmath>

extern Game game;

RunModifiers runMods;

static constexpr float kLaserDrCap = 0.50f;
static constexpr float kMeleeDrCap = 0.50f;
static constexpr float kReflectCap = 0.75f;
static constexpr float kCooldownFloor = 0.45f;
static constexpr float kLaserDamageFloor = 0.25f;
static constexpr float kBoostStallBase = 2.5f;

void InitRunModifiers() {
    runMods = {};
}

float GrantOverhealShield(float excess) {
    if (!runMods.fieldSurgeon || excess <= 0.0f) return 0.0f;
    const float before = runMods.pickupShield;
    runMods.pickupShield = fminf(10.0f, before + excess * 0.5f);
    runMods.pickupShieldTime = 2.0f;
    return runMods.pickupShield - before;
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

float GetEffectiveMaxHealth() {
    float base = (100.0f + runMods.maxHealthFlat) * runMods.maxHealthMult;
    if (IsMetaOwned(META_STARTING_HULL)) {
        base += 5.0f;
    }
    return base;
}

float GetEffectiveLaserDamageMult() {
    return fmaxf(kLaserDamageFloor, runMods.laserDamageMult * runMods.laserDamagePenaltyMult);
}

float GetEffectiveLaserRange() {
    return player.ship.laserRange * runMods.laserRangeMult;
}

int GetEffectiveDamage() {
    int damage = (int)(player.damage * GetEffectiveLaserDamageMult() + 0.5f);
    if (IsMetaOwned(META_OVERCHARGED_CELLS)) {
        damage += 1;
    }
    return damage;
}

float GetEffectiveShotCooldown() {
    return fmaxf(player.shotCooldown * runMods.cooldownMult, player.shotCooldown * kCooldownFloor);
}

float GetPrimaryFireRateScale(bool braking) {
    return braking ? (runMods.brakeBarrage ? 0.75f : 0.50f) : 1.0f;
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
    return damage * runMods.blastDamageMult;
}

float GetEffectiveLaserDamageTaken(float damage) {
    float reduction = fminf(runMods.laserDamageReduction, kLaserDrCap);
    return GetEffectiveAllDamageTaken(damage * (1.0f - reduction));
}

float GetEffectiveMeleeDamageTaken(float damage) {
    float reduction = fminf(runMods.meleeDamageReduction, kMeleeDrCap);
    return GetEffectiveAllDamageTaken(damage * (1.0f - reduction) * runMods.meleeDamageTakenMult);
}

float GetEffectiveOutgoingMeleeDamage(float baseDamage) {
    return baseDamage * runMods.meleeDamageMult * runMods.collisionDamageMult;
}

float GetEffectiveReflectChance() {
    return fminf(runMods.reflectChance, kReflectCap);
}

float GetEffectivePickupRadius(float baseRadius) {
    float mult = runMods.pickupRadiusMult;
    if (IsMetaOwned(META_MAGNETIC_SCOOP)) {
        mult *= 1.30f;
    }
    return baseRadius * mult;
}

int GetBonusScrap(int baseAmount) {
    return (int)(baseAmount * runMods.scrapMult + 0.5f);
}

float GetEffectiveHealthPickupAmount(float baseAmount) {
    return baseAmount * runMods.healthPickupMult;
}

float GetEffectiveBoostStallDuration() {
    return fmaxf(0.5f, kBoostStallBase - runMods.boostStallReduction);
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

    FireSingleLaser(
        player.position,
        randomDir,
        player.shotSpeed,
        player.ship.laserSize,
        player.ship.laserOffsets,
        passiveDamage,
        GetEffectiveLaserRange(),
        false
    );
}

static void ApplyMaxBoostBonus(float amount) {
    runMods.maxBoostBonus += amount;
    player.ship.maxBoost += amount;
    if (player.ship.boostTimer > player.ship.maxBoost) {
        player.ship.boostTimer = player.ship.maxBoost;
    }
}

static void SetPassiveLaserInterval(float interval) {
    if (runMods.passiveLaserInterval <= 0.0f || interval < runMods.passiveLaserInterval) {
        runMods.passiveLaserInterval = interval;
    }
}

void ApplyRunUpgrade(int upgradeId, UpgradeRarity rarity) {
    if (runMods.acquiredCount < MAX_ACQUIRED_UPGRADES) {
        runMods.acquired[runMods.acquiredCount] = { upgradeId, rarity };
        runMods.acquiredCount++;
    }

    switch (upgradeId) {
        case 0: { // Full Repair
            const float before = player.life;
            player.life = GetEffectiveMaxHealth();
            SpawnHealingText(player.position, player.life - before);
            LogPlaytestEvent("repair", "full_repair", "Full Repair", player.life - before);
            break;
        }

        // --- Commons ---
        case 1: // Focused Optics
            runMods.laserDamageMult += 0.10f;
            break;
        case 2: // Kinetic Ram
            runMods.meleeDamageMult += 0.10f;
            break;
        case 3: // Hull Padding
            runMods.meleeDamageReduction = fminf(runMods.meleeDamageReduction + 0.10f, kMeleeDrCap);
            break;
        case 4: // Deflector Coating
            runMods.laserDamageReduction = fminf(runMods.laserDamageReduction + 0.10f, kLaserDrCap);
            break;
        case 5: // Quick Trigger
            runMods.cooldownMult *= 0.95f;
            break;
        case 6: // Thruster Wash
            runMods.speedMult += 0.10f;
            break;
        case 7: // Scrap Sifter
            runMods.scrapMult += 0.10f;
            break;
        case 8: // Magnetic Rig
            runMods.pickupRadiusMult += 0.50f;
            break;
        case 9: // Reinforced Frame
            runMods.maxHealthMult += 0.10f;
            RecalculatePlayerMaxHealth(true);
            break;
        case 10: // Tailshot Gyro
            runMods.tailshotMult += 0.5f;
            break;
        case 11: // Extended Boost Tanks
            ApplyMaxBoostBonus((player.ship.maxBoost - runMods.maxBoostBonus) * 0.10f);
            break;
        case 12: // Medkit Tuning
            runMods.healthPickupMult += 0.50f;
            break;

        // --- Rares ---
        case 13: // Mirror Plating
            runMods.reflectChance += 0.10f;
            break;
        case 14: // Erratic Turret
            SetPassiveLaserInterval(4.0f);
            break;
        case 15: // Rapid Cycle
            runMods.cooldownMult *= 0.90f;
            break;
        case 16: // Field Surgeon
            runMods.healthPickupMult += 1.00f;
            runMods.fieldSurgeon = true;
            break;
        case 17: // Reinforced Ram
            runMods.meleeDamageMult += 0.20f;
            break;
        case 18: // Rear Gunner
            runMods.rearGunner = true;
            break;
        case 19: // Salvage Tuning
            runMods.scrapMult += 0.25f;
            break;
        case 20: // Boost Recovery
            runMods.boostStallReduction += 0.625f;
            break;

        case UPGRADE_RANGE_OPTICS:
            runMods.laserRangeMult += 0.10f;
            break;
        case UPGRADE_RANGE_LENS:
            runMods.laserRangeMult += 0.20f;
            break;
        case UPGRADE_RANGE_ARRAY:
            runMods.laserRangeMult += 0.35f;
            break;
        case UPGRADE_RANGE_HORIZON:
            runMods.laserRangeMult += 0.75f;
            runMods.laserDamagePenaltyMult *= 0.90f;
            break;

        case UPGRADE_BLAST_LINING:
            runMods.blastTakenMult *= 0.90f;
            runMods.blastDamageMult += 0.10f;
            break;
        case UPGRADE_BLAST_SHIELDING:
            runMods.blastTakenMult *= 0.80f;
            runMods.blastDamageMult += 0.20f;
            break;
        case UPGRADE_COMPOSITE_PLATING:
            runMods.allDamageTakenMult *= 0.96f;
            break;
        case UPGRADE_ADAPTIVE_ARMOUR:
            runMods.allDamageTakenMult *= 0.93f;
            break;
        case UPGRADE_SIEGE_PAYLOAD:
            runMods.blastDamageMult += 1.00f;
            runMods.blastTakenMult *= 0.50f;
            runMods.speedPenaltyMult *= 0.85f;
            break;

        case UPGRADE_BOMB_RACK:
            AddBombCapacity(1);
            break;
        case UPGRADE_BOMB_BAY:
            AddBombCapacity(2);
            break;
        case UPGRADE_BRAKE_BARRAGE:
            runMods.brakeBarrage = true;
            break;

        // --- Epics ---
        case 21: // Reflect Matrix
            runMods.reflectChance += 0.20f;
            break;
        case 22: // Overdrive Package
            runMods.boostRegenMult += 0.25f;
            runMods.boostStallReduction += 1.0f;
            break;
        case 23: // Scrap Hoarder
            runMods.scrapMult += 0.40f;
            break;
        case 24: // Bulkhead Upgrade
            runMods.maxHealthFlat += 20.0f;
            RecalculatePlayerMaxHealth(true);
            break;
        case 25: // Ramming Speed
            runMods.collisionDamageMult += 0.30f;
            runMods.speedMult += 0.10f;
            break;
        case 26: // Siege Lasers
            runMods.laserDamageMult += 0.30f;
            runMods.cooldownMult *= 0.90f;
            break;

        // --- Legendaries ---
        case 27: // Juggernaut Protocol
            runMods.collisionDamageMult += 1.00f;
            runMods.laserDamagePenaltyMult *= 0.50f;
            break;
        case 28: // Scrap Magnate
            runMods.scrapMult += 2.00f;
            runMods.pickupRadiusMult += 1.00f;
            break;
        case 29: // Fortress Hull
            runMods.maxHealthMult += 0.50f;
            runMods.boostDisabled = true;
            player.isBoosting = false;
            RecalculatePlayerMaxHealth(true);
            break;
        case 30: // Mirror Fortress
            runMods.reflectChance += 0.50f;
            runMods.meleeDamageTakenMult += 0.30f;
            break;
        case 31: // Storm Turret
            SetPassiveLaserInterval(0.75f);
            break;

        default:
            break;
    }

    if (upgradeId != 0) {
        runMods.upgradeCount++;
    }
}
