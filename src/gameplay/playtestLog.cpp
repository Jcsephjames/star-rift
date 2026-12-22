#include "playtestLog.hpp"
#include "academy.hpp"
#include "globals.hpp"
#include "player.hpp"
#include "enemies.hpp"
#include "difficulty.hpp"
#include "runModifiers.hpp"
#include "runHistory.hpp"
#include "game.hpp"
#include "raiderHunt.hpp"
#include "bombs.hpp"
#include "savePaths.hpp"
#include "flightFrames.hpp"
#include "riftEquipment.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <locale>
#include <string_view>

#ifndef PLAYTEST_BUILD_ID
#define PLAYTEST_BUILD_ID "unversioned-" __DATE__ "-" __TIME__
#endif

namespace {
#if defined(STAR_RIFT_VITA) || defined(__vita__)
constexpr auto platform = "vita";
#elif defined(STAR_RIFT_KODI_BUILD)
constexpr auto platform = "libreelec";
#elif defined(__APPLE__)
constexpr auto platform = "macos";
#else
constexpr auto platform = "desktop";
#endif
constexpr unsigned campaignRowLimit = 20000;
std::ofstream logFile, frameFile;
std::string arcadePath;
unsigned primaryBolts = 0, primaryHits = 0;
float lastFrameTime = -1, nextFrameTime = 0;
unsigned sequence = 0, dropped = 0;
float nextSample = 0, nextFlush = 0;
const char* mode = "";
std::string startedUtc;
int lastCampaignOrder = -1;

struct State {
    float time;
    int wave;
    float hull, maxHull;
    bool boosting, braking;
    int score, scrap;
    Vector2 position, velocity;
    float heading, cooldown, boost, shieldHp;
    int ammo, enemies, progress, goal, escorts;
    int draftScrap = -1; // Empty CSV field in modes without drafts.
    float elapsedFrame = 0;
};
State lastState{};

State ArcadeState() {
    const bool hunt = campaign::raiderHuntActive();
    return {currentRun.time, !asteroidsMode && enemiesOn ? GetEnemyWave() : 0,
            player.life, player.maxHealth, player.isBoosting, player.isBraking,
            hunt ? currentRun.kills : currentRun.score, hunt ? campaign::raiderFlight().scrap : currentRun.totalScrap,
            player.position, Vector2Add(player.travelVelocity, player.velocity), player.direction,
            player.damageCooldown, player.ship.boostTimer,
            runMods.pickupShield + player.systems().shield, GetBombAmmo(),
            enemiesOn && !asteroidsMode ? CountActiveEnemies() : 0, 0, 0,
            hunt ? campaign::raiderFlight().liveWings() : 0,
            enemiesOn && !asteroidsMode ? currentRun.draftScrap : -1};
}

State CampaignState(const campaign::Flight& flight, bool braking) {
    return {flight.elapsed, flight.wave, float(flight.player.hp), float(flight.player.maxHp),
            flight.boosting, braking, flight.kills, flight.scrap, flight.player.pos,
            Vector2Add(flight.player.velocity, flight.player.recoil), flight.heading,
            flight.player.impactCooldown, flight.boost, float(flight.player.systems.shield), flight.rack.ammo,
            int(flight.enemies.size()), flight.progress, flight.goal, flight.liveWings()};
}

void Field(std::ostream& out, const char* value) {
    out << '"';
    for (; *value; ++value) {
        if (*value == '"') out << '"';
        out << *value;
    }
    out << '"';
}

// Keep distinct simulation ticks distinct late in a long run. Use the same
// round-trippable timestamp in both files, at normal precision for the rest.
void WriteTime(std::ostream& out, float seconds) {
    out << std::setprecision(std::numeric_limits<float>::max_digits10) << seconds << std::setprecision(6);
}

void WriteFrame(const State& state) {
    if (!frameFile.is_open() || state.time <= lastFrameTime) return;
    lastFrameTime = state.time;
    WriteTime(frameFile, state.time);
    frameFile << ',' << state.wave << ",0,";
    Field(frameFile, player.ship.name.c_str());
    frameFile << ',' << state.position.x << ',' << state.position.y
              << ',' << state.velocity.x << ',' << state.velocity.y
              << ',' << state.heading << ',' << state.hull << ',' << state.maxHull
              << ",-1,,," << state.boosting << ',' << state.braking << ',' << state.shieldHp << '\n';
    if (state.enemies > 0) {
        for (int slot = 0; slot < MAX_ENEMIES; ++slot) {
            const auto& enemy = enemies[slot];
            if (!enemy.active || !enemy.spawnId) continue;
            WriteTime(frameFile, state.time);
            frameFile << ',' << state.wave << ',' << enemy.spawnId << ',';
            Field(frameFile, enemy.ship.name.c_str());
            frameFile << ',' << enemy.position.x << ',' << enemy.position.y
                      << ',' << enemy.velocity.x << ',' << enemy.velocity.y
                      << ',' << enemy.direction << ',' << enemy.health << ',' << enemy.maxHealth
                      << ',' << slot << ',' << int(enemy.tier) << ',' << enemy.enteringScreen << ",,,\n";
        }
    }
    if (!frameFile) frameFile.close();
}

void CheckLog() {
    if (logFile) return;
    arcadePath.clear();
    logFile.close();
    if (frameFile.is_open()) frameFile.close();
}

void Row(const State& state, const char* event, const char* kind, const char* subject,
         float amount = 0, float raw = 0, float shield = 0, float context = 0,
         const PlaytestContact* contact = nullptr, bool essential = false, float resolvedDamage = -1,
         unsigned enemyId = 0) {
    if (!logFile.is_open()) return;
    if (!essential && arcadePath.empty() && sequence >= campaignRowLimit) {
        ++dropped;
        return;
    }
    WriteTime(logFile, state.time);
    logFile << ',' << state.wave << ',';
    Field(logFile, event); logFile << ','; Field(logFile, kind); logFile << ','; Field(logFile, subject);
    logFile << ',' << amount << ',' << raw << ',' << shield << ',' << context << ','
            << state.hull << ',' << state.maxHull << ',' << state.boosting << ',' << state.braking
            << ',' << state.score << ',' << state.scrap << ",5,";
    Field(logFile, PLAYTEST_BUILD_ID);
    logFile << ',' << state.position.x << ',' << state.position.y
            << ',' << state.velocity.x << ',' << state.velocity.y << ',' << state.heading
            << ',' << state.cooldown;
    if (contact) {
        logFile << ',' << contact->x << ',' << contact->y << ',' << contact->vx << ',' << contact->vy
                << ',' << contact->slot << ',' << contact->actualClosingSpeed << ',' << contact->gameApproachSpeed
                << ',' << contact->baseRam << ',' << contact->outgoingRam
                << ',' << contact->speedFactor << ',' << contact->incomingBase << ',' << contact->incomingFinal
                << ',' << contact->playerArc << ',' << contact->enemyArc;
    } else logFile << ",,,,,,,,,,,,,,";
    if (std::string_view(mode) == "campaign") logFile << ",,,,";
    else logFile << ',' << runMods.meleeDamageMult << ',' << runMods.collisionDamageMult
                 << ',' << runMods.meleeDamageTakenMult << ',' << runMods.meleeDamageReduction;
    logFile << ',' << startedUtc << ',' << platform << ',' << mode << ',' << ++sequence
            << ',' << state.boost << ',' << state.shieldHp << ',' << state.ammo << ',' << state.enemies
            << ',' << state.progress << ',' << state.goal << ',' << state.escorts << ','
            << state.elapsedFrame << ',';
    if (resolvedDamage >= 0) logFile << resolvedDamage;
    logFile << ',';
    if (state.draftScrap >= 0) logFile << state.draftScrap;
    if (!arcadePath.empty()) {
        logFile << ',';
        if (enemyId) logFile << enemyId;
    }
    logFile << '\n';
    CheckLog();
}

bool Open(const char* runMode) {
    FinishPlaytestLog("restart");
    arcadePath.clear();
#if defined(STAR_RIFT_VITA) || defined(__vita__)
    struct stat marker{};
    if (stat("ux0:data/StarRift/enable-playtest-logs", &marker) != 0 || !S_ISREG(marker.st_mode))
        return false;
#endif
    const std::string folder = std::string(savePaths::directory) + "playtest-logs";
    if (mkdir(folder.c_str(), 0777) != 0 && errno != EEXIST) return false;
    const auto now = std::chrono::system_clock::now();
    const auto stamp = std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count();
    const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
    const std::tm* utc = std::gmtime(&seconds);
    char iso[24]{}, date[24]{};
    if (!utc || !std::strftime(iso, sizeof iso, "%Y-%m-%dT%H:%M:%SZ", utc) ||
        !std::strftime(date, sizeof date, "%Y-%m-%d_%H%M%SZ", utc)) return false;
    const std::string prefix = folder + "/run-" + date + "-" + runMode + "-" + std::to_string(stamp);
    // Some device clocks have coarse resolution. Keep earlier runs if the clock repeats.
    std::string path = prefix + ".csv";
    struct stat existing{};
    const bool arcade = std::string_view(runMode) != "campaign" && std::string_view(runMode) != "raider_hunt";
    for (unsigned suffix = 1; stat(path.c_str(), &existing) == 0 ||
         (arcade && stat(flightFrames::fileName(path).c_str(), &existing) == 0); ++suffix)
        path = prefix + "-" + std::to_string(suffix) + ".csv";
    logFile.clear();
    logFile.imbue(std::locale::classic());
    logFile.open(path);
    if (!logFile) return false;
    mode = runMode;
    startedUtc = iso;
    sequence = dropped = 0;
    nextSample = 1;
    nextFlush = 0;
    lastCampaignOrder = -1;
    logFile << "time_s,wave,event,kind,subject,amount,raw,shield,context,hull,max_hull,boosting,braking,score,scrap,schema,build_id,player_x,player_y,player_vx,player_vy,heading_deg,damage_cooldown,object_x,object_y,object_vx,object_vy,object_slot,actual_closing_speed,game_approach_speed,base_ram,outgoing_ram,speed_factor,incoming_base,incoming_final,player_arc,enemy_arc,melee_mult,collision_mult,melee_taken_mult,melee_dr,started_utc,platform,mode,seq,boost_charge,shield_hp,bomb_ammo,active_enemies,goal_progress,goal,live_escorts,frame_s,resolved_damage,draft_scrap";
    if (arcade) {
        arcadePath = path;
        logFile << ",enemy_id";
        primaryBolts = primaryHits = 0;
        lastFrameTime = -1;
        nextFrameTime = flightFrames::interval;
        frameFile.clear();
        frameFile.imbue(std::locale::classic());
        frameFile.open(flightFrames::fileName(path));
        if (frameFile) frameFile << flightFrames::header << '\n';
    }
    logFile << '\n';
    return true;
}

void Sample(State state, float dt) {
    lastState = state;
    if (frameFile.is_open() && state.time >= nextFrameTime) {
        WriteFrame(state);
        nextFrameTime = (std::floor(state.time / flightFrames::interval) + 1) * flightFrames::interval;
    }
    if (state.time >= nextSample) {
        nextSample = state.time + 1;
        state.elapsedFrame = dt;
        Row(state, "state", "", "");
    }
    if (state.time >= nextFlush) {
        nextFlush = state.time + 2;
        logFile.flush();
        if (frameFile.is_open()) frameFile.flush();
        CheckLog();
    }
}

constexpr const char* campaignEvents[] = {
    "volley", "volley", "target_hit", "kill", "ship_destroyed", "blast", "bomb_detonated",
    "collect", "harvest", "rescue", "ship_hit", "objective_complete", "rift_transfer", "salvage",
    "relic_pickup", "cargo_pickup", "pylon_destroyed", "core_destroyed", "tailshot", "healing",
    "bomb_pickup", "wave_start", "scrap_pickup", "bomb_placed", "healing"
};
static_assert(std::size(campaignEvents) == size_t(campaign::Effect::DroneRepair) + 1);
constexpr const char* campaignDamage[] = {
    "other", "ram", "friendly_ram", "squadron_bomb", "enemy_bomb", "enemy_laser", "mothership_pulse",
    "creature_blast", "creature_contact"
};
static_assert(std::size(campaignDamage) == size_t(campaign::DamageSource::CreatureContact) + 1);
constexpr const char* orders[] = {"regroup", "attack", "defend", "follow", "mine", "auto"};
}

