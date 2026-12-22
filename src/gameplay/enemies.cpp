#include "riftTraps.hpp"
#include "fusions/trojanBeacon.hpp"
#include "factionPassives.hpp"
#include "playtestLog.hpp"
#include "enemies.hpp"
#include "academy.hpp"
#include "wingMission.hpp"
#include "acePatrol.hpp"
#include "salvageRush.hpp"
#include "riftCombat.hpp"
#include "classicRift.hpp"
#include "riftMelee.hpp"
#include "capturedTech.hpp"
#include "campaignFaction.hpp"
#include "raiderHunt.hpp"
#include "raiderWings.hpp"
#include "vexDrones.hpp"
#include "arcadeText.hpp"
#include "arcadeModels.hpp"
#include "arenaHull.hpp"
#include "textures.hpp"
#include "audio.hpp"
#include <cmath>
#include <string_view>
#include <vector>
#include <raymath.h>
#include "globals.hpp"
#include "bombs.hpp"
#include "player.hpp"
#include "laserManager.hpp"
#include "riftInterceptors.hpp"
#include "effects.hpp"
#include "pickups.hpp"
#include "scrap.hpp"
#include "runModifiers.hpp"
#include "runHistory.hpp"
#include "asteroids.hpp"
#include "engineExhaust.hpp"
#include "difficulty.hpp"
#include "ship.hpp"

Enemy enemies[MAX_ENEMIES] = {};

float factionPassives::armourAgainstAttack(unsigned sourceSpawnId) {
    // Check the attacker at impact. A projectile can outlive its firer and
    // the next ship to use that pool slot must not inherit the attack.
    if (sourceSpawnId && active(ShipAllegiance::EMPIRE)) {
        for (const auto& enemy : enemies) if (enemy.active && enemy.spawnId == sourceSpawnId)
            return closeArmour(Vector2LengthSqr(ContactOffset(enemy.position, player.position, enemy.wraps())));
    }
    return 1.f;
}

struct CommandShip {
    const RiftCaptain* pilot;
    const Ship* hull;
    const char* shipName;
    EnemyPlaystyle tactic;
    float speed, cooldown;
    int damage;
};

// Each 20-wave cycle draws from one opposing fleet.
struct RiftFleet {
    const char* name;
    const Ship *grunt, *rare, *elite, *otherElite, *boss, *flagship;
    const RiftCaptain* captain;
    CommandShip wing, admiral;
};

static constexpr CommandShip dispatch{wingMission::bell.pilot, &ShipTwoShip, wingMission::bell.ship, EnemyPlaystyle::FIRING_RUN, 215, .65f, 7};

static constexpr RiftFleet empire{"FOUNDRY", &TieFighterShip, &TieBomberShip, &DeathFighterShip,
                                  nullptr, &ShlasherShip, &DeathStarShip, &captainRusk,
                                  {wingMission::krail.pilot, &DeathFighterShip, wingMission::krail.ship, EnemyPlaystyle::FIRING_RUN, 180, .85f, 6},
                                  {&captainHolt, &TieBomberShip, "Iron Edict", EnemyPlaystyle::BOSS_GUNNER, 155, .6f, 12}};
static constexpr RiftFleet rebellion{"RELAY", &XWingShip, &YWingShip, &StarWarsFighterOneShip,
                                     &ShipTwoShip, &FalconShip, &LastLightShip, &captainWard,
                                     dispatch,
                                     {&captainKeel, &YWingShip, "Daybreak", EnemyPlaystyle::BOSS_GUNNER, 170, .52f, 11}};
static CommandShip waveFiveAce = dispatch;
static RiftFleet enemyFleet = empire;

static RiftFleet OutcastFleet(const char* aceName) {
    // Keep these refits separate from the playable hulls. The larger Rook
    // uses the station's slow volley timing and collision protection.
    const auto* jackdaw = GetShipForType(campaign::jackdaw.id);
    const auto* rook = GetShipForType(campaign::rook.id);
    static Ship ace, flagship;
    ace = *jackdaw;
    ace.name = aceName;
    ace.shotCooldown = .42f;
    flagship = DeathStarShip;
    flagship.name = "Rook Prime";
    flagship.allegiance = ShipAllegiance::OUTCASTS;
    flagship.texture = rook->texture;
    flagship.type = rook->type;
    const auto* magpie = GetShipForType(campaign::magpie.id);
    return {"OUTCASTS", GetShipForType(campaign::shrike.id), rook, jackdaw, magpie, &ace, &flagship, &captainVex,
            {wingMission::mox.pilot, magpie, wingMission::mox.ship, EnemyPlaystyle::STALKER, 175, .75f, 9},
            {&captainAsh, rook, "Gilt Talon", EnemyPlaystyle::BOSS_GUNNER, 185, .48f, 10}};
}

static RiftFleet RivalFleet(ShipAllegiance pilot, bool alternate) {
    if (!alternate) return pilot == ShipAllegiance::REBELLION ? empire : rebellion;
    if (pilot == ShipAllegiance::OUTCASTS) return empire;
    return OutcastFleet("Jackdaw Ace");
}

static RiftFleet MissionFleet(ShipAllegiance rival) {
    if (rival == ShipAllegiance::EMPIRE) return empire;
    if (rival == ShipAllegiance::REBELLION) return rebellion;
    return OutcastFleet("Jackdaw Ace");
}

static CommandShip PickWingLeader(const RiftFleet& fleet, const RiftCaptain* target = nullptr) {
    if (target ? target == fleet.wing.pilot : !GetRandomValue(0,1)) return fleet.wing;
    switch (fleet.grunt->allegiance) {
    case ShipAllegiance::EMPIRE:
        return {wingMission::harker.pilot, &TieBomberShip, wingMission::harker.ship, EnemyPlaystyle::FIRING_RUN, 165, .85f, 7};
    case ShipAllegiance::OUTCASTS:
        return {wingMission::dace.pilot, GetShipForType(campaign::shrike.id), wingMission::dace.ship, EnemyPlaystyle::FIRING_RUN, 225, .65f, 6};
    default:
        return {wingMission::sayer.pilot, GetShipForType(campaign::lifelineId), wingMission::sayer.ship, EnemyPlaystyle::PURSUE, 205, .52f, 7};
    }
}

const char* GetRiftBossName(int wave) {
    wave = GetRiftCycleWave(wave);
    if (wave == RIFT_WING_WAVE && !campaign::raiderHuntActive()) return waveFiveAce.shipName;
    if (wave == RIFT_ADMIRAL_WAVE) return enemyFleet.admiral.shipName;
    return (wave == RIFT_FINALE_WAVE ? enemyFleet.flagship : enemyFleet.boss)->name.c_str();
}

static bool bossSpawnQueued = false;
static bool captainDefeated = false;
static bool flagshipDefeated = false;
static int lastAnnouncedWave = 0;

bool RaiderCaptainDefeated() { return captainDefeated; }

static const int BOSS_WAVE = RIFT_BOSS_WAVE;
static const int DEATH_STAR_WAVE = RIFT_FINALE_WAVE;
static const float BOSS_SPAWN_WARNING_DURATION = 3.0f;
static const float DEATH_STAR_SPAWN_WARNING_DURATION = 4.5f;

static const float FALCON_HEALTH = 300.0f;
static const float FALCON_DROP = 100.0f;
static const float DEATH_STAR_HEALTH = 2200.0f;
static const float DEATH_STAR_DROP = 150.0f;

static constexpr float STATION_TELEGRAPH_DURATION = 0.85f;
static constexpr float FURNACE_OPEN_DURATION = 2.0f;
static constexpr float ENEMY_ENTRY_OFFSET = 40.0f * COMBAT_SIZE_SCALE;
static constexpr int ENEMY_SPAWN_MARGIN = int(80 * COMBAT_SIZE_SCALE);
static constexpr int INITIAL_SPAWN_MARGIN = int(120 * COMBAT_SIZE_SCALE);
static float GetRiftWaveDuration(int wave, WaveEvent event = WaveEvent::None) {
    if (classicRiftFight) return event == WaveEvent::AsteroidField ? 28.f : 40.f;
    return wave <= 5 ? rift::openingWaveSeconds : wave <= 10 ? 25.0f : 30.0f;
}
static constexpr float NON_RIFT_WAVE_INTERVAL = 40.0f;

static int currentWave = 1;
static int raiderSquadronsSent = 0;
static float nextRaiderLaunch = 0;
static float waveElapsed = 0.0f;
static float waveAnnouncement = 0.0f;
static float currentWaveDuration = GetRiftWaveDuration(1);
static WaveEvent waveEvent = WaveEvent::None;

using rift::NormalizeAngle;
using rift::AngleDifference;

int GetEnemyWave() {
    if (asteroidsMode || !enemiesOn) {
        return 1 + (int)(currentRun.time / NON_RIFT_WAVE_INTERVAL);
    }
    return currentWave;
}

ShipAllegiance GetRiftRival() {
    return enemyFleet.grunt->allegiance;
}

WaveEvent GetWaveEvent() {
    return !asteroidsMode && enemiesOn ? waveEvent : WaveEvent::None;
}

bool IsAsteroidFieldWave() { return GetWaveEvent() == WaveEvent::AsteroidField; }

float GetRiftEnemyDamageMultiplier() {
    if (!game.endlessMode || asteroidsMode || campaign::raiderHuntActive()) return 1.f;
    const int cycles = (currentWave - 1) / RIFT_FINALE_WAVE;
    return std::ldexp(1.f, std::min(cycles, 100));
}

static bool WingLeaderWave() {
    return !classicRiftFight && GetRiftCycleWave(currentWave) == RIFT_WING_WAVE && !campaign::raiderHuntActive();
}

static const RiftCaptain* FormationLeader() {
    if (GetRiftCycleWave(currentWave) == RIFT_ADMIRAL_WAVE) return enemyFleet.admiral.pilot;
    return WingLeaderWave() ? waveFiveAce.pilot : enemyFleet.captain;
}

static void StartWaveEvent(WaveEvent event);

static void BeginWave(int wave) {
    currentWave = wave;
    raiderSquadronsSent = 0;
    nextRaiderLaunch = 0;
    waveElapsed = 0.0f;
    waveAnnouncement = 2.6f;
    // Each wave queues its own entrance once. Raider Hunt has five normal waves before Vex.
    const bool hunt = campaign::raiderHuntActive();
    const int cycleWave = GetRiftCycleWave(wave);
    if (!hunt && !classicRiftFight && cycleWave == RIFT_WING_WAVE) {
        const auto* posted = wingLeaderChallenge ? wingMission::forHull(player.starshipType) : nullptr;
        waveFiveAce = PickWingLeader(enemyFleet, posted && posted->rival == enemyFleet.grunt->allegiance
                                                ? posted->pilot : nullptr);
    }
    bossSpawnQueued = hunt ? wave == RAIDER_HUNT_WAVES + 1
                           : HasRiftCommander(wave) || cycleWave == DEATH_STAR_WAVE;
    const bool eligible = !hunt && !wingLeaderChallenge && enemiesOn && asteroidsOn && !asteroidsMode;
    const auto event = eligible ? waveEvents::roll(wave, GetRandomValue) : WaveEvent::None;
    currentWaveDuration = GetRiftWaveDuration(cycleWave, event);
    LogPlaytestEvent("wave_start", bossSpawnQueued ? "boss" : waveEvents::logName(event),
                     "", currentWaveDuration, cycleWave, 0, GetRiftEnemyDamageMultiplier());
    StartWaveEvent(event);
    PlaySfx(SfxId::WAVE_ANNOUNCE);
    lastAnnouncedWave = wave;
}

static void UpdateWaves(float deltaTime) {
    if (asteroidsMode || !enemiesOn || game.InVictorySequence()) return;
    if (flagshipDefeated) {
        if (player.life > 0 && !game.gameOver) StartNextRiftCycle();
        return;
    }
    if (lastAnnouncedWave == 0) {
        BeginWave(1);
        return;
    }
    waveAnnouncement = fmaxf(0.0f, waveAnnouncement - deltaTime);
    if (campaign::raiderHuntActive() && currentWave > RAIDER_HUNT_WAVES) return;
    waveElapsed = fminf(currentWaveDuration, waveElapsed + deltaTime);
    if (waveElapsed < currentWaveDuration || IsBossEncounter()) return;
    // The challenge ends on the ace's death, regardless of the remaining timer.
    if (wingLeaderChallenge && currentWave != WING_LEADER_CHALLENGE_SQUAD_WAVE) return;
    currentRun.combat.clearWave(currentRun.score);
    BeginWave(wingLeaderChallenge ? RIFT_WING_WAVE : currentWave + 1);
}

struct SpawnChoice {
    const Ship* ship;
    EnemyTier tier;
    float health;
    float healthDrop;
    const CommandShip* refit = nullptr;
};

struct Formation {
    int count; // Includes the leader.
    float entryTime;
    bool patrol = false;
    bool aces = false;
};

struct PendingEnemySpawn {
    bool active;
    bool isBossSpawn;
    bool spawnAtArenaCenter;
    float timer;
    float warningDuration;
    bool spawnLeft;
    float spawnY;
    SpawnChoice choice;
    EnemyPlaystyle playstyle;
    float direction;
    float breakDirection;
    Formation formation{};
};

