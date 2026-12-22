#pragma once
#ifndef RUN_MODIFIERS_HPP
#define RUN_MODIFIERS_HPP

#include "cardDraft.hpp"
#include "riftCombat.hpp"

#define MAX_ACQUIRED_UPGRADES 32

struct AcquiredUpgrade {
    int upgradeId;
    UpgradeRarity rarity;
};

struct PlayingDead {
    static constexpr float range = 300.f;
    static constexpr double duration = 2., cooldown = 8.;
    Vector2 position{};
    float heading = 0;
    // A single clock carries any fraction of the last active frame into recharge.
    double age = duration + cooldown;
    bool active() const { return age + 1e-6 < duration; }
    bool ready() const { return age + 1e-6 >= duration + cooldown; }
};

struct RunModifiers {
    int campaignHull = 0; // Campaign equipment replaces Arcade's permanent bonuses.
    float laserDamageMult = 1.0f;
    float laserRangeMult = 1.0f;
    float laserDamagePenaltyMult = 1.0f;
    float meleeDamageMult = 1.0f;
    float collisionDamageMult = 1.0f;
    float laserDamageReduction = 0.0f;
    float kestrelGuardTime = 0.f;
    bool kestrelGuardPendingRelease = false;
    PlayingDead playingDead;
    float relayCleanTime = 0.f;
    float meleeDamageReduction = 0.0f;
    float meleeDamageTakenMult = 1.0f;
    float reflectChance = 0.0f;
    float cooldownMult = 1.0f;
    bool brakeBarrage = false;
    float speedMult = 1.0f;
    float speedPenaltyMult = 1.0f;
    float allDamageTakenMult = 1.0f;
    float blastTakenMult = 1.0f;
    float blastDamageMult = 1.0f;
    float tailshotMult = rift::tailshotMultiplier;
    float scrapMult = 1.0f;
    float healthPickupMult = 1.0f;
    bool fieldSurgeon = false;
    bool rearGunner = false;
    float pickupShield = 0.0f;
    float pickupShieldTime = 0.0f;
    float pickupRadiusMult = 1.0f;
    float maxHealthMult = 1.0f;
    float maxHealthFlat = 0.0f;
    float maxBoostBonus = 0.0f;
    float boostRegenMult = 1.0f;
    float boostStallReduction = 0.0f;
    float passiveLaserInterval = 0.0f;
    float passiveLaserTimer = 0.0f;
    bool boostDisabled = false;
    bool momentum = false, vampiricBlades = false;
    bool chainReaction = false, salvagedPayload = false;
    bool redline = false, adrenaline = false, relentless = false;
    int momentumStacks = 0, relentlessStacks = 0;
    float momentumTime = 0.f;
    int upgradeCount = 0;
    AcquiredUpgrade acquired[MAX_ACQUIRED_UPGRADES];
    int acquiredCount = 0;
};

extern RunModifiers runMods;

void InitRunModifiers();
void RecordPlayerTailshot(bool lethal);
void UpdateShipPassives(float dt);
float RelayWeaponMultiplier();
float GetEffectiveBladeDamage(float damage);
void UpdateMomentum(float dt);
void RecordPlayerRam();
void RecordBuildKill(rift::Kill method);
int MomentumBonusPercent();
int RelentlessBonusPercent();
bool RedlineActive();
float GrantPickupShield(float amount);
float GrantOverhealShield(float excess, bool fromDrone = false);
void UpdateOverhealShield(float deltaTime);
float AbsorbShieldDamage(float damage);
RunModifiers PreviewRunUpgrade(int upgradeId);
bool ApplyRunUpgrade(int upgradeId, UpgradeRarity rarity);
void RecordRunUpgrade(int upgradeId, UpgradeRarity rarity);
float GetEffectiveEquipmentDamage(float damage);
void RecalculatePlayerMaxHealth(bool healIncrease = true);
float GetEffectiveMaxHealth();
float RunMaxHealth(const RunModifiers& mods);
float RunPickupScale(const RunModifiers& mods);
int GetEffectiveDamage();
float GetEffectiveLaserRange();
float GetEffectiveLaserDamageMult();
float GetEffectiveShotCooldown();
float GetPrimaryFireRateScale(bool braking);
float GetEffectiveSpeed();
float GetEffectiveAllDamageTaken(float damage);
float GetEffectiveBlastDamageTaken(float damage);
float GetEffectiveOutgoingBlastDamage(float damage);
float GetEffectiveLaserDamageTaken(float damage);
float GetEffectiveMeleeDamageTaken(float damage);
float GetEffectiveOutgoingMeleeDamage(float baseDamage);
float GetEffectiveReflectChance();
float GetEffectivePickupRadius(float baseRadius);
int GetBonusScrap(float baseAmount);
float GetEffectiveHealthPickupAmount(float baseAmount);
float GetEffectiveBoostStallDuration();
float GetEffectiveBoostCapacity();
bool IsBoostDisabled();
void UpdatePassiveLaser(float deltaTime);

#endif