const std::string& PlaytestLogPath() { return arcadePath; }
void RecordPrimaryBolts(unsigned count) { primaryBolts += count; }
void RecordPrimaryHit() { ++primaryHits; }

void StartPlaytestLog() {
    if (!Open(campaign::raiderHuntActive() ? "raider_hunt" : asteroidsMode ? "asteroids" :
              wingLeaderChallenge ? "wing_leader" : "rift")) return;
    LogPlaytestEvent("run_start", mode, player.ship.name.c_str());
    LogPlaytestEvent("settings", "difficulty", GetDifficultyName(runDifficulty));
    LogPlaytestEvent("settings", "arena", "", gameWidth, gameHeight, yWrapping);
    LogPlaytestEvent("settings", "spawns", "", enemiesOn, asteroidsOn, 0, debugging);
    LogPlaytestEvent("settings", "player_stats", "", player.maxHealth, GetEffectiveDamage(),
                     GetEffectiveSpeed(), GetEffectiveShotCooldown());
    if (frameFile.is_open()) WriteFrame(ArcadeState());
    logFile.flush();
    CheckLog();
}

void FinishPlaytestLog(const char* outcome) {
    if (!logFile.is_open()) return;
    if (std::string_view(mode) != "campaign") lastState = ArcadeState();
    if (!arcadePath.empty()) {
        if (frameFile.is_open()) {
            WriteFrame(lastState);
            frameFile.close();
        }
        if (primaryBolts)
            Row(lastState, "accuracy", "primary", "bolts", float(primaryHits), float(primaryBolts));
        const riftGear::PerformanceRows items;
        for (int i = 0; i < items.count; ++i) {
            const auto slot = items.slot(i);
            const auto stats = riftGear::performance(slot);
            Row(lastState, "equipment_summary", riftGear::name(slot), slot.rank ? "fitted" : "earlier",
                float(stats.uses), float(stats.kills), stats.restored, float(stats.scrap));
        }
    }
    if (dropped) Row(lastState, "log_limit", "rows_omitted", "", float(dropped), 0, 0, 0, nullptr, true);
    Row(lastState, "run_end", outcome, "", 0, 0, 0, 0, nullptr, true);
    logFile.close();
    if (!logFile) arcadePath.clear();
}