static PendingEnemySpawn pendingSpawn = { false };

int IncomingRaiderCount() {
    return pendingSpawn.active && campaign::raiderHuntActive() ? pendingSpawn.formation.count : 0;
}

static bool LeadsFormation(EnemyTier tier) {
    return tier == EnemyTier::WING_LEADER || tier == EnemyTier::FALCON || tier == EnemyTier::ADMIRAL;
}

static bool IsBossTier(EnemyTier tier) {
    return LeadsFormation(tier) || tier == EnemyTier::DEATH_STAR;
}

static bool BossIncoming() {
    return bossSpawnQueued || (pendingSpawn.active && pendingSpawn.isBossSpawn);
}

static const Enemy* ActiveBoss() {
    for (const Enemy& enemy : enemies) if (enemy.active && IsBossTier(enemy.tier)) return &enemy;
    return nullptr;
}

bool IsBossEncounter() {
    return BossIncoming() || ActiveBoss();
}

RiftEncounterStatus GetRiftEncounterStatus() {
    const bool opening = pendingSpawn.active && pendingSpawn.isBossSpawn;
    const float arrival = opening ? 1.f - pendingSpawn.timer / pendingSpawn.warningDuration : 0.f;
    const float elapsed = opening ? pendingSpawn.warningDuration - pendingSpawn.timer : 0.f;
    const bool incoming = BossIncoming();
    const Enemy* boss = ActiveBoss();
    const auto* captain = (incoming || boss) && !campaign::raiderHuntActive() && HasRiftCommander(currentWave)
                        ? FormationLeader() : nullptr;
    return {enemyFleet.name, waveAnnouncement, incoming, arrival, boss, captain, elapsed};
}

float GetWaveTimeRemaining() { return fmaxf(0.0f, currentWaveDuration - waveElapsed); }
float GetWaveProgress() { return fminf(1.0f, waveElapsed / currentWaveDuration); }

static SpawnChoice GetBossSpawnChoice() {
    if (classicRiftFight) return {enemyFleet.boss, EnemyTier::FALCON, 50.f, FALCON_DROP};
    if (WingLeaderWave()) return {waveFiveAce.hull, EnemyTier::WING_LEADER,
                                 wingLeaderChallenge ? 360.f : 120.f, 35.f, &waveFiveAce};
    if (GetRiftCycleWave(currentWave) == RIFT_ADMIRAL_WAVE)
        return {enemyFleet.admiral.hull, EnemyTier::ADMIRAL, 650.f, 125.f, &enemyFleet.admiral};
    // Vex's rebuilt Jackdaw needs time to complete a salvage run under fire.
    const float hull = campaign::raiderHuntActive() ? 500.f + 150.f * campaign::raiderWingCount() : FALCON_HEALTH;
    return { enemyFleet.boss, EnemyTier::FALCON, hull, FALCON_DROP };
}

static SpawnChoice GetDeathStarSpawnChoice() {
    return { enemyFleet.flagship, EnemyTier::DEATH_STAR, classicRiftFight ? 220.f : DEATH_STAR_HEALTH, DEATH_STAR_DROP };
}

static EnemyPlaystyle PickBossPlaystyle(const SpawnChoice& choice) {
    if (choice.refit) return choice.refit->tactic;
    if (choice.tier == EnemyTier::DEATH_STAR) return EnemyPlaystyle::BOSS_STATION;
    return choice.ship == &ShlasherShip ? EnemyPlaystyle::BOSS_BLADE : EnemyPlaystyle::BOSS_GUNNER;
}

static SpawnChoice FighterChoice(const Ship* ship, EnemyTier tier) {
    auto stats = rift::fighterStats(tier);
    if (campaign::raiderHuntActive()) {
        // The first two waves keep starter hulls. Later formations add
        // two HP per wave, with the last wave's armour on Vex's guard.
        stats.hull += 2*std::clamp(currentWave-2,0,RAIDER_HUNT_WAVES-2)
                    + std::max(0,campaign::raiderWingCount()-1);
    }
    return {ship, tier, float(stats.hull), float(stats.repair)};
}

static SpawnChoice GetGruntSpawnChoice() {
    return FighterChoice(enemyFleet.grunt, EnemyTier::GRUNT);
}

static SpawnChoice PickElite() {
    const Ship* ship = enemyFleet.otherElite && GetRandomValue(0, 1) ? enemyFleet.otherElite : enemyFleet.elite;
    return FighterChoice(ship, EnemyTier::ELITE);
}

static SpawnChoice PickVeteran() {
    return GetRandomValue(0,999) < 700 ? FighterChoice(enemyFleet.rare, EnemyTier::RARE) : PickElite();
}

static SpawnChoice PickOpposingShip() {
    return GetRandomValue(0,999) < rift::gruntPercent(GetRiftCycleWave(GetEnemyWave())) * 10 ? GetGruntSpawnChoice() : PickVeteran();
}

struct SpawnPlan {
    int minimum, maximum, cap;
    float delay; // Time before the 1.5-second portal warning.
    bool patrol = false;
};

static SpawnPlan ReinforcementPlan() {
    // Original portals warned for a single fighter throughout the run, including
    // the late waves. Use the original cadence without the modern patrol boost.
    if (classicRiftFight) {
        const int wave = GetRiftCycleWave(currentWave);
        return {1,1,rift::fighterCap(currentRun.time,wave,GetDifficultyEnemyCapBonus()),
                rift::spawnDelay(currentRun.time,wave,enemySpawnInterval,true)};
    }
    if (IsBossEncounter()) {
        // The entrance is a one-off. Surviving escorts count towards the cap.
        if (GetRiftCycleWave(currentWave) == RIFT_ADMIRAL_WAVE) return {2,2,5,7.5f};
        if (GetRiftCycleWave(currentWave) == DEATH_STAR_WAVE) return {3,3,7,6.5f};
        return {1,1,3,8.5f};
    }
    const int wave = GetRiftCycleWave(currentWave);
    const int bonus = GetDifficultyEnemyCapBonus();
    const bool field = waveEvents::hazardousField(GetWaveEvent());
    if (wave <= BOSS_WAVE || field) {
        return {1,1,rift::fighterCap(currentRun.time,wave,bonus),
                rift::spawnDelay(currentRun.time,wave,enemySpawnInterval,field)};
    }

    // Count whole squadrons, including their telegraph, against the spawn
    // clock. Reusing the single-ship cadence would multiply the arrival rate.
    const int stage = wave < RIFT_ADMIRAL_WAVE ? 0 : wave < DEATH_STAR_WAVE ? 1 : 2;
    const int cap = 10 + 2*stage + bonus + (riftGear::rack.enabled ? 2 : 0);
    const float period = (6.5f - .5f*stage) / GetDifficultySpawnMultiplier();
    return {3+stage, std::min(6,5+stage), cap, period-rift::spawnWarning, true};
}

static EnemyPlaystyle PickPlaystyle(EnemyTier tier) {
    return rift::pickPlaystyle(tier, GetRandomValue(0,99));
}

int Enemy::baseScrap() const {
    // The longer Classic waves originally paid 10 / 22 / 38 scrap per fighter.
    if (classicRiftFight && !IsBossTier(tier) && !cargo) return GetEnemyScrapDrop(tier) / 2;
    return cargo ? salvageRush::scrap : GetEnemyScrapDrop(tier);
}

flight::hull::Pose Enemy::pose() const {
    if (cargo) return salvageRush::pose(*this);
    const auto& model = flight::hull::layout(ship.type,shipStyle,exposed());
    const auto axis = flight::forward(spriteHeading());
    if (tier!=EnemyTier::DEATH_STAR)
        return {model,position,axis};

    // Stations keep their large artwork and parallel warning lanes.
    float scale = COMBAT_SIZE_SCALE;
    if (ship.type==flight::art::furnaceId && !fixedArt()) scale *= 2.5f;
    if (ship.type==campaign::rook.id) scale *= 3.f*.78f;
    return {model,scale,position,axis,{},false};
}

static int StartingEnemyBombs(const SpawnChoice& choice) {
    if (classicRiftFight) return 0;
    const int type = choice.ship->type;
    if (campaign::raiderHuntActive()) {
        // Raider Hunt always fields Outcasts and uses their campaign loadouts.
        for (const auto* craft : campaign::roster(campaign::Faction::Outcasts).craft)
            if (craft && craft->id == type) return craft->bombs;
        return 0;
    }
    // Rook Prime shares the Rook sprite but is a station, not a bomber.
    if (choice.tier == EnemyTier::DEATH_STAR || choice.tier == EnemyTier::WING_LEADER ||
        !campaign::isBomber(type)) return 0;
    return choice.tier == EnemyTier::ADMIRAL ? 3 : 2;
}

// Record the spawn at the instant of each event. The slot can be reused
// before the next sampling tick, even by a ship with the same name.
static PlaytestContact EnemyLocation(const Enemy& enemy) {
    PlaytestContact location{enemy.position.x, enemy.position.y, enemy.velocity.x, enemy.velocity.y,
                             int(&enemy - enemies)};
    location.enemyId = enemy.spawnId;
    return location;
}

static int SpawnEnemyAt(const SpawnChoice& choice, EnemyPlaystyle playstyle, Vector2 position,
                        float direction, float breakDirection) {
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (enemies[i].active) continue;

        // Reusing a slot starts a new contact pair even if its last occupant died inside a rock.
        const auto bit = FleetContacts::bit(i);
        for (auto& rock : asteroids) rock.touchingEnemies &= ~bit;
        Enemy& enemy = enemies[i];
        enemy = {};
        static unsigned nextSpawnId = 0;
        enemy.spawnId = ++nextSpawnId;
        enemy.active = true;
        enemy.ship = *choice.ship;
        if (choice.refit) {
            // Only change the enemy's copy. Ordinary fighters still use the base hull.
            enemy.ship.name = choice.refit->shipName;
            enemy.ship.speed = choice.refit->speed;
            enemy.ship.shotCooldown = choice.refit->cooldown;
            enemy.ship.damage = choice.refit->damage;
        }
        enemy.bombs.ammo = StartingEnemyBombs(choice);
        enemy.tier = choice.tier;
        if (IsBossTier(enemy.tier) && !campaign::raiderHuntActive() && !academy::active()) {
            const auto* pilot = choice.refit ? choice.refit->pilot :
                                enemy.tier == EnemyTier::FALCON ? enemyFleet.captain : nullptr;
            RecordRiftBossEncounter(enemy.spawnId, enemy.ship.name.c_str(), pilot ? pilot->name : "");
        }
        enemy.playstyle = playstyle;
        enemy.healthDrop = choice.healthDrop;
        enemy.position = position;
        enemy.direction = enemy.runHeading = direction;
        enemy.health = enemy.maxHealth = choice.health;
        enemy.timeSinceLastShot = GetRandomValue(0,30) / 10.f;
        enemy.breakDirection = breakDirection;
        enemy.radius = enemy.pose().radius();
        enemy.enteringScreen = choice.tier != EnemyTier::DEATH_STAR;
        const auto location = EnemyLocation(enemy);
        LogPlaytestEvent("enemy_spawn", "entry", enemy.ship.name.c_str(), enemy.health,
                         static_cast<int>(enemy.tier), enemy.bombs.ammo, static_cast<int>(playstyle), &location);
        return i;
    }
    return -1;
}

Enemy* salvageRush::spawn(const Ship& ship, Vector2 at, float heading, float hp) {
    const int slot = SpawnEnemyAt({&ship,EnemyTier::GRUNT,hp,0.f}, EnemyPlaystyle::STALKER, at, heading, 1.f);
    return slot < 0 ? nullptr : &enemies[slot];
}

static constexpr int MAX_RAIDER_FORMATION = 6;
static constexpr float RAIDER_ENTRY_TIME = 1.55f;
static constexpr float SQUADRON_ENTRY_TIME = 2.f;

static SpawnChoice RaiderLeader() {
    if (currentWave < 3) return GetGruntSpawnChoice();
    if (currentWave == 3) return FighterChoice(enemyFleet.rare, EnemyTier::RARE);
    const Ship* ace = raiderSquadronsSent == 0 ? enemyFleet.otherElite : enemyFleet.elite;
    return FighterChoice(ace, EnemyTier::ELITE);
}

static void BeginPendingSpawn(bool isBoss, Formation formation = {}) {
    bool spawnLeft = GetRandomValue(0, 1) == 0;
    float angleBase = spawnLeft ? 0.0f : 180.0f;

    SpawnChoice choice = isBoss ? GetBossSpawnChoice() : formation.aces ? PickElite() : !formation.count ? PickOpposingShip()
        : campaign::raiderHuntActive() ? RaiderLeader() : PickVeteran();
    float warningDuration = isBoss ? BOSS_SPAWN_WARNING_DURATION : rift::spawnWarning;
    const int margin = ENEMY_SPAWN_MARGIN + (formation.count ? 160 : 0);
    float spawnY = isBoss
        ? gameHeight * 0.5f
        : (float)GetRandomValue(margin, gameHeight - margin);

    pendingSpawn = {
        .active = true,
        .isBossSpawn = isBoss,
        .spawnAtArenaCenter = false,
        .timer = warningDuration,
        .warningDuration = warningDuration,
        .spawnLeft = spawnLeft,
        .spawnY = spawnY,
        .choice = choice,
        .playstyle = isBoss ? PickBossPlaystyle(choice) : formation.aces ? EnemyPlaystyle::FIRING_RUN : PickPlaystyle(choice.tier),
        .direction = formation.count ? angleBase + 90.f : angleBase + (float)GetRandomValue(-25, 25),
        .breakDirection = GetRandomValue(0, 1) == 0 ? -1.0f : 1.0f,
        .formation = formation
    };
    const PlaytestContact location{spawnLeft ? 0.f : float(gameWidth), spawnY, 0, 0, -1};
    LogPlaytestEvent("spawn_warning", isBoss ? "boss" : "fighter", choice.ship->name.c_str(),
                     warningDuration, formation.count, 0, 0, &location);
}

