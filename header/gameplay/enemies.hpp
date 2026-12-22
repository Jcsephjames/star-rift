#pragma once
#ifndef ENEMIES_HPP
#define ENEMIES_HPP

#include <raylib.h>
#include <algorithm>
#include <array>
#include "ship.hpp"
#include "riftWaves.hpp"
#include "waveEvents.hpp"
#include "fighterAI.hpp"
#include "arcadeMotion.hpp"
#include "contact.hpp"
#include "combatScore.hpp"
#include "bombModel.hpp"
#include "playfield.hpp"
#include "textures.hpp"

#define MAX_ENEMIES 24

constexpr int RAIDER_HUNT_WAVES = 5;
inline constexpr const char* RAIDER_CAPTAIN_NAME = "Captain Vex";

struct RiftCaptain {
    const char *name, *callsign;
    const Texture2D* portrait;
    Color accent;
};
inline constexpr RiftCaptain captainKrail{"Lt. Elias Krail", "KRAIL", &wingKrailPortrait, {255,148,82,255}};
inline constexpr RiftCaptain captainHarker{"Lt. Gus Harker", "HARKER", &wingHarkerPortrait, {255,148,82,255}};
inline constexpr RiftCaptain ianBell{"Ian Bell", "BELL", &wingIanPortrait, {104,224,218,255}};
inline constexpr RiftCaptain nellSayer{"Nell Sayer", "SAYER", &wingNellPortrait, {104,224,218,255}};
inline constexpr RiftCaptain captainMox{"Mox", "MOX", &wingMoxPortrait, {255,169,88,255}};
inline constexpr RiftCaptain captainDace{"Ren Dace", "DACE", &wingDacePortrait, {255,169,88,255}};
inline constexpr RiftCaptain captainRusk{"Captain Sable Rusk", "RUSK", &captainRuskPortrait, {255,148,82,255}};
inline constexpr RiftCaptain captainWard{"Captain Iona Ward", "WARD", &captainWardPortrait, {104,224,218,255}};
inline constexpr RiftCaptain captainVex{RAIDER_CAPTAIN_NAME, "VEX", &captainVexPortrait, {255,169,88,255}};
inline constexpr RiftCaptain captainHolt{"Admiral Edda Holt", "HOLT", &admiralHoltPortrait, {255,148,82,255}};
inline constexpr RiftCaptain captainKeel{"Admiral Sol Keel", "KEEL", &admiralKeelPortrait, {104,224,218,255}};
inline constexpr RiftCaptain captainAsh{"Admiral Juno Ash", "ASH", &admiralAshPortrait, {255,169,88,255}};

inline constexpr float STATION_VOLLEY_OFFSETS[] = {-24.f,-12.f,0.f,12.f,24.f};

struct FlashpointBurn {
    static constexpr double duration = 2., interval = .5;
    int stacks = 0;
    // The fourth tick coincides with expiry, including at high frame rates.
    double remaining = 0, untilTick = interval;

    void ignite() {
        stacks = std::min(2, stacks + 1);
        remaining = duration; // Refresh the burn without postponing its next tick.
    }
};

struct Enemy : rift::Pilot {
    unsigned spawnId = 0;
    bool active;
    Ship ship;
    EnemyTier tier;
    float healthDrop;
    Vector2 position;
    float health;
    float maxHealth;
    float radius;
    bool enteringScreen;
    float formationTime = 0;
    float asteroidDodgeHeading = 0, asteroidDodgeTime = 0;
    bool openingShotReady = false, openingShotCharging = false;
    bool squadronWingman = false; // Keeps the smaller drops after formation break.
    int aceSlot = -1; // Only the three members of the current Ace Patrol coordinate.
    bool cargo = false;
    enum Decoy { NoDecoy, Beacon, Wreck } trackingDecoy = NoDecoy;
    flight::Roll wingSlide;
    arcade3d::Attitude attitude;
    float reversalRun = 0, reversalCooldown = 0;
    bool reversalReturning = false;
    float nextBladeHit = 0;
    float flameCooldown = 0;
    float stickyBurn = 0;
    FlashpointBurn flashpoint;
    bool touchingPlayer = false;
    arcade::ClosePass closePass;
    arcade::Pursuit pursuit;
    FleetContacts contacts{};
    bomb::Bay bombs{0}; // Only a spawn with an explicit loadout can lay charges.

    // Commit the aim during the AI step. Spawn at the final position after
    // movement, screen wrapping and contact separation.
    std::array<float,std::size(STATION_VOLLEY_OFFSETS)> volleys{};
    int volleyCount = 0;
    bool furnaceOpeningFires = false;
    bool wraps() const { return !cargo && !enteringScreen && tier!=EnemyTier::DEATH_STAR; }
    int baseScrap() const;
    bool fixedArt() const { return ship.type==flight::art::furnaceId && UsesFleetEffects(); }
    bool exposed() const { return fixedArt() && (telegraphTimer>0 || volleyCount) && furnaceExposed.id; }
    float spriteHeading() const { return fixedArt() ? 0.f : direction; }
    flight::hull::Pose pose() const;
};

extern Enemy enemies[MAX_ENEMIES];
void TryPlayingDead(Vector2 pickup);
std::optional<rift::Target> DecoyTarget(const Enemy& enemy);
void DamageEnemyWithEquipment(Enemy& enemy, float damage, const char* source);
void DestroyEnemyFromAsteroid(Enemy& enemy);

struct RiftEncounterStatus {
    const char* opponent;
    float announcementTime;
    bool bossIncoming;
    float arrivalProgress;
    const Enemy* boss;
    const RiftCaptain* captain;
    float warningElapsed;
};

ShipAllegiance InitEnemies();
void StartNextRiftCycle();
ShipAllegiance InitRaiderEnemies();
int IncomingRaiderCount(); // Includes the captain when his guard is inbound.
bool RaiderCaptainDefeated();
void RamRaiderEnemy(Enemy& enemy, float damage);
const char* GetRiftBossName(int wave);
class Laser;
void HitEnemyWithLaser(Enemy& enemy,const Laser& laser,float t,float damageScale = 1.f);
void UpdateFlashpoint(float dt);
void EnemyUpdateLoop(float deltaTime);
std::optional<HullContact> FindPlayerEnemyOverlap();
void EnemyDrawAll(flight::View view);
void DrawMuzzleTelegraph(Vector2 muzzle, Vector2 forward, float remaining);
void DrawSpawnPortal(float edgeX, float centerY, bool fromLeft, float progress, float pulse);
int CountActiveEnemies();
int GetEnemyWave();
ShipAllegiance GetRiftRival();
float GetWaveTimeRemaining();
float GetWaveProgress();
bool IsBossEncounter();
RiftEncounterStatus GetRiftEncounterStatus();
bool IsAsteroidFieldWave();
float GetRiftEnemyDamageMultiplier();

#endif