void LogPlaytestEvent(const char* event, const char* kind, const char* subject, float amount, float raw,
                      float shield, float context, const PlaytestContact* contact) {
    if (!logFile.is_open()) return;
    Row(ArcadeState(), event, kind, subject, amount, raw, shield, context, contact, false, -1,
        contact ? contact->enemyId : 0);
    if (std::string_view(event) == "pause") {
        logFile.flush();
        if (frameFile.is_open()) frameFile.flush();
        CheckLog();
    }
}

void SamplePlaytestLog(float dt) {
    if (logFile.is_open()) Sample(ArcadeState(), dt);
}

void StartCampaignPlaytestLog(const campaign::Flight& flight, unsigned seed) {
    if (!Open("campaign")) return;
    const auto& op = flight.operation;
    const auto state = CampaignState(flight, false);
    lastState = state;
    Row(state, "run_start", mode, campaign::rosters[int(flight.factionId())].saveKey, flight.leadCraft().id);
    // Keep the complete 32-bit seed, which cannot always be represented by a float.
    Row(state, "settings", "seed", std::to_string(seed).c_str());
    Row(state, "settings", "operation", op.finale ? "assault" : op.defence ? "defence" :
        op.contested ? "contested" : op.retrieval ? "cargo" : "contract", op.mission, op.difficulty, op.region, op.area);
    Row(state, "settings", "round", campaign::rosters[int(flight.opponent())].saveKey, op.round);
    for (const auto& wing : flight.wings) {
        Row(state, "settings", "escort", campaign::roleName(wing.role), wing.berth, wing.craft, wing.training, wing.ship.maxHp);
        for (const auto module : wing.ship.systems.equipment.slots)
            if (module != campaign::Module::None) Row(state, "settings", "escort_module", campaign::moduleDef(module).name, wing.berth);
    }
    for (const auto module : flight.player.systems.equipment.slots)
        if (module != campaign::Module::None) Row(state, "settings", "commander_module", campaign::moduleDef(module).name);
    logFile.flush();
}