static void StartWaveEvent(WaveEvent event) {
    // Live fighter survivors revert to their individual tactics on the next wave.
    if (waveEvent == WaveEvent::AcePatrol) {
        for (auto& enemy : enemies) enemy.aceSlot = -1;
        if (pendingSpawn.formation.aces) pendingSpawn.active = false;
    }
    const auto previous = waveEvent;
    waveEvent = event;
    BeginAsteroidEvent(event, previous);
    salvageRush::begin();
    if (event == WaveEvent::AcePatrol) {
        enemySpawnTimer = 0;
        BeginPendingSpawn(false, {acePatrol::count,SQUADRON_ENTRY_TIME,false,true});
    }
}

static void QueueRaiderSquadron() {
    if (currentWave > RAIDER_HUNT_WAVES || raiderSquadronsSent >= 3 || waveElapsed < nextRaiderLaunch) return;
    // Normally two launches, a half-wave apart. A quick clear can pull the
    // second forward and earn a third. Leave room for the captain's entrance.
    const int active = CountActiveEnemies();
    const bool ahead = currentWave >= 2 && active <= 1;
    const bool bonus = raiderSquadronsSent == 2;
    if (bonus && (!ahead || waveElapsed > (currentWave == RAIDER_HUNT_WAVES ? 10.f : 11.5f))) return;
    const float delay = waveElapsed - raiderSquadronsSent * currentWaveDuration * .5f;
    if (!ahead && delay < 0) return;
    const int wings = campaign::raiderWingCount();
    const bool extra = wings >= 2;
    const int full = std::min(MAX_RAIDER_FORMATION, currentWave + 1 + extra);
    const int desired = bonus && active ? std::max(2,full-1) : full;
    // Wait briefly for stragglers, then shrink or skip the group.
    const int room = std::min(10, currentWave + 2 + wings) - active;
    if (room < desired && delay < 2.5f) return;
    if (room >= 2) BeginPendingSpawn(false, {std::min(desired, room), RAIDER_ENTRY_TIME});
    ++raiderSquadronsSent;
    nextRaiderLaunch = waveElapsed + 4.9f;
}

static void BeginDeathStarPendingSpawn() {
    SpawnChoice choice = GetDeathStarSpawnChoice();
    pendingSpawn = {
        .active = true,
        .isBossSpawn = true,
        .spawnAtArenaCenter = true,
        .timer = DEATH_STAR_SPAWN_WARNING_DURATION,
        .warningDuration = DEATH_STAR_SPAWN_WARNING_DURATION,
        .spawnLeft = false,
        .spawnY = gameHeight * 0.5f,
        .choice = choice,
        .playstyle = EnemyPlaystyle::BOSS_STATION,
        .direction = 180.0f,
        .breakDirection = 1.0f
    };
}

static void BeginBossPendingSpawn() {
    bossSpawnQueued = false;
    if (GetRiftCycleWave(currentWave) == DEATH_STAR_WAVE) {
        BeginDeathStarPendingSpawn();
        return;
    }
    // Keep the group together until the last pair clears the arena edge.
    if (campaign::raiderHuntActive()) BeginPendingSpawn(true, {2 + campaign::raiderWingCount(), RAIDER_ENTRY_TIME});
    else if (classicRiftFight) BeginPendingSpawn(true);
    else if (GetRiftCycleWave(currentWave) == RIFT_WING_WAVE) BeginPendingSpawn(true, {3, 2.f});
    else if (GetRiftCycleWave(currentWave) == RIFT_ADMIRAL_WAVE) BeginPendingSpawn(true, {7, 3.25f});
    else BeginPendingSpawn(true, {5, 2.75f});
}

static void CompletePendingSpawn() {
    if (!pendingSpawn.active) return;

    Vector2 position;
    if (pendingSpawn.spawnAtArenaCenter) {
        position = { gameWidth / 2.0f, pendingSpawn.spawnY };
    } else {
        position = {
            pendingSpawn.spawnLeft ? -ENEMY_ENTRY_OFFSET : gameWidth + ENEMY_ENTRY_OFFSET,
            pendingSpawn.spawnY
        };
    }

    const int spawned = SpawnEnemyAt(
        pendingSpawn.choice,
        pendingSpawn.playstyle,
        position,
        pendingSpawn.direction,
        pendingSpawn.breakDirection
    );
    // A surviving patrol can fill the last slot before a boss arrives.
    // Keep the portal open until a ship goes down.
    if (spawned < 0 && pendingSpawn.isBossSpawn) {
        pendingSpawn.timer = 0.f;
        return;
    }
    if (pendingSpawn.isBossSpawn && !academy::active()) SpawnBossBombRefill();
    const auto [count, entryTime, patrol, aces] = pendingSpawn.formation;
    if (spawned >= 0 && count) {
        const bool hunt = campaign::raiderHuntActive();
        if (hunt && pendingSpawn.isBossSpawn) campaign::vex::launch(enemies[spawned]);
        enemies[spawned].formationTime = entryTime;
        if (aces) enemies[spawned].aceSlot = 0;
        for (int i = 1; i < count; ++i) {
            // Close even-sized squadrons with one tail ship behind the paired flanks.
            const bool rearBomber = hunt && i == MAX_RAIDER_FORMATION - 1;
            const bool tail = rearBomber || (!hunt && count >= 4 && count%2 == 0 && i == count-1);
            const int rank = (i + 1) / 2;
            const Vector2 slot = tail ? Vector2{160, 0} : Vector2{65.f * rank, (i%2 ? -80.f : 80.f) * rank};
            const Vector2 at{position.x + (pendingSpawn.spawnLeft ? -slot.x : slot.x),
                             position.y + slot.y * pendingSpawn.breakDirection};
            const auto fighter = aces ? PickElite() : rearBomber ? FighterChoice(enemyFleet.rare, EnemyTier::RARE)
                                            : GetGruntSpawnChoice();
            const bool decoy = pendingSpawn.choice.tier == EnemyTier::WING_LEADER && i == 1 &&
                (waveFiveAce.pilot == &captainMox || waveFiveAce.pilot == &captainDace);
            const auto tactic = aces || decoy ? EnemyPlaystyle::PURSUE : PickPlaystyle(fighter.tier);
            const int escort = SpawnEnemyAt(fighter,tactic,at,pendingSpawn.direction,
                                             (i%2 ? -1.f : 1.f) * pendingSpawn.breakDirection);
            if (escort >= 0) {
                enemies[escort].formationTime = entryTime;
                // The clockwise flanker starts on the right of the flight path.
                if (aces) enemies[escort].aceSlot = ((at.y > position.y) == pendingSpawn.spawnLeft) ? 1 : 2;
                enemies[escort].squadronWingman = patrol;
                if (patrol) enemies[escort].healthDrop *= .5f;
                // Only Raider Hunt limits repairs to alternating flankers.
                if (hunt && fighter.tier==EnemyTier::GRUNT && i%2==1) enemies[escort].healthDrop=0;
                if (hunt && fighter.tier==EnemyTier::GRUNT && i!=3) enemies[escort].bombs.ammo=0;
            }
        }
    }
    pendingSpawn.active = false;
}

static void UpdatePendingSpawn(float deltaTime) {
    if (!pendingSpawn.active) return;

    // Never open a partial Ace Patrol if a crowded previous wave left few slots.
    if (pendingSpawn.formation.aces && CountActiveEnemies() + acePatrol::count > MAX_ENEMIES) return;
    pendingSpawn.timer -= deltaTime;
    if (pendingSpawn.timer <= 0.0f) {
        CompletePendingSpawn();
    }
}

static int SpawnEnemy() {
    SpawnChoice choice = PickOpposingShip();
    bool spawnLeft = GetRandomValue(0, 1) == 0;
    Vector2 position = {
        spawnLeft ? -ENEMY_ENTRY_OFFSET : gameWidth + ENEMY_ENTRY_OFFSET,
        (float)GetRandomValue(ENEMY_SPAWN_MARGIN, gameHeight - ENEMY_SPAWN_MARGIN)
    };
    float angleBase = spawnLeft ? 0.0f : 180.0f;
    float direction = angleBase + (float)GetRandomValue(-25, 25);
    float breakDirection = GetRandomValue(0, 1) == 0 ? -1.0f : 1.0f;

    return SpawnEnemyAt(choice, PickPlaystyle(choice.tier), position, direction, breakDirection);
}

static void SpawnInitialGrunts() {
    SpawnChoice grunt = GetGruntSpawnChoice();

    for (int i = 0; i < 2; i++) {
        bool spawnLeft = (i == 0);
        Vector2 position = {
            spawnLeft ? -ENEMY_ENTRY_OFFSET : gameWidth + ENEMY_ENTRY_OFFSET,
            (float)GetRandomValue(INITIAL_SPAWN_MARGIN, gameHeight - INITIAL_SPAWN_MARGIN)
        };
        float angleBase = spawnLeft ? 0.0f : 180.0f;
        float direction = angleBase + (float)GetRandomValue(-20, 20);
        float breakDirection = GetRandomValue(0, 1) == 0 ? -1.0f : 1.0f;

        SpawnEnemyAt(grunt, PickPlaystyle(EnemyTier::GRUNT), position, direction, breakDirection);
    }
}

static ShipAllegiance InitFleet(RiftFleet fleet) {
    enemyFleet = fleet;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemies[i] = {};
    }
    enemySpawnTimer = 0.0f;
    bossSpawnQueued = false;
    captainDefeated = false;
    flagshipDefeated = false;
    lastAnnouncedWave = 0;
    waveAnnouncement = 0.0f;
    currentWave = 1;
    waveElapsed = 0.0f;
    currentWaveDuration = GetRiftWaveDuration(1);
    waveEvent = WaveEvent::None;
    pendingSpawn.active = false;
    InitPickups();
    if (!campaign::raiderHuntActive() && !wingLeaderChallenge && !academy::active()) SpawnInitialGrunts();
    return enemyFleet.grunt->allegiance;
}

static void SpawnTrainingTarget() {
    const int slot = SpawnEnemyAt(GetGruntSpawnChoice(), EnemyPlaystyle::FIRING_RUN,
                                  {gameWidth * .58f, gameHeight * .33f}, 90.f, 1.f);
    if (slot < 0) return;
    enemies[slot].enteringScreen = false;
    enemies[slot].ship.speed = 90.f;
}

ShipAllegiance InitEnemies() {
    if (academy::active()) {
        const auto rival = InitFleet(empire);
        if (academy::lesson == academy::Target) SpawnTrainingTarget();
        if (academy::lesson == academy::Final) {
            // Reuse the wave-five pilot, refit and entrance without starting the wave clock.
            currentWave = RIFT_WING_WAVE;
            waveFiveAce = enemyFleet.wing;
            BeginPendingSpawn(true, {1, 1.f});
        }
        return rival;
    }
    const auto* posted = wingLeaderChallenge ? wingMission::forHull(player.starshipType) : nullptr;
    const auto rival = InitFleet(posted ? MissionFleet(posted->rival)
        : RivalFleet(Ship::GetAllegianceForType(player.starshipType), GetRandomValue(0, 1)));
    if (wingLeaderChallenge) {
        BeginWave(WING_LEADER_CHALLENGE_SQUAD_WAVE);
        enemySpawnTimer = ReinforcementPlan().delay;
    }
    return rival;
}

ShipAllegiance InitRaiderEnemies() {
    // The target is a rogue Outcast captain, even for an Outcast squadron.
    const auto rival = InitFleet(OutcastFleet(RAIDER_CAPTAIN_NAME));
    BeginWave(1);
    QueueRaiderSquadron();
    return rival;
}

void StartNextRiftCycle() {
    if (!flagshipDefeated || game.InVictorySequence()) return;
    flagshipDefeated = false;
    enemyFleet = RivalFleet(Ship::GetAllegianceForType(player.starshipType), GetRandomValue(0, 1));
    for (Enemy& enemy : enemies) if (!enemy.cargo) enemy.active = false;
    DestroyEnemyLasers();
    pendingSpawn = {};
    enemySpawnTimer = 0.f;
    BeginWave(currentWave + 1);
    if (currentWave > RIFT_FINALE_WAVE + 1)
        SpawnFloatingText({gameWidth / 2.f, gameHeight * .5f},
                          TextFormat("ENEMY DAMAGE x%.0f", GetRiftEnemyDamageMultiplier()),
                          {255, 210, 80, 255});
}