void LogCampaignPlaytestEvent(const campaign::Flight& flight, const char* event, const char* kind,
                              float amount, float raw, float shield, float context, const PlaytestContact* object) {
    if (!logFile.is_open()) return;
    lastState = CampaignState(flight, lastState.braking);
    Row(lastState, event, kind, "", amount, raw, shield, context, object);
    if (std::string_view(event) == "pause") logFile.flush();
}

void SampleCampaignPlaytestLog(const campaign::Flight& flight, bool braking, float dt) {
    if (!logFile.is_open()) return;
    const auto state = CampaignState(flight, braking);
    for (const auto& event : flight.events) {
        using campaign::Effect;
        const PlaytestContact object{event.pos.x, event.pos.y, event.incoming.x, event.incoming.y, event.berth};
        const char* kind = "";
        if (event.type == Effect::Damage || event.type == Effect::BombBlast || event.type == Effect::BombPlaced)
            kind = campaignDamage[int(event.source)];
        else if (event.type == Effect::Fire || event.type == Effect::EnemyFire)
            kind = event.type == Effect::Fire ? "squadron" : "enemy";
        else if (event.type == Effect::DroneRepair) kind = "repair_drones";
        else if (event.tractored) kind = "tractor";
        if (event.type == Effect::Damage)
            Row(state, "ship_hit", kind, "", event.hullLost, float(event.amount + event.absorbed),
                event.absorbed, 0, &object, false, event.amount);
        else Row(state, campaignEvents[int(event.type)], kind, "", event.amount, 0, event.absorbed,
                 float(event.kill), &object);
    }
    if (lastCampaignOrder != int(flight.order)) {
        lastCampaignOrder = int(flight.order);
        Row(state, "order", orders[lastCampaignOrder], "", flight.defendedSite);
    }
    Sample(state, dt);
}