int CountActiveEnemies() {
    int count = 0;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (enemies[i].active) count++;
    }
    return count;
}

static void EnemySpawnTimer(float deltaTime) {
    if (!enemiesOn || asteroidsMode || captainDefeated) return;

    UpdateWaves(deltaTime);

    // A delayed frame or a boss dying mid-warning can carry a patrol across
    // the boundary. Keep live survivors, but don't open a group in a field.
    if (waveEvents::hazardousField(GetWaveEvent()) && pendingSpawn.formation.count) pendingSpawn.active = false;

    if (bossSpawnQueued) {
        if (campaign::raiderHuntActive()) {
            for (Enemy& enemy : enemies) {
                if (!IsBossTier(enemy.tier)) enemy.active = false;
            }
        }
        enemySpawnTimer = 0.0f;
        // Replace any regular warning still open at the wave boundary.
        BeginBossPendingSpawn();
        return;
    }

    // The wave-five trio gets no replacements, even if the player picks off both escorts.
    if (pendingSpawn.active || WingLeaderWave()) return;

    // One trio per event. Resume regular reinforcements after all three go down.
    if (GetWaveEvent() == WaveEvent::AcePatrol) {
        for (const auto& enemy : enemies)
            if (enemy.active && enemy.aceSlot >= 0) return;
    }

    if (campaign::raiderHuntActive()) {
        QueueRaiderSquadron();
        return;
    }

    const auto plan = ReinforcementPlan();
    enemySpawnTimer += deltaTime;
    if (enemySpawnTimer < plan.delay) return;
    const int room = plan.cap - CountActiveEnemies();
    // A full patrol waits for space rather than trickling in one ship at a time.
    // Bosses and individual fighters still skip a cycle when the arena is full.
    if (plan.patrol && (room < plan.minimum || GetWaveTimeRemaining() < rift::spawnWarning + SQUADRON_ENTRY_TIME)) return;
    enemySpawnTimer = 0.0f;
    if (room < plan.minimum) return;
    if (plan.maximum == 1) return BeginPendingSpawn(false);
    const int count = GetRandomValue(plan.minimum,std::min(room,plan.maximum));
    BeginPendingSpawn(false, {count,SQUADRON_ENTRY_TIME,plan.patrol});
}

static float ForwardToAngle(Vector2 forward) {
    float len = Vector2Length(forward);
    if (len < 0.001f) return 0.0f;
    return NormalizeAngle(atan2f(forward.y, forward.x) * RAD2DEG + 90.0f);
}

static constexpr float asteroidLookahead = 1.35f;
static constexpr float asteroidDodgeHold = .25f;

struct AsteroidThreat {
    int index = -1;
    float seconds = asteroidLookahead;
};

// Intersect the ship's projected course with the drifting rock in relative
// space. A close rock moving away is only relevant if the ship can catch it.
static AsteroidThreat RockAhead(const Enemy& enemy, float heading, float speed) {
    AsteroidThreat threat;
    const Vector2 course = Vector2Scale(flight::forward(heading), speed);
    for (int i = 0; i < MAX_ASTEROIDS; ++i) {
        const auto& rock = asteroids[i];
        if (!rock.inPlay()) continue;
        const auto offset = ContactOffset(enemy.position, rock.position, rock.wraps() && enemy.wraps());
        const auto relative = Vector2Subtract(course, rock.velocity);
        const float closing = Vector2DotProduct(offset, relative);
        if (closing <= 0) continue;
        const float radius = rock.radius + enemy.radius + 18.f;
        const float distance = Vector2LengthSqr(offset) - radius * radius;
        const float speedSquared = Vector2LengthSqr(relative);
        if (distance > 0 && closing * closing < speedSquared * distance) continue;
        // This form of the quadratic avoids cancellation near the rock's edge.
        const float time = distance <= 0 ? 0 :
            distance / (closing + std::sqrt(std::max(0.f, closing * closing - speedSquared * distance)));
        if (time < threat.seconds) threat = {i, time};
    }
    return threat;
}

static rift::FighterAI ArcadePilot(Enemy* enemy);

static void TryFireAtThreateningAsteroid(Enemy& enemy, int index) {
    if (index < 0 || enemy.telegraphTimer > 0 || enemy.volleyCount ||
        enemy.timeSinceLastShot < enemy.ship.shotCooldown) return;

    const auto& rock = asteroids[index];
    if (!rock.active) return;
    // Bolts expire at the edge. A rock across the seam is a steering concern.
    const auto offset = Vector2Subtract(rock.position, enemy.position);
    const float distance = Vector2Length(offset);
    if (distance < .01f || distance > enemy.ship.laserRange || enemy.ship.shotSpeed <= 0) return;
    const auto lead = Vector2Add(offset, Vector2Scale(rock.velocity, distance / enemy.ship.shotSpeed));
    const float heading = ForwardToAngle(lead);
    if (std::abs(AngleDifference(enemy.direction, heading)) > 32.f) return;

    ArcadePilot(&enemy).fire(heading, false);
    const PlaytestContact target{rock.position.x, rock.position.y, rock.velocity.x, rock.velocity.y, index};
    LogPlaytestEvent("asteroid_fire", "enemy", enemy.ship.name.c_str(), distance, 0, 0, 0, &target);
}

static rift::FighterAI ArcadePilot(Enemy* enemy) {
    auto emit = [enemy](float heading) {
        if (enemy->volleyCount<int(enemy->volleys.size()))
            enemy->volleys[enemy->volleyCount++] = heading;
    };
    auto avoid = [enemy](float& heading, float& turnSpeed, bool) -> rift::FighterAI::ThreatCheck {
        if (!asteroidsOn) return {};
        const float speed = std::max(enemy->ship.speed, Vector2Length(enemy->velocity));
        const auto current = RockAhead(*enemy, enemy->direction, speed);
        const auto intended = std::abs(AngleDifference(enemy->direction, heading)) > .5f
            ? RockAhead(*enemy, heading, speed) : current;
        const auto threat = current.seconds < intended.seconds ? current : intended;

        if (enemy->asteroidDodgeTime > 0 && RockAhead(*enemy, enemy->asteroidDodgeHeading, speed).index < 0) {
            heading = enemy->asteroidDodgeHeading;
        } else if (threat.index >= 0) {
            const auto& rock = asteroids[threat.index];
            const auto gap = ContactOffset(enemy->position, rock.position, rock.wraps() && enemy->wraps());
            const auto forward = flight::forward(enemy->direction);
            const float side = forward.x * gap.y - forward.y * gap.x;
            const float away = std::abs(side) < 3.f ? enemy->breakDirection : side > 0 ? -1.f : 1.f;
            float bestTime = -1.f;
            // Choose the smallest clear turn, checking the other rocks before committing.
            for (float offset : {40.f, -40.f, 70.f, -70.f, 105.f, -105.f}) {
                const float option = NormalizeAngle(enemy->direction + offset * away);
                const auto path = RockAhead(*enemy, option, speed);
                if (path.seconds > bestTime) {
                    heading = option;
                    bestTime = path.seconds;
                }
                if (path.index < 0) break;
            }
            if (enemy->asteroidDodgeTime <= 0) {
                const PlaytestContact target{rock.position.x, rock.position.y, rock.velocity.x, rock.velocity.y, threat.index};
                LogPlaytestEvent("asteroid_dodge", "enemy", enemy->ship.name.c_str(),
                                 heading, threat.seconds, 0, 0, &target);
            }
            enemy->asteroidDodgeHeading = heading;
            enemy->asteroidDodgeTime = asteroidDodgeHold;
        } else return {};

        turnSpeed = 235.f;
        return [enemy,index=threat.index] { TryFireAtThreateningAsteroid(*enemy,index); };
    };
    return {*enemy,enemy->position,enemy->ship.speed,enemy->ship.shotCooldown,GetRandomValue,emit,avoid};
}

static bool StationOpeningFires(const Enemy& enemy) {
    return enemy.ship.type != flight::art::furnaceId || enemy.furnaceOpeningFires;
}

static void UpdateEnemyTelegraph(Enemy* enemy, float deltaTime) {
    if (enemy->playstyle != EnemyPlaystyle::BOSS_STATION || enemy->telegraphTimer <= 0) return;
    enemy->telegraphTimer = fmaxf(0,enemy->telegraphTimer-deltaTime);
    if (enemy->telegraphTimer > 0) return;
    if (StationOpeningFires(*enemy)) {
        auto ai = ArcadePilot(enemy);
        if (enemy->ship.allegiance == ShipAllegiance::REBELLION) {
            ai.fire(enemy->pendingFireDirection,false);
        } else {
            for (float offset : STATION_VOLLEY_OFFSETS)
                ai.fire(NormalizeAngle(enemy->pendingFireDirection+offset),false);
        }
    }
    // Count the extra open time toward the next cycle to preserve the opening cadence.
    if (enemy->ship.type == flight::art::furnaceId)
        enemy->timeSinceLastShot = FURNACE_OPEN_DURATION - STATION_TELEGRAPH_DURATION;
}

static void ReleaseVolleys(const Enemy& enemy) {
    if (enemy.volleyCount==0) return;
    const auto body = enemy.pose();
    const auto& ship = enemy.ship;
    for (int i=0; i<enemy.volleyCount; ++i)
        FireVolley(body,flight::forward(enemy.volleys[i]),ship.shotSpeed,ship.laserSize,
                   ship.damage,ship.laserRange,true,ship.name.c_str(),0,enemy.spawnId);
}

static void UpdateBossGunnerAI(Enemy* enemy, float deltaTime, float distance, float angleToPlayer,
                               const rift::Target& target) {
    enemy->timeSinceLastShot += deltaTime;

    if (enemy->repositionTimer > 0.0f) {
        ArcadePilot(enemy).reposition(deltaTime, angleToPlayer);
        return;
    }

    float desiredAngle = angleToPlayer;
    float thrustScale = 0.9f;

    if (distance < 220.0f) {
        float breakAmount = 95.0f + 35.0f * (1.0f - distance / 220.0f);
        desiredAngle = NormalizeAngle(angleToPlayer + enemy->breakDirection * breakAmount);
        thrustScale = 1.15f;
    } else if (distance > 390.0f) {
        Vector2 leadPos = Vector2Add(target.position, Vector2Scale(target.travelVelocity, 0.35f));
        desiredAngle = atan2f(leadPos.y - enemy->position.y, leadPos.x - enemy->position.x) * RAD2DEG + 90.0f;
        desiredAngle = NormalizeAngle(desiredAngle);
        thrustScale = 1.05f;
    } else {
        float orbitAmount = 62.0f + 18.0f * sinf((float)GetTime() * 1.4f);
        desiredAngle = NormalizeAngle(angleToPlayer + enemy->breakDirection * orbitAmount);
    }

    ArcadePilot(enemy).move(desiredAngle, deltaTime, thrustScale);

    float aimDiff = fabsf(AngleDifference(enemy->direction, angleToPlayer));
    if (aimDiff < 20.0f && distance > 190.0f && distance < 430.0f &&
        enemy->timeSinceLastShot >= enemy->ship.shotCooldown * 1.1f) {
        float fireDirection = enemy->direction + (float)GetRandomValue(-6, 6);
        ArcadePilot(enemy).fire(fireDirection, false);
        ArcadePilot(enemy).fire(fireDirection + (float)GetRandomValue(-4, 4), true);
    }
}

static void UpdateBossBladeAI(Enemy* enemy, float deltaTime, float distance, float angleToPlayer,
                              const rift::Target& target) {
    enemy->timeSinceLastShot += deltaTime;

    if (enemy->repositionTimer > 0.0f) {
        ArcadePilot(enemy).reposition(deltaTime, angleToPlayer);
        return;
    }

    if (enemy->commitTimer > 0.0f) {
        const float dashStep = fminf(deltaTime, enemy->commitTimer);
        enemy->commitTimer -= dashStep;
        ArcadePilot(enemy).straight(dashStep, 1.0f, /*lockHeading=*/true);
        float aimDiff = fabsf(AngleDifference(enemy->direction, angleToPlayer));
        if (distance < 190.0f && aimDiff < 36.0f &&
            enemy->timeSinceLastShot >= enemy->ship.shotCooldown * 0.85f) {
            ArcadePilot(enemy).fire(enemy->direction + (float)GetRandomValue(-10, 10), false);
        }

        if (enemy->commitTimer <= 0.0f) {
            enemy->repositionTimer = 1.2f + (float)GetRandomValue(0, 4) / 10.0f;
        }
        return;
    }

    float desiredAngle = angleToPlayer;
    float thrustScale = 0.85f;
    if (distance > 260.0f) {
        Vector2 leadPos = Vector2Add(target.position, Vector2Scale(target.travelVelocity, 0.3f));
        desiredAngle = atan2f(leadPos.y - enemy->position.y, leadPos.x - enemy->position.x) * RAD2DEG + 90.0f;
        desiredAngle = NormalizeAngle(desiredAngle);
    } else if (distance > 150.0f) {
        desiredAngle = NormalizeAngle(angleToPlayer + enemy->breakDirection * 18.0f);
    }

    ArcadePilot(enemy).move(desiredAngle, deltaTime, thrustScale);

    float aimDiff = fabsf(AngleDifference(enemy->direction, angleToPlayer));
    if (distance < 180.0f && aimDiff < 28.0f) {
        enemy->commitTimer = 0.85f;
        enemy->runHeading = angleToPlayer;
    }
}