static std::string ArcadeDeathCause(std::string_view kind, const char* source) {
    if (kind == "enemy_laser") return *source ? std::string(source) + " laser fire" : "Enemy laser fire";
    if (kind == "ship_collision") return *source ? std::string("Collision with ") + source : "Ship collision";
    if (kind == "asteroid_collision") return *source ? source : "Asteroid collision";
    if (kind == "enemy_bomb") return *source ? std::string(source) + " bomb" : "Enemy bomb";
    if (kind == "own_bomb") return "Your own bomb";
    return *source ? source : "Hull destroyed";
}

void ApplyLoggedDamage(const char* kind, const char* source, float raw, float mitigated,
                       float context, Vector2 asteroidNormal, unsigned sourceSpawnId) {
    // A second impact can be in the same collision pass as the winning shot.
    if (game.InVictorySequence()) return;
    float healthDamage = AbsorbShieldDamage(mitigated);
    if (healthDamage > 0)
        healthDamage = std::max(0.f, healthDamage - player.systems().absorb(int(std::ceil(healthDamage))));
    const float actual = std::min(std::max(player.life, 0.0f), healthDamage);
    if (actual > 0) {
        runMods.relentlessStacks = 0;
        runMods.relayCleanTime = 0;
        currentRun.combat.hullHit();
    }
    player.life -= healthDamage;
    if (actual > 0 && player.life <= 0 && !game.gameOver && !campaign::raiderHuntActive() && !academy::active()) {
        const auto cause = ArcadeDeathCause(kind, source);
        if (enemiesOn && !asteroidsMode) {
            const auto* boss = GetRiftEncounterStatus().boss;
            RecordRiftBossLoss(sourceSpawnId, boss ? boss->spawnId : 0, cause);
        }
        game.RecordDeathCause(cause, asteroidNormal);
    }
    if (logFile.is_open())
        Row(ArcadeState(), "player_hit", kind, source, actual, raw, mitigated - healthDamage,
            context, nullptr, false, healthDamage, sourceSpawnId);
}