static void UpdateBossStationAI(Enemy* enemy, float deltaTime, float distance, float angleToPlayer) {
    enemy->timeSinceLastShot += deltaTime;
    enemy->thrustIntensity = 0.2f;
    enemy->thrustBoost = 0.4f;

    if (enemy->ship.allegiance == ShipAllegiance::REBELLION) {
        enemy->position = {gameWidth * 0.5f, gameHeight * 0.5f};
        if (enemy->telegraphTimer > 0.0f) return;
    } else {
        const float t = float(GetTime()) * WORLD_TRAVEL_SPEED_SCALE;
        enemy->position.x = gameWidth * 0.5f + sinf(t * 0.35f) * 18.0f;
        enemy->position.y = gameHeight * 0.5f + sinf(t * 0.22f) * 6.0f;
    }
    if (enemy->volleyCount || enemy->telegraphTimer>0) return;
    enemy->direction = angleToPlayer;

    const float firingReach = gameWidth * (920.0f / 1440.0f);
    if (distance < firingReach && enemy->timeSinceLastShot >= enemy->ship.shotCooldown) {
        const bool furnace = enemy->ship.type == flight::art::furnaceId;
        enemy->telegraphTimer = furnace ? FURNACE_OPEN_DURATION : STATION_TELEGRAPH_DURATION;
        if (furnace) enemy->furnaceOpeningFires = !enemy->furnaceOpeningFires;
        if (StationOpeningFires(*enemy)) PlaySfx(SfxId::BOSS_CHARGE);
        enemy->pendingFireDirection = angleToPlayer;
    }
}

static bool UpdateWingLeaderOpening(Enemy& enemy, rift::FighterAI& ai, float dt, const rift::Target& sighting) {
    if (enemy.openingShotCharging) {
        ai.move(enemy.pendingFireDirection, dt, .75f);
        enemy.telegraphTimer = std::max(0.f, enemy.telegraphTimer - dt);
        if (enemy.telegraphTimer == 0) {
            enemy.openingShotCharging = false;
            ai.fire(enemy.pendingFireDirection, false);
        }
        return true;
    }
    if (!enemy.openingShotReady || enemy.enteringScreen) return false;
    const auto gap = Vector2Subtract(sighting.position, enemy.position);
    const float distance = Vector2Length(gap);
    if (distance > enemy.ship.laserRange * .85f) return false;
    const auto lead = Vector2Add(gap, Vector2Scale(sighting.travelVelocity, .2f));
    const float aim = ForwardToAngle(lead);
    ai.move(aim, dt);
    if (enemy.volleyCount == 0 && std::abs(AngleDifference(enemy.direction, aim)) <= 20.f) {
        enemy.pendingFireDirection = aim;
        enemy.telegraphTimer = rift::telegraphDuration;
        enemy.openingShotReady = false;
        enemy.openingShotCharging = true;
        LogPlaytestEvent("ace_attack", "opening_warning", enemy.ship.name.c_str(), aim);
    }
    return true;
}

static bool UpdateAceReserve(Enemy& enemy, float dt, bool boost, float sliding = 0.f) {
    auto& ship = enemy.ship;
    // Shorter reserve than the playable Dispatch prevents a powered round trip.
    const float capacity = ship.flipOnControl ? 240.f : ship.maxBoost;
    return flight::updateReserve(
        {enemy.direction,enemy.wingSlide,ship.boostTimer,ship.boostStaller,ship.boostResetTimer},
        {ship.speed,ship.boost,capacity},{0,boost},dt,sliding,dt-sliding);
}

static bool UpdateRelayPrototype(Enemy& enemy, rift::FighterAI& ai, float dt, const rift::Target& target) {
    const auto gap = ContactOffset(enemy.position, target.position, enemy.wraps());
    const float range = Vector2Length(gap);
    const float aim = ForwardToAngle(gap);
    if (enemy.ship.type == campaign::lifelineId) {
        auto& ship = enemy.ship;
        const float offset = AngleDifference(enemy.direction, aim);
        if (range < 245.f && std::abs(offset) < 28.f && enemy.timeSinceLastShot < .18f &&
            enemy.wingSlide.begin(enemy.breakDirection > 0 ? 1 : -1, enemy.direction,
                                  ship.boostTimer, ship.boostStaller, true)) {
            ship.boostTimer -= flight::Roll::cost;
            enemy.wingSlide.cooldown = 4.f + dt;
            enemy.breakDirection = -enemy.breakDirection;
        }
        const float sliding = enemy.wingSlide.tick(dt);
        UpdateAceReserve(enemy,dt,false,sliding);
        enemy.timeSinceLastShot += dt;
        if (sliding > 0.f) {
            flight::advance(enemy.position, enemy.wingSlide.velocity, sliding);
            if (sliding < dt) ai.move(aim,dt-sliding);
            return true;
        }
        const auto lead = Vector2Add(gap,Vector2Scale(target.travelVelocity,.22f));
        const float intercept = ForwardToAngle(lead);
        const rift::Target nearby{Vector2Add(enemy.position,gap),target.travelVelocity,target.radius};
        if (!ai.peelAway(dt,nearby,range,aim,enemy.radius))
            ai.move(intercept,dt,1.2f);
        if (enemy.telegraphTimer > 0.f) {
            enemy.telegraphTimer = std::max(0.f,enemy.telegraphTimer-dt);
            if (enemy.telegraphTimer == 0.f) ai.fire(enemy.pendingFireDirection,false);
        } else if (range < 390.f && std::abs(AngleDifference(enemy.direction,intercept)) < 20.f &&
                   enemy.timeSinceLastShot >= enemy.ship.shotCooldown) {
            enemy.pendingFireDirection = intercept;
            enemy.telegraphTimer = rift::telegraphDuration;
        }
        return true;
    }

    constexpr float firingPass = 1.75f;
    constexpr float burstSpacing = .28f;
    const bool powered = UpdateAceReserve(enemy,dt,enemy.reversalRun>0.f);
    if (enemy.telegraphTimer > 0.f) {
        ai.straight(dt,.45f,true);
        enemy.telegraphTimer = std::max(0.f,enemy.telegraphTimer-dt);
        if (enemy.telegraphTimer == 0.f) {
            enemy.reversalRun = firingPass;
            enemy.timeSinceLastShot = burstSpacing;
        }
        return true;
    }
    if (enemy.reversalRun > 0.f) {
        ai.straight(dt,powered ? enemy.ship.boost : 1.f,true);
        enemy.timeSinceLastShot += dt;
        enemy.reversalRun = std::max(0.f,enemy.reversalRun-dt);
        if (enemy.reversalRun > 0.f && enemy.timeSinceLastShot >= burstSpacing) {
            ai.fire(enemy.runHeading,false);
            LogPlaytestEvent("ace_attack",enemy.reversalReturning ? "reversal_volley" : "outbound_volley",
                             dispatch.shipName,enemy.runHeading);
        }
        if (enemy.reversalRun == 0.f) {
            if (enemy.reversalReturning) {
                enemy.reversalReturning = false;
                enemy.reversalCooldown = 2.4f;
                enemy.repositionTimer = .6f;
            } else {
                enemy.reversalReturning = true;
                enemy.direction = enemy.runHeading = flight::turn(enemy.runHeading,180.f);
                enemy.pendingFireDirection = enemy.runHeading;
                enemy.telegraphTimer = .36f;
                LogPlaytestEvent("ace_attack","reversal",dispatch.shipName,enemy.runHeading);
            }
        }
        return true;
    }
    enemy.reversalCooldown = std::max(0.f,enemy.reversalCooldown-dt);
    if (enemy.reversalCooldown > 0.f) return false;

    // Cruise to the firing lane, then use reserve only after committing.
    const auto sightline = Vector2Add(gap,Vector2Scale(target.travelVelocity,.32f));
    const auto forward = flight::forward(ForwardToAngle(sightline));
    const Vector2 across{-forward.y,forward.x};
    const float lane = ForwardToAngle(Vector2Add(sightline,Vector2Scale(across,46.f*enemy.breakDirection)));
    if (range < 380.f && std::abs(AngleDifference(enemy.direction,lane)) < 18.f) {
        enemy.direction = enemy.runHeading = enemy.pendingFireDirection = lane;
        enemy.commitTimer = enemy.repositionTimer = 0.f;
        enemy.telegraphTimer = .26f;
    } else {
        ai.move(lane,dt);
    }
    return true;
}

static void UpdateOpposingWingLeader(Enemy& enemy, rift::FighterAI& ai, float dt, const rift::Target& target) {
    const auto* captain = waveFiveAce.pilot;
    const bool mox = captain == &captainMox;
    const bool harker = captain == &captainHarker;
    const bool dace = captain == &captainDace;
    const auto gap = ContactOffset(enemy.position,target.position,enemy.wraps());
    const float range = Vector2Length(gap);
    const float aim = ForwardToAngle(Vector2Add(gap,Vector2Scale(target.travelVelocity,.25f)));
    const float recovery = mox ? 2.f : harker ? 1.85f : 1.35f;
    if (enemy.repositionTimer > 0.f) {
        ai.reposition(dt,aim);
        return;
    }
    if (enemy.telegraphTimer > 0.f) {
        ai.straight(dt,.52f,true);
        enemy.telegraphTimer = std::max(0.f,enemy.telegraphTimer-dt);
        if (enemy.telegraphTimer == 0.f) {
            if (harker) {
                ai.fire(flight::turn(enemy.runHeading,-8.f),false);
                ai.fire(flight::turn(enemy.runHeading,8.f),false);
            } else {
                ai.fire(enemy.runHeading,false);
            }
            enemy.commitTimer = mox || harker ? .48f : dace ? .9f : 1.2f;
        }
        return;
    }
    if (enemy.commitTimer > 0.f) {
        ai.straight(dt,1.f,true);
        enemy.commitTimer = std::max(0.f,enemy.commitTimer-dt);
        enemy.timeSinceLastShot += dt;
        if (!mox && !harker && enemy.commitTimer > 0.f && enemy.timeSinceLastShot >= (dace ? .43f : .33f))
            ai.fire(enemy.runHeading,false);
        if (enemy.commitTimer == 0.f) {
            enemy.repositionTimer = recovery;
            enemy.breakDirection = -enemy.breakDirection;
        }
        return;
    }

    // Approach wide enough for the escorts to reach the front while the ace lines up.
    const float flank = mox ? 46.f : dace ? 27.f : 12.f;
    const float entry = flight::turn(aim,enemy.breakDirection*flank*std::clamp((range-235.f)/165.f,0.f,1.f));
    ai.move(entry,dt);
    const float reach = mox ? 280.f : harker ? 345.f : 375.f;
    if (range < reach && std::abs(AngleDifference(enemy.direction,aim)) < 19.f) {
        enemy.runHeading = enemy.pendingFireDirection = aim;
        enemy.telegraphTimer = harker ? .42f : .32f;
        LogPlaytestEvent("ace_attack", "opening_warning", enemy.ship.name.c_str(), aim);
    }
}

static bool CanDistract(const Enemy& enemy) {
    return enemy.active && !enemy.cargo && !IsBossTier(enemy.tier) && !enemy.enteringScreen && enemy.formationTime <= 0;
}

static bool InWreckRange(Vector2 offset) {
    return Vector2LengthSqr(offset) <= PlayingDead::range * PlayingDead::range;
}

void TryPlayingDead(Vector2 pickup) {
    using namespace riftGear;
    auto& wreck = runMods.playingDead;
    if (player.ship.type != campaign::shrike.id || !wreck.ready() || !enemiesOn ||
        asteroidsMode || runMods.campaignHull || game.gameOver || player.life <= 0 ||
        player.life >= .4f * player.maxHealth || active(Kind::Decoy) || active(Kind::Cloak)) return;

    // A drone can collect far from the pilot. Check the actual wreck site.
    for (const auto& enemy : enemies) {
        if (!CanDistract(enemy) || !InWreckRange(ContactOffset(enemy.position,pickup))) continue;
        wreck = {pickup,player.direction,0};
        LogPlaytestEvent("ship_passive","Playing Dead",player.ship.name.c_str(),pickup.x,pickup.y);
        return;
    }
}

struct DecoyMatch {
    Enemy::Decoy source = Enemy::NoDecoy;
    std::optional<rift::Target> target;
};

static DecoyMatch FindDecoy(const Enemy& enemy) {
    using namespace riftGear;
    if (!CanDistract(enemy)) return {};
    if (active(Kind::Decoy)) {
        const auto gap = ContactOffset(enemy.position,rack.beacon);
        if (trojanBeacon::attracts(Owner{rack},gap))
            return {Enemy::Beacon,rift::Target{Vector2Add(enemy.position,gap),{},16.f}};
    }
    const auto& wreck = runMods.playingDead;
    if (wreck.active()) {
        const auto gap = ContactOffset(enemy.position,wreck.position);
        if (InWreckRange(gap))
            return {Enemy::Wreck,rift::Target{Vector2Add(enemy.position,gap),{},flight::hull::fighterSize*.5f}};
    }
    return {};
}

std::optional<rift::Target> DecoyTarget(const Enemy& enemy) {
    return FindDecoy(enemy).target;
}

static void UpdateEnemyAI(Enemy* enemy, float deltaTime) {
    auto ai = ArcadePilot(enemy);
    if (academy::lesson == academy::Target) {
        ai.straight(deltaTime, 1.f, /*lockHeading=*/true);
        return;
    }
    if (enemy->formationTime > 0 || (enemy->enteringScreen && campaign::raiderHuntActive())) {
        // Break into individual attack runs only after the formation enters.
        enemy->formationTime -= deltaTime;
        ai.speed = 210.f;
        enemy->timeSinceLastShot += deltaTime;
        ai.straight(deltaTime);
        return;
    }
    if (riftGear::active(riftGear::Kind::Cloak)) {
        // Lose lock and coast on the last heading until the player reappears.
        enemy->runHeading = enemy->direction;
        if (enemy->playstyle != EnemyPlaystyle::BOSS_STATION) ai.straight(deltaTime);
        return;
    }
    const auto sighting = campaign::raiderHuntActive()
        ? campaign::raiderTarget(enemy->position)
        : rift::Target{player.position,player.travelVelocity,player.radius};
    const auto [source,decoy] = FindDecoy(*enemy);
    if (enemy->trackingDecoy != source) {
        // Drop the old firing solution before the pilot acts on a new target.
        enemy->trackingDecoy = source;
        enemy->sightings.reset();
        enemy->telegraphTimer = enemy->commitTimer = enemy->repositionTimer = 0;
    }
    const auto fighterTarget = decoy ? *decoy : riftGear::interceptorTarget(enemy->position,sighting);
    if (enemy->aceSlot >= 0) {
        acePatrol::update(*enemy,ai,deltaTime,fighterTarget,waveElapsed);
        return;
    }
    const bool wingLeader = enemy->tier == EnemyTier::WING_LEADER;
    if (wingLeader && !enemy->enteringScreen) {
        if (waveFiveAce.pilot != &ianBell && waveFiveAce.pilot != &nellSayer) {
            UpdateOpposingWingLeader(*enemy,ai,deltaTime,fighterTarget);
            return;
        }
        if (UpdateRelayPrototype(*enemy,ai,deltaTime,fighterTarget)) return;
    }
    if (!IsBossTier(enemy->tier) || wingLeader) {
        if (wingLeader && UpdateWingLeaderOpening(*enemy,ai,deltaTime,sighting)) return;
        if (wingLeader && enemy->playstyle != EnemyPlaystyle::PURSUE) ai.breakOffRange = 130.f;
        ai.update(deltaTime,fighterTarget,{},enemy->radius);
        return;
    }
    const auto target = enemy->track(deltaTime,sighting);
    const Vector2 toPlayer = Vector2Subtract(target.position, enemy->position);
    const float distance = Vector2Length(toPlayer);
    const float angleToPlayer = NormalizeAngle(atan2f(toPlayer.y,toPlayer.x)*RAD2DEG+90.f);
    if (enemy->playstyle != EnemyPlaystyle::BOSS_STATION &&
        !(enemy->playstyle == EnemyPlaystyle::BOSS_BLADE && enemy->commitTimer > 0) &&
        ai.peelAway(deltaTime,target,distance,angleToPlayer,enemy->radius)) return;
    if (enemy->playstyle == EnemyPlaystyle::BOSS_STATION)
        UpdateBossStationAI(enemy,deltaTime,distance,angleToPlayer);
    else if (enemy->playstyle == EnemyPlaystyle::BOSS_GUNNER)
        UpdateBossGunnerAI(enemy,deltaTime,distance,angleToPlayer,target);
    else
        UpdateBossBladeAI(enemy,deltaTime,distance,angleToPlayer,target);
}

// Beams and equipment impacts already carry the firing item's name. A projectile
// launched before fusion can still arrive under either component's original name.
static void RecordWeaponKill(std::string_view source) {
    using namespace riftGear;
    if (source.empty()) return;
    for (int i=0; i<rack.count; ++i) {
        const auto& slot = rack.slots[i];
        if (source == name(slot.type) || (validFusion(slot.fusion) && source == name(slot.fusion))) {
            ++rack.stats[int(slot.type)].kills;
            return;
        }
        if (validFusion(slot.fusion) && source == name(slot.partner.type)) {
            ++rack.stats[int(slot.partner.type)].kills;
            return;
        }
    }
}

static void RecordEnemyKill(rift::Kill method) {
    ++currentRun.kills;
    if (campaign::raiderHuntActive()) return;
    RecordBuildKill(method);
    using namespace riftGear;
    if (method==rift::Kill::Blades) {
        ++rack.stats[int(Kind::Blades)].kills;
        equipmentKill(Kind::Blades);
    }
    if (method==rift::Kill::Ram && (active(Kind::Shield) || active(Kind::Drive))) {
        // Siege Drive doubles the hit. Count a simultaneous shielded ram only once.
        ++rack.stats[int(active(Kind::Drive) ? Kind::Drive : Kind::Shield)].kills;
        reduceCooldownsOnKill();
    } else if (method==rift::Kill::Equipment) reduceCooldownsOnKill();
    totalShipsDestroyed++;
    int shipIdx = player.starshipType;
    if (shipIdx >= 0 && shipIdx < MAX_SHIPS) {
        shipKills[shipIdx]++;
    }
}

static void HandleEnemyDeath(Enemy& enemy, const char* cause, rift::Kill method, bool tailshotKill = false) {
    arcade3d::breakApart(enemy.ship.type,enemy.pose(),enemy.velocity);
    if (academy::active()) {
        if (enemy.tier == EnemyTier::WING_LEADER) academy::leaderDefeated = true;
        SpawnShipExplosion(enemy.position);
        enemy.active = false;
        return;
    }
    const bool credited = method != rift::Kill::None;
    if (IsBossTier(enemy.tier)) RecordRiftBossDestroyed(enemy.spawnId, credited);
    int points = 0;
    if (credited && currentRun.combat.enabled) {
        const bool reversal = enemy.pursuit.reversed(currentRun.time, player.direction);
        const bool execution = method == rift::Kill::Ram && IsBossTier(enemy.tier);
        points = currentRun.combat.kill(currentRun.score, currentRun.time, tailshotKill, reversal, execution);
    }
    SpawnShipKillText(enemy.position, method, points);
    const auto location = EnemyLocation(enemy);
    LogPlaytestEvent("kill", cause, enemy.ship.name.c_str(), static_cast<int>(method),
                     enemy.maxHealth, 0, static_cast<int>(enemy.tier), &location);
    if (campaign::raiderHuntActive() && enemy.tier == EnemyTier::FALCON) {
        captainDefeated = true;
        SpawnExplosion(enemy.position, LARGE, false, ImpactMaterial::Metal);
    } else if (enemy.tier == EnemyTier::DEATH_STAR) {
        SpawnExplosion(enemy.position, LARGE, false, ImpactMaterial::Metal);
        SpawnFloatingText(
            { gameWidth / 2.0f, gameHeight * 0.32f },
            TextFormat("%s destroyed!", enemy.ship.name.c_str()),
            (Color){ 120, 255, 160, 255 }
        );
        flagshipDefeated = true;
    } else {
        SpawnShipExplosion(enemy.position);
    }

    float driftRad = (enemy.direction - 90.0f) * DEG2RAD;
    Vector2 driftVelocity = {
        cosf(driftRad) * enemy.ship.speed * 0.4f,
        sinf(driftRad) * enemy.ship.speed * 0.4f
    };
    if (enemy.tier != EnemyTier::DEATH_STAR) SpawnBomberPickup(enemy.ship, enemy.position);
    const int dropMultiplier = tailshotKill && runMods.rearGunner ? 2 : 1;
    const int scrap = enemy.baseScrap() * dropMultiplier / (enemy.squadronWingman ? 2 : 1);
    if (campaign::raiderHuntActive() && enemy.tier == EnemyTier::FALCON) {
        // Combat ends on this hit, so there is no collecting pass or final draft.
        campaign::raiderFlight().scrap += GetBonusScrap(scrap);
    } else {
        const bool dropRepair = enemy.healthDrop > 0 &&
            (!campaign::raiderHuntActive() || method != rift::Kill::Ram);
        // The first flagship's repair is delivered during recovery, once.
        const bool recovery = enemy.tier == EnemyTier::DEATH_STAR && currentWave == RIFT_FINALE_WAVE && player.life > 0;
        if (dropRepair && !recovery) {
            SpawnHealthPickup(enemy.position, enemy.healthDrop * dropMultiplier, driftVelocity);
            LogPlaytestEvent("healing_drop", "enemy", enemy.ship.name.c_str(), enemy.healthDrop * dropMultiplier);
        }
        const char* source = credited ? "ship_player_kill" :
            std::string_view(cause)=="asteroid_collision" ? "ship_asteroid_kill" : "ship_enemy_bomb_kill";
        SpawnScrapPickup(enemy.position, scrap, driftVelocity, source, enemy.ship.name.c_str());
    }
    enemy.active = false;
    if (credited && currentWave == RIFT_WING_WAVE && enemy.tier == EnemyTier::WING_LEADER)
        riftGear::offerCapture(currentWave, *enemyFleet.captain);
    if ((currentWave == RIFT_BOSS_WAVE && enemy.tier == EnemyTier::FALCON) ||
        (currentWave == RIFT_ADMIRAL_WAVE && enemy.tier == EnemyTier::ADMIRAL))
        riftGear::offerCapture(currentWave, *FormationLeader());
    if (credited) RecordEnemyKill(method);
    if (enemy.tier == EnemyTier::DEATH_STAR && player.life > 0) {
        // Settle the wave before victory records the run. The next cycle
        // starts directly from flagshipDefeated, bypassing the timed clear.
        currentRun.combat.clearWave(currentRun.score);
        game.OnRiftFlagshipDefeated(GetRiftRival(), enemy.healthDrop * dropMultiplier);
    }
}

void DestroyEnemyFromAsteroid(Enemy& enemy) {
    // A meteor from the previous wave can deliver the final hit. The
    // flagship must still end the cycle without awarding a player kill.
    if (enemy.tier==EnemyTier::DEATH_STAR)
        return HandleEnemyDeath(enemy,"asteroid_collision",rift::Kill::None);
    if (IsBossTier(enemy.tier)) RecordRiftBossDestroyed(enemy.spawnId, false);
    const auto location = EnemyLocation(enemy);
    LogPlaytestEvent("kill", "asteroid_collision", enemy.ship.name.c_str(), 0, 0, 0, 0, &location);
    SpawnFloatingText(enemy.position, "BOOM!", {255, 155, 100, 255});
    arcade3d::breakApart(enemy.ship.type,enemy.pose(),enemy.velocity);
    SpawnShipExplosion(enemy.position);
    float driftRad = (enemy.direction - 90.0f) * DEG2RAD;
    Vector2 driftVelocity = {
        cosf(driftRad) * enemy.ship.speed * 0.4f,
        sinf(driftRad) * enemy.ship.speed * 0.4f
    };
    SpawnScrapPickup(enemy.position, enemy.baseScrap(), driftVelocity,
                    "ship_asteroid_kill", enemy.ship.name.c_str());
    enemy.active = false;
}

static void ApplyWeaponHit(Enemy& enemy, float damage, const char* source, rift::Kill method) {
    if (!enemy.active) return;
    const auto location = EnemyLocation(enemy);
    LogPlaytestEvent("target_hit", source, enemy.ship.name.c_str(), damage, 0, 0, 0, &location);
    enemy.health -= damage;
    enemy.hitFlashTimer = .15f;
    if (enemy.health <= 0) {
        if (method == rift::Kill::Equipment) RecordWeaponKill(source);
        HandleEnemyDeath(enemy, source, method);
    }
}

void DamageEnemyWithEquipment(Enemy& enemy, float damage, const char* source) {
    ApplyWeaponHit(enemy, GetEffectiveEquipmentDamage(damage), source, rift::Kill::Equipment);
}

void UpdateFlashpoint(float dt) {
    if (dt <= 0 || player.ship.type != campaign::sootMoth.id || runMods.campaignHull) return;
    for (auto& enemy : enemies) {
        auto& burn = enemy.flashpoint;
        if (!enemy.active || !burn.stacks) continue;
        // Only count time inside the burn, including a tick exactly at expiry.
        burn.untilTick -= std::min<double>(dt, burn.remaining);
        burn.remaining -= dt;
        while (enemy.active && burn.untilTick <= .00001f) {
            burn.untilTick += FlashpointBurn::interval;
            ApplyWeaponHit(enemy, 3.f * burn.stacks, "Flashpoint", rift::Kill::Laser);
            if (game.gameOver) return;
        }
        if (burn.remaining <= .00001f) burn = {};
    }
}

void DamageEnemyWithBomb(Enemy& enemy, float damage, bool hostile) {
    if (!enemy.active) return;
    const char* cause = hostile ? "enemy_bomb" : "bomb";
    const auto location = EnemyLocation(enemy);
    LogPlaytestEvent("target_hit", cause, enemy.ship.name.c_str(), damage, 0, 0, 0, &location);
    enemy.health -= damage;
    enemy.hitFlashTimer = 0.15f;
    if (enemy.health <= 0.0f)
        HandleEnemyDeath(enemy, cause, hostile ? rift::Kill::None : rift::Kill::Bomb);
}

void HitEnemyWithLaser(Enemy& enemy,const Laser& laser,float t,float damageScale) {
    const float baseDamage = laser.damage * damageScale;
    float damage = baseDamage;
    const bool tailshot = rift::tailshot(enemy.direction,laser.direction);
    if (tailshot) {
        damage *= runMods.tailshotMult;
        if (!currentRun.combat.enabled || damage < enemy.health)
            SpawnFloatingText(enemy.position, currentRun.combat.enabled ? "Rear hit!" : "Tailshot!", {80,255,120,255});
    }
    const auto location = EnemyLocation(enemy);
    const float before = enemy.health;
    enemy.health -= damage;
    LogPlaytestEvent("target_hit", tailshot ? "tailshot" : "laser", enemy.ship.name.c_str(),
                     damage, baseDamage, 0, std::max(0.f, before - damage), &location);
    enemy.hitFlashTimer = .15f;
    SpawnLaserImpact(laser.at(t),laser.direction);
    if (tailshot && !laser.fromInterceptor && !laser.fromEnemy) {
        if (academy::lesson == academy::Target && laser.fromPrimary && damage > 0) ++academy::tailHits;
        RecordPlayerTailshot(enemy.health<=0);
    }
    if (enemy.health<=0) {
        if (laser.fromInterceptor) ++riftGear::rack.stats[int(riftGear::Kind::Interceptors)].kills;
        else RecordWeaponKill(laser.sourceName);
        HandleEnemyDeath(enemy,tailshot ? "tailshot" : "laser",rift::Kill::Laser,tailshot);
    }
}

static void DestroyEnemyFromCollision(Enemy& enemy) {
    HandleEnemyDeath(enemy, "ram", rift::Kill::Ram);
}

void RamRaiderEnemy(Enemy& enemy, float damage) {
    if (!enemy.active || damage <= 0 || enemy.collisionDamageCooldown > 0) return;
    enemy.collisionDamageCooldown = impactGraceSeconds;
    enemy.hitFlashTimer = .15f;
    enemy.health -= damage;
    if (enemy.health <= 0) DestroyEnemyFromCollision(enemy);
}

static void CheckEnemyFleetCollisions() {
    auto ship = [](std::size_t i) -> Enemy& { return enemies[i]; };
    SeparateFleet(MAX_ENEMIES, ship, [](Enemy& a, Enemy& b, bool& touching) {
        if (!a.active || !b.active) return false;
        const bool fixedA = a.cargo || a.tier==EnemyTier::DEATH_STAR;
        const bool fixedB = b.cargo || b.tier==EnemyTier::DEATH_STAR;
        if (fixedA && fixedB) return false;
        const auto offset = ContactOffset(b.position,a.position,a.wraps() && b.wraps());
        const auto hit = arena::contact(a,b,offset,a.velocity,b.velocity,touching);
        if (!hit) return false;
        hit->separate(a.position,b.position,a.contactRecoil,b.contactRecoil,fixedA ? 0.f : fixedB ? 1.f : .5f);
        return true;
    });
}

std::optional<HullContact> FindPlayerEnemyOverlap() {
    for (const auto& enemy : enemies) {
        if (!enemy.active) continue;
        bool touching = false;
        const auto offset = ContactOffset(enemy.position, player.position, enemy.wraps());
        if (auto hit = arena::contact(player, enemy, offset, {}, {}, touching)) return hit;
    }
    return {};
}

static void CheckEnemyPlayerCollisions() {
    const bool hunt = campaign::raiderHuntActive();
    const riftGear::BladeOrbit orbit(player.pose());
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy& enemy = enemies[i];
        if (!enemy.active) continue;
        const auto offset = ContactOffset(enemy.position,player.position,enemy.wraps());
        if (currentRun.combat.enabled && !enemy.cargo && !enemy.enteringScreen && !enemy.trackingDecoy &&
            !riftGear::active(riftGear::Kind::Cloak))
            enemy.pursuit.observe(currentRun.time, player.direction, offset, enemy.velocity);
        if (const auto blade = orbit.hit(enemy, offset, 1.415f*enemy.radius, currentRun.time,
                [&](const auto& box) { return flight::hull::strike(enemy.pose(),box,{}); })) {
            const float damage = GetEffectiveBladeDamage(orbit.damage);
            const auto location = EnemyLocation(enemy);
            LogPlaytestEvent("target_hit", "blades", enemy.ship.name.c_str(), damage, 0, 0, 0, &location);
            enemy.health -= damage;
            enemy.hitFlashTimer = .15f;
            SpawnLaserImpact(blade->centre, blade->forward);
            if (enemy.health <= 0) {
                HandleEnemyDeath(enemy, "blades", rift::Kill::Blades);
                continue;
            }
        }
        if (riftGear::active(riftGear::Kind::Phase)) {
            enemy.touchingPlayer = false;
            enemy.closePass = {};
            continue;
        }
        const auto velocity = Vector2Add(player.travelVelocity,player.velocity);
        const auto hit = arena::contact(player,enemy,offset,velocity,enemy.velocity,enemy.touchingPlayer);
        if (currentRun.combat.enabled && player.life > 0 && enemy.closePass.update(
                offset, Vector2Subtract(velocity, enemy.velocity), 1.415f * (player.radius + enemy.radius),
                enemy.touchingPlayer, [&](float margin) {
                    auto wrapped = player.pose();
                    wrapped.centre = Vector2Add(enemy.position, offset);
                    return flight::hull::overlaps(wrapped, enemy.pose(), margin);
                }))
            currentRun.combat.closeCall(currentRun.score);
        if (!hit) continue;
        const auto normal = hit->normal;
        const float closing = hit->closing;
        const bool fresh = hit->fresh;
        float incoming = 0, outgoing = 0;
        const float incomingBase = enemy.ship.ComputeMeleeDamage(closing, rift::collisionMultiplier(enemy.tier))
                                 * GetRiftEnemyDamageMultiplier();
        float outgoingBase = player.ship.ComputeMeleeDamage(closing);
        float playerArc = player.ship.GetPlayerCollisionDamageMultiplier(
            player.direction, player.position, Vector2Subtract(player.position, offset));
        const bool carrierCharging = enemy.playstyle == EnemyPlaystyle::BOSS_STATION
            && enemy.ship.allegiance == ShipAllegiance::REBELLION && enemy.telegraphTimer > 0.0f;
        const float enemyArc = carrierCharging ? 1.0f : enemy.ship.GetEnemyCollisionDamageMultiplier(
            enemy.direction, enemy.position, Vector2Add(enemy.position, offset));
        PlaytestContact contact{enemy.position.x, enemy.position.y, enemy.velocity.x, enemy.velocity.y, i, closing, closing, outgoingBase};
        contact.enemyId = enemy.spawnId;
        contact.speedFactor = ContactSpeedFactor(closing);
        contact.incomingBase = incomingBase; contact.playerArc = playerArc; contact.enemyArc = enemyArc;
        const bool canRam = fresh && enemy.collisionDamageCooldown <= 0.f;
        const float protection = hunt ? 0.f : std::max(player.damageCooldown, riftGear::remaining(riftGear::Kind::Shield));
        if (fresh && protection <= 0.0f) {
            incoming = GetEffectiveMeleeDamageTaken(incomingBase * playerArc)
                     * factionPassives::closeArmour(Vector2LengthSqr(offset));
            if (hunt) {
                if (campaign::damageRaiderLeadContact(incomingBase, incoming, "ship_collision", enemy.ship.name.c_str(), closing))
                    TriggerPlayerHitShake(incoming);
                else incoming = 0;
            } else if (incoming > 0) {
                ApplyLoggedDamage("ship_collision", enemy.ship.name.c_str(), incomingBase, incoming,
                                  closing, {}, enemy.spawnId);
                player.damageCooldown = impactGraceSeconds;
                TriggerPlayerHitShake(incoming);
            }
        }
        if (!hunt) riftGear::juggernaut::impact({riftGear::rack},fresh);
        // Hunt impact protection applies to both sides of a second crash.
        if (canRam && (!hunt || incoming>0)) {
            outgoing = GetEffectiveOutgoingMeleeDamage(outgoingBase) * enemyArc
                     * riftGear::shieldRamMultiplier() * factionPassives::ramMultiplier();
            if (outgoing > 0) {
                RecordPlayerRam();
                contact.outgoingRam = outgoing;
                LogPlaytestEvent("target_hit", "ram", enemy.ship.name.c_str(), outgoing, 0, 0, 0, &contact);
                enemy.health -= outgoing;
                enemy.hitFlashTimer = 0.15f;
                enemy.collisionDamageCooldown = impactGraceSeconds;
                SpawnLaserImpact(enemy.position, Vector2Negate(normal));
            }
        }
        contact.incomingFinal = incoming;
        if (fresh) LogPlaytestEvent("contact", protection > 0 ? "ship_protected" : "ship_open", enemy.ship.name.c_str(), 0, 0, 0, 0, &contact);
        if (fresh && debugging) TraceLog(LOG_INFO,
            "CONTACT time=%.3f wave=%d enemy=%d ship=%s pv=(%.2f,%.2f) ev=(%.2f,%.2f) normal=(%.3f,%.3f) closing=%.2f factor=%.3f protection=%.2f base_in=%.2f arc_in=%.2f taken_mult=%.2f dr=%.2f in=%.2f base_out=%.2f melee_mult=%.2f ram_mult=%.2f arc_out=%.2f out=%.2f hull=%.2f enemy_hull=%.2f",
            GetTime(), GetEnemyWave(), i, enemy.ship.name.c_str(), player.travelVelocity.x + player.velocity.x, player.travelVelocity.y + player.velocity.y,
            enemy.velocity.x, enemy.velocity.y, normal.x, normal.y, closing, ContactSpeedFactor(closing), protection,
            incomingBase, playerArc, runMods.meleeDamageTakenMult, runMods.meleeDamageReduction,
            incoming, outgoingBase, runMods.meleeDamageMult, runMods.collisionDamageMult, enemyArc,
            outgoing, player.life, enemy.health);
        if (enemy.health <= 0) { DestroyEnemyFromCollision(enemy); continue; }
        if (player.life <= 0) continue;
        hit->separate(player.position,enemy.position,player.velocity,enemy.contactRecoil,
                      enemy.cargo || enemy.tier==EnemyTier::DEATH_STAR ? 1.f : .5f);
    }
}

static void DrawEnemyTelegraph(const Enemy& enemy,const flight::hull::Pose& body) {
    if (enemy.telegraphTimer<=0 ||
        (enemy.playstyle==EnemyPlaystyle::FIRING_RUN && !enemy.openingShotCharging &&
         enemy.tier != EnemyTier::WING_LEADER)) return;
    if (enemy.playstyle!=EnemyPlaystyle::BOSS_STATION) {
        const bool fan = enemy.tier == EnemyTier::WING_LEADER && waveFiveAce.pilot == &captainHarker;
        for (int i=0; i<body.guns(); ++i) {
            const auto aim = flight::forward(enemy.pendingFireDirection);
            if (fan) {
                for (float offset : {-8.f,8.f}) {
                    const auto lane = flight::forward(enemy.pendingFireDirection+offset);
                    DrawMuzzleTelegraph(body.muzzle(i),body.shot(i,lane),enemy.telegraphTimer);
                }
            } else DrawMuzzleTelegraph(body.muzzle(i),body.shot(i,aim),enemy.telegraphTimer);
        }
        return;
    }

    if (!StationOpeningFires(enemy)) return;
    const float duration = enemy.ship.type == flight::art::furnaceId ? FURNACE_OPEN_DURATION : STATION_TELEGRAPH_DURATION;
    const float progress = Clamp(1.f-enemy.telegraphTimer/duration,0.f,1.f);
    const bool carrier = enemy.ship.allegiance==ShipAllegiance::REBELLION;
    const Color colour = carrier ? Fade(SKYBLUE,.3f+progress*.6f) : Fade(ORANGE,.2f+progress*.55f);
    auto lane = [&](float offset) {
        const auto aim = flight::forward(enemy.pendingFireDirection+offset);
        for (int i=0; i<body.guns(); ++i) {
            const auto start = body.muzzle(i);
            const auto end = Vector2Add(start,Vector2Scale(body.shot(i,aim),enemy.ship.laserRange));
            DrawLineEx(start,end,(1.5f+progress*2.f)*COMBAT_SIZE_SCALE,colour);
        }
    };
    if (carrier) lane(0);
    else for (float offset : STATION_VOLLEY_OFFSETS) lane(offset);
}

void DrawMuzzleTelegraph(Vector2 muzzle, Vector2 forward, float remaining) {
    const float progress = std::clamp(1.0f - remaining / rift::telegraphDuration, 0.f, 1.f);
    Vector2 end = Vector2Add(muzzle, Vector2Scale(forward, (70.0f + progress * 40.0f) * COMBAT_SIZE_SCALE));
    Color telegraphColor = (Color){ 255, 90, 40, (unsigned char)(120 + progress * 135) };

    DrawLineEx(muzzle, end, (2.0f + progress * 2.0f) * COMBAT_SIZE_SCALE, telegraphColor);
    DrawCircleV(muzzle, (4.0f + progress * 3.0f) * COMBAT_SIZE_SCALE, Fade(ORANGE, 0.35f + progress * 0.45f));
}

void DrawSpawnPortal(float edgeX, float centerY, bool fromLeft, float progress, float pulse) {
    float alpha = (0.25f + progress * 0.7f) * pulse;
    float glowAlpha = alpha * 0.5f;
    float portalHeight = (55.0f + progress * 35.0f) * COMBAT_SIZE_SCALE;
    float halfH = portalHeight * 0.5f;
    float topY = centerY - halfH;
    float botY = centerY + halfH;

    Color coreColor = fromLeft ? (Color){ 200, 240, 255, 255 } : (Color){ 255, 220, 170, 255 };
    Color glowColor = fromLeft ? (Color){ 70, 150, 255, 255 } : (Color){ 255, 110, 50, 255 };

    float rimX = edgeX;
    float glowDepth = (30.0f + progress * 37.5f) * COMBAT_SIZE_SCALE;

    Rectangle glowRect = fromLeft
        ? Rectangle{ rimX, topY - 6.0f, glowDepth, portalHeight + 12.0f }
        : Rectangle{ rimX - glowDepth, topY - 6.0f, glowDepth, portalHeight + 12.0f };
    DrawRectangleGradientH(
        (int)glowRect.x, (int)glowRect.y, (int)glowRect.width, (int)glowRect.height,
        fromLeft ? Fade(glowColor, glowAlpha) : Fade(BLANK, 0.0f),
        fromLeft ? Fade(BLANK, 0.0f) : Fade(glowColor, glowAlpha)
    );

    float pipeWidth = (2.5f + progress * 2.0f) * COMBAT_SIZE_SCALE;
    Rectangle pipeRect = fromLeft
        ? Rectangle{ rimX, topY, pipeWidth, portalHeight }
        : Rectangle{ rimX - pipeWidth, topY, pipeWidth, portalHeight };
    DrawRectangleGradientV(
        (int)pipeRect.x, (int)pipeRect.y, (int)pipeRect.width, (int)pipeRect.height,
        Fade(coreColor, alpha * 0.55f),
        Fade(glowColor, alpha * 0.75f)
    );

    float seamX = fromLeft ? rimX + pipeWidth * 0.5f : rimX - pipeWidth * 0.5f;
    DrawLineEx({ seamX, topY }, { seamX, botY }, 1.0f + progress * 0.75f, Fade(WHITE, alpha * 0.95f));
}

static void DrawFinaleSpawnPortal(float centerX, float centerY, float progress, float pulse) {
    float alpha = (0.3f + progress * 0.65f) * pulse;
    float portalWidth = (120.0f + progress * 80.0f) * COMBAT_SIZE_SCALE;
    float portalHeight = (40.0f + progress * 25.0f) * COMBAT_SIZE_SCALE;
    float halfW = portalWidth * 0.5f;
    float halfH = portalHeight * 0.5f;

    Color coreColor = (Color){ 180, 220, 255, 255 };
    Color glowColor = (Color){ 90, 140, 220, 255 };

    Rectangle glowRect = { centerX - halfW - 10.0f, centerY - halfH - 14.0f, portalWidth + 20.0f, portalHeight + 28.0f };
    DrawRectangleRounded(glowRect, 0.35f, 8, Fade(glowColor, alpha * 0.35f));

    Rectangle coreRect = { centerX - halfW, centerY - halfH, portalWidth, portalHeight };
    DrawRectangleRounded(coreRect, 0.25f, 6, Fade(coreColor, alpha * 0.55f));
    DrawRectangleRoundedLines(coreRect, 0.25f, 6, Fade(WHITE, alpha * 0.85f));
}

static void DrawSpawnWarning(flight::View view) {
    if (!pendingSpawn.active) return;

    float progress = 1.0f - (pendingSpawn.timer / pendingSpawn.warningDuration);
    float pulse = 0.6f + 0.4f * sinf((float)GetTime() * 7.0f);

    if (pendingSpawn.spawnAtArenaCenter) {
        DrawFinaleSpawnPortal(gameWidth / 2.0f, pendingSpawn.spawnY, progress, pulse);
    } else {
        // Keep the warning on the incoming side even when the actual spawn
        // is outside the viewport. The fighter still starts beyond the map.
        const auto bounds = view.zoom > 1.f ? view : flight::arena;
        const float edgeX = bounds.origin.x + (pendingSpawn.spawnLeft ? 0.f : bounds.width());
        const float y = std::clamp(pendingSpawn.spawnY, bounds.origin.y + 60.f,
                                   bounds.origin.y + bounds.height() - 60.f);
        DrawSpawnPortal(edgeX, y, pendingSpawn.spawnLeft, progress, pulse);
        if (const int count = pendingSpawn.formation.count) {
            const bool boss = pendingSpawn.isBossSpawn;
            const char* label = boss && count == 1 ? FormationLeader()->callsign
                              : boss ? TextFormat("%s + %d",FormationLeader()->callsign,count-1)
                                     : TextFormat(campaign::raiderHuntActive() ? "%d RAIDERS" : "%d SHIPS",count);
            const Color tint = boss ? GOLD : Color{255,165,130,255};
            const int width = ArcadeWidth(label,21)+24;
            const int x = int(edgeX) + (pendingSpawn.spawnLeft ? 18 : -18-width);
            DrawRectangle(x,int(y)-18,width,36,{12,18,31,228});
            DrawRectangle(pendingSpawn.spawnLeft ? x : x+width-4,int(y)-18,4,36,tint);
            DrawArcadeText(label,x+12,int(y)-11,21,tint);
        }
    }

}

static void DrawFiringRunIndicator(const Enemy& enemy) {
    if (enemy.playstyle != EnemyPlaystyle::FIRING_RUN) return;
    if (enemy.commitTimer <= 0.0f) return;

    Vector2 forward = flight::forward(enemy.runHeading);
    Vector2 tail = Vector2Subtract(enemy.position, Vector2Scale(forward, 24.0f));
    Vector2 tip = Vector2Add(enemy.position, Vector2Scale(forward, 90.0f));
    DrawLineEx(tail, tip, 2.0f, Fade((Color){ 255, 160, 60, 255 }, 0.55f));
}

static void DrawPursueIndicator(const Enemy& enemy) {
    if (enemy.playstyle != EnemyPlaystyle::PURSUE) return;
    if (enemy.commitTimer <= 0.0f) return;

    DrawCircleLines((int)enemy.position.x, (int)enemy.position.y, enemy.radius + 6, Fade(RED, 0.45f));
}

void EnemyUpdateLoop(float deltaTime) {
    if (!enemiesOn || asteroidsMode) return;

    if (academy::active()) {
        if (academy::lesson == academy::Target && !CountActiveEnemies()) SpawnTrainingTarget();
    } else {
        if (debugging && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) SpawnEnemy();
        EnemySpawnTimer(deltaTime);
        if (GetWaveEvent() == WaveEvent::SalvageRush) salvageRush::update(deltaTime);
    }
    UpdatePendingSpawn(deltaTime);
    UpdatePickups(deltaTime);

    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy* enemy = &enemies[i];
        if (!enemy->active) continue;

        enemy->volleyCount = 0;
        enemy->beginStep(deltaTime);
        if (enemy->cargo) {
            salvageRush::fly(*enemy,deltaTime);
            continue;
        }
        const float previousDirection = enemy->direction;
        enemy->asteroidDodgeTime = std::max(0.f, enemy->asteroidDodgeTime - deltaTime);
        if (riftGear::active(riftGear::Kind::Cloak)) {
            enemy->telegraphTimer = 0;
            enemy->openingShotCharging = false;
        } else UpdateEnemyTelegraph(enemy, deltaTime);
        Vector2 beforeMovement = enemy->position;
        UpdateEnemyAI(enemy, deltaTime);
        riftGear::pullIntoWell(*enemy,deltaTime);
        enemy->finishStep(deltaTime,enemy->position,beforeMovement,previousDirection);
        if (ArcadeModelsEnabled() && !campaign::raiderHuntActive() && enemy->tier!=EnemyTier::DEATH_STAR)
            enemy->attitude.update(deltaTime,enemy->rotationRate,enemy->thrustIntensity*enemy->thrustBoost,
                                   enemy->volleyCount>0,enemy->wingSlide,enemy->direction);

        if (enemy->enteringScreen) {
            if (enemy->position.x >= 0.0f && enemy->position.x <= (float)gameWidth) {
                enemy->enteringScreen = false;
            }
        } else if (enemy->tier != EnemyTier::DEATH_STAR) {
            enemy->position = WrapPosition(enemy->position, gameWidth, gameHeight);
        }

        auto exhaust=FighterExhaust(enemy->position,enemy->pose().scale,*enemy);
        const bool flipped=enemy->ship.flipOnControl &&
            std::abs(std::remainder(enemy->direction-previousDirection,360.f))>120.f;
        exhaust.modelTrail=enemy->tier==EnemyTier::DEATH_STAR ? arcade3d::enabled() :
            arcade3d::recordTrail(enemy->ship.type,enemy->pose(),enemy->attitude,deltaTime,
                                  enemy->wraps(),{},flipped);
        EmitEngineExhaust(exhaust);
    }
    if (academy::lesson != academy::Target) CheckEnemyPlayerCollisions();
    CheckEnemyFleetCollisions();
    for (const auto& enemy : enemies) if (enemy.active) ReleaseVolleys(enemy);
}

void EnemyDrawAll(flight::View view) {
    DrawSpawnWarning(view);
    if (GetWaveEvent() == WaveEvent::SalvageRush) salvageRush::drawWarning(view);

    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy& enemy = enemies[i];
        if (!enemy.active) continue;

        if (enemyDebugging && enemy.aceSlot < 0 && !enemy.cargo) {
            DrawFiringRunIndicator(enemy);
            DrawPursueIndicator(enemy);
        }
        const auto body = enemy.pose();
        const auto texture = enemy.exposed() ? furnaceExposed : StyledShipTexture(enemy.ship.texture);
        auto draw = [&](const auto& copy) {
            if (enemy.cargo) {
                salvageRush::drawThrusters(enemy);
                if (!arcade3d::drawEnemy(enemy,copy)) salvageRush::draw(enemy);
                return;
            }
            if (enemy.aceSlot < 0) DrawEnemyTelegraph(enemy,copy);
            DrawCrossThrust(copy, enemy.wingSlide);
            if (!arcade3d::drawEnemy(enemy,copy))
                DrawFlightShip(texture,copy,enemy.spriteHeading(),enemy.hitFlashTimer);
            if (academy::lesson == academy::Target) {
                // Mark the rear of the right-facing drone on both sides of a wrap.
                const float x = copy.centre.x - flight::hull::bounds(copy).reach({-1,0}) - 16.f;
                const float y = copy.centre.y;
                for (float tip : {x, x - 13.f}) {
                    DrawLineEx({tip-8,y-8}, {tip,y}, 3.f, SKYBLUE);
                    DrawLineEx({tip-8,y+8}, {tip,y}, 3.f, SKYBLUE);
                }
            }
            // Keep the captain identifiable after the escorts break formation.
            const bool captain = LeadsFormation(enemy.tier);
            if (captain || campaign::raiderHuntActive()) {
                const float x = copy.centre.x;
                const float y = copy.centre.y - flight::hull::bounds(copy).reach({0,1}) - 17.f;
                const Color colour = captain ? GOLD : Color{255,90,97,255};
                DrawTriangle({x-6,y-7}, {x,y}, {x+6,y-7}, colour);
                if (captain) {
                    const char* callsign = FormationLeader()->callsign;
                    const int left=int(x)-ArcadeWidth(callsign,17)/2;
                    DrawArcadeText(callsign,left+1,int(y)-26,17,BLACK);
                    DrawArcadeText(callsign,left,int(y)-27,17,colour);
                }
            }
        };
        draw(body);
        if (enemy.wraps()) arena::wrappedCopies(body,draw,ArcadeModelsEnabled() &&
            !campaign::raiderHuntActive() ? std::max(body.radius()*1.65f,enemy.attitude.trail.extent()) : 0.f);

        if (!IsBossTier(enemy.tier) && enemy.maxHealth > rift::fighterStats(EnemyTier::GRUNT).hull + 0.5f) {
            const float healthRatio = fmaxf(0.0f, fminf(1.0f, enemy.health / enemy.maxHealth));
            constexpr int barWidth = int(36 * COMBAT_SIZE_SCALE);
            constexpr int barHeight = 5;
            const int x = int(enemy.position.x) - barWidth / 2;
            const int y = int(enemy.position.y - flight::hull::bounds(body).reach({0,1})) - 12;
            DrawRectangle(x, y, barWidth, barHeight, {30, 30, 30, 180});
            DrawRectangle(x, y, int(barWidth * healthRatio), barHeight, healthRatio > 0.5f ? MAROON : Color{200, 60, 40, 255});
        }
    }

    DrawPickups();
}
