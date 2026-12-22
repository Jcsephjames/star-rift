#include "riftTraps.hpp"
#include "fusions/trojanBeacon.hpp"
#include "playtestLog.hpp"
#include "arcadeInput.hpp"
#include "raylib.h"
#include <vector>
#include <stdio.h>
#include <cstring>

#include "game.hpp"
#include "academy.hpp"
#include "classicRift.hpp"
#include "raiderHunt.hpp"
#include "raiderWings.hpp"
#include "vexDrones.hpp"
#include "gameCanvas.hpp"
#include "globals.hpp"
#include "bombs.hpp"

#include "asteroids.hpp"
#include "enemies.hpp"
#include "saveData.hpp"
#include "effects.hpp"
#include "laserManager.hpp"
#include "scrap.hpp"
#include "cardDraft.hpp"
#include "pauseMenu.hpp"
#include "runModifiers.hpp"
#include "metaProgression.hpp"
#include "arcadeLivery.hpp"
#include "arcadeCosmox.hpp"
#include "arcadeModels.hpp"
#include "engineExhaust.hpp"
#include "audio.hpp"
#include "runSummary.hpp"
#include "runHistory.hpp"
#include "riftEquipment.hpp"
#include "fusions/owner.hpp"
#include "riftDrones.hpp"
#include "riftInterceptors.hpp"
#include "riftMissiles.hpp"
#include "capturedTech.hpp"
#include "fusionChoice.hpp"
#include "captainGear.hpp"
#include "admiralGear.hpp"
#include <cmath>
#include <utility>

Game::Game(){
}
void Game::InitGame()
{
    FinishPlaytestLog("restart");
    ResetRiftBossHistory();
    // Initialize player
    InitEffects();
    arcade3d::resetDebris();
    InitScrapPickups();
    InitRunModifiers();
    const bool hunt = campaign::raiderHuntActive();
    if (hunt || asteroidsMode || wingLeaderChallenge) classicRiftFight = false;
    riftGear::reset((academy::active() || wingLeaderChallenge || riftGear::cardsEnabled) &&
                    !classicRiftFight && enemiesOn && !asteroidsMode && !hunt);
    riftGear::resetDrones();
    riftGear::resetInterceptors();
    riftGear::resetMissiles();
    ResetFlameTrail();
    riftGear::resetCaptainGear();
    riftGear::resetAdmiralGear();
    if (hunt) runMods.campaignHull = campaign::raiderFlight().player.maxHp;
    InitCardDraft();
    InitPauseMenu();
    if (!hunt && !academy::active()) InitRunSummarySnapshot();
    game.cardDraftOpen = false;
    game.runCreditsFinalized = academy::active();
    if (!hunt && !academy::active()) lastRunCredits = {};
    player.InitPlayer();
    InitBombs();
    
    // General game init
    gameOver = false;
    finalMoments = FinalMoments::Hidden;
    victory = false;
    const auto* look=arcadeCosmox::equipped(player.starshipType);
    launchSignalAt = !hunt && look && look->victory==1 ? GetTime() : -10;
    victoryScene = {};
    flagshipRepair = hullBeforeRepair = 0;
    endlessMode = false;
    victoryMessage[0] = '\0';
    deathCause.clear();
    deathElapsed = deathDuration;
    deathImpactNormal = {};
    deathTurnRate = 0.0f;
    returnToMainMenu = false;

    currentRun.score = 0;
    currentRun.kills = 0;
    currentRun.combat = {};
    currentRun.combat.enabled = enemiesOn && !asteroidsMode && !hunt && !academy::active();
    currentRun.totalScrap = 0;
    currentRun.draftScrap = 0;
    currentRun.time = 0.0f;

    if (asteroidsOn) {
        InitAsteroids();
    }
    const auto rival = hunt ? InitRaiderEnemies() : enemiesOn ? InitEnemies() : ShipAllegiance::NEUTRAL;
    backdrop.start(enemiesOn && !asteroidsMode && !hunt && !wingLeaderChallenge && !academy::active(),
                   static_cast<std::uint32_t>(static_cast<std::uint64_t>(GetTime()*1000)));
    if (academy::active()) {
        radio.Stop();
        return;
    }
    if (hunt) radio.StartCampaign(campaign::raiderFlight());
    else radio.Start(player.ship.allegiance, rival, asteroidsMode);
    StartPlaytestLog();
    if (hunt) LogPlaytestEvent("wave_start", "raider_hunt");
    else if (!asteroidsMode)
        LogPlaytestEvent("settings", "draft", riftGear::rack.enabled ? "equipment" : "classic");
    if (!asteroidsMode && enemiesOn) {
        for (int i = 0; i < MAX_ENEMIES; ++i) {
            const auto& enemy = enemies[i];
            if (!enemy.active) continue;
            PlaytestContact position{enemy.position.x, enemy.position.y,
                                     enemy.velocity.x, enemy.velocity.y, i};
            position.enemyId = enemy.spawnId;
            LogPlaytestEvent("enemy_spawn", "initial", enemy.ship.name.c_str(), enemy.health,
                             static_cast<int>(enemy.tier), 0, 0, &position);
        }
    }
}

static void ResolvePhaseExit() {
    const auto overlap = []() -> std::optional<HullContact> {
        if (enemiesOn && !asteroidsMode) {
            if (auto hit = FindPlayerEnemyOverlap()) return hit;
        }
        return asteroidsOn ? FindPlayerAsteroidOverlap() : std::nullopt;
    };
    auto hit = overlap();
    if (!hit) return;

    // Make room for the player without displacing or damaging the obstacles.
    const auto exit = hit->normal;
    const auto wrap = [](float value, float span) {
        const float wrapped = std::fmod(value, span);
        return wrapped < 0 ? wrapped + span : wrapped;
    };
    for (int pass = 0; hit && pass < 8; ++pass) {
        player.position = Vector2Add(player.position, Vector2Scale(hit->normal, hit->correction + 1.f));
        player.position.x = wrap(player.position.x, gameWidth);
        player.position.y = yWrapping ? wrap(player.position.y, gameHeight) : std::max(30.f, player.position.y);
        hit = overlap();
    }

    player.velocity = Vector2Add(player.velocity, Vector2Scale(exit, 220.f));
    const float damage = hit ? player.life + runMods.pickupShield + player.systems().shield
                             : player.maxHealth * .5f;
    ApplyLoggedDamage("phase_exit", "Phase ended inside an obstacle", damage, damage);
    TriggerPlayerHitShake(damage);
}

static bool UseEquipment(int index) {
    using namespace riftGear;
    const auto& slot = rack.slots[index];
    if (!Owner{rack}.start(index)) {
        LogPlaytestEvent("equipment_blocked", slot.left > 0 ? "active" : "cooldown", name(slot),
                         slot.rank, slot.recharge, 0, slot.left);
        return false;
    }
    LogPlaytestEvent("equipment_used", buttonLabel(slot.type), name(slot), slot.rank, slot.recharge, 0, slot.left);
    return true;
}

static void UpdateEquipment(float dt) {
    using namespace riftGear;
    const bool phasing = active(Kind::Phase);
    const Owner pilot{rack};
    const auto expired = pilot.advance(dt,player.life < player.maxHealth * .3f);
    if (phasing && !active(Kind::Phase)) {
        LogPlaytestEvent("equipment_expired", "timed", name(Kind::Phase));
        ResolvePhaseExit();
        if (player.life <= 0) return;
    }
    // Resolve the old activation once, before this frame's controls can
    // replace a projectile position or start another activation.
    if (expired.ended(Fusion::SingularityMine)) implodeSingularity();
    if (expired.ended(Fusion::TrojanBeacon)) DetonateTrojanBeacon();
    if (expired.ended(Fusion::RailCannon)) {
        if (active(Kind::Phase)) component(Kind::Sniper)->left = dt;
        else FireRailCannon(player.pose());
    }
    for (int i = 0; i < rack.count; ++i) {
        const auto& slot = rack.slots[i];
        if (slot.type == Kind::Mines || slot.type == Kind::Gravity) {
            if (pressed(slot.type) && UseEquipment(i)) deployTraps(slot.type == Kind::Gravity);
            continue;
        }
        if (!timedActive(slot.type) || !pressed(slot.type) || !UseEquipment(i)) continue;
        if (slot.type == Kind::Decoy) {
            const auto tail = Vector2Scale(player.pose().forward,player.radius + 32.f);
            rack.beacon = Vector2Subtract(player.position,tail);
            rack.beacon.x = std::fmod(rack.beacon.x + gameWidth,gameWidth);
            rack.beacon.y = std::fmod(rack.beacon.y + gameHeight,gameHeight);
            PlaySfx(SfxId::EMP_PULSE);
        } else PlaySfx(SfxId::UPGRADE_SELECT);
    }
    updateCaptainGear(dt);
    updateAdmiralGear(dt);
}
void Game::Update()
{
    float deltaTime = GetFrameTime();
    const bool hunt = campaign::raiderHuntActive();

    if (pauseMenuOpen) {
        UpdatePauseMenu();
        if (!pauseMenuOpen && !returnToMainMenu) LogPlaytestEvent("pause", "resumed");
        return;
    }

    if (gameOver) {
        if (academy::active()) {
            academy::updateResult(deltaTime);
            return;
        }
        arcade3d::updateDebris(deltaTime);
        UpdateEffects(deltaTime);
        if (DeathAnimating()) {
            UpdateEngineExhaust(deltaTime);
            UpdateDeathAnimation(deltaTime);
            return;
        }
        radio.Tick(deltaTime);
        if (!hunt) UpdateRunSummary();
        return;
    }
    if (!hunt && BeginArcadeDeath()) return;

    // B is reserved for the second active item in flight, even before pickup.
    const bool choiceOpen = riftGear::captureOpen() || riftGear::choice.open();
    if (PausePressed() || (academy::active() ? BackPressed() : choiceOpen ? IsKeyPressed(KEY_ESCAPE)
                                      : BackPressed(cardDraftOpen || !riftGear::rack.enabled))) {
        OpenPauseMenu();
        LogPlaytestEvent("pause", "opened");
        return;
    }

    if (InVictorySequence()) {
        UpdateVictorySequence(std::min(deltaTime, .1f), riftVictory::advancePressed(victoryScene));
        return;
    }

    // Pause temporarily covers a draft. Resuming must preserve the offered cards.
    if (cardDraftOpen) {
        UpdateCardDraft();
        UpdateEngineExhaust(deltaTime);
        return;
    }

    UpdateFlight(deltaTime, hunt);
    if (InVictorySequence()) {
        // Let the winning impact finish (e.g. a multi-ship bomb and its bonus)
        // before banking the single victory entry, still on the killing frame.
        FinalizeRunCredits();
        UpdateHighScores();
        LogPlaytestEvent("victory", "objective", victoryMessage);
    }
}

void Game::UpdateFlight(float deltaTime, bool hunt) {
    if (!hunt) arcade3d::updateDebris(deltaTime);
    const auto stopped = [&] { return gameOver || InVictorySequence() || (!hunt && BeginArcadeDeath()); };
    // Raider Hunt tracks physical impact grace per formation slot.
    player.damageCooldown = fmaxf(0.0f, player.damageCooldown - deltaTime);

    // GAME UPDATES
    TimerLogic(deltaTime);
    if (!hunt && !academy::active()) UpdateShipStats(deltaTime);
    UpdateMomentum(deltaTime);
    UpdateShipPassives(deltaTime);
    if (riftGear::rack.enabled) UpdateEquipment(deltaTime);
    else if (riftGear::rack.prototype.type) riftGear::updateCaptainGear(deltaTime);
    if (stopped() || player.life <= 0) return;
    UpdateOverhealShield(deltaTime);
    auto& systems = player.systems();
    systems.update(deltaTime);
    const float beforeRepair = player.life;
    systems.repair(deltaTime,player.life,player.maxHealth);
    if (player.life > beforeRepair)
        LogPlaytestEvent("healing", "ship_module", "Repair drones", player.life - beforeRepair);
    // Tick existing burns before impacts so a new pair gets the full two seconds.
    if (enemiesOn && !asteroidsMode && !hunt) UpdateFlashpoint(deltaTime);
    if (stopped()) return;
    // Advance last frame's bolts before checking contacts. This frame's
    // volleys will first be drawn at their mounts, including enemy fire.
    UpdateLasers(deltaTime);
    CheckLaserCollisions();
    if (stopped()) return;

    if (asteroidsOn){
        AsteroidUpdateLoop();
        if (stopped()) return;
    }
    if (enemiesOn) {
        EnemyUpdateLoop(deltaTime);
        if (stopped()) return;
    }
    if (asteroidsOn || enemiesOn) {
        UpdateEffects(deltaTime);
        UpdateScrapPickups(deltaTime);
        if (riftGear::rack.enabled) riftGear::updateDrones(deltaTime);
        if (hunt) campaign::vex::update(deltaTime);
    }

    if (stopped()) return;
    UpdateBombs(deltaTime);
    if (stopped()) return;

    // PLAYER UPDATE
    player.Update(deltaTime);
    if (stopped()) return;
    // Like the main guns, the sniper uses the final heading and muzzle position for this frame.
    if (riftGear::pressed(riftGear::Kind::Sniper) && !riftGear::active(riftGear::Kind::Phase) &&
        UseEquipment(riftGear::slotFor(riftGear::Kind::Sniper)))
        FireSniperLaser(player.pose());
    if (stopped()) return;
    if (hunt) campaign::updateRaiderWings(deltaTime);
    if (riftGear::rack.enabled) riftGear::updateInterceptors(deltaTime);
    if (riftGear::rack.enabled) riftGear::updateMissiles(deltaTime);
    if (riftGear::rack.enabled) {
        riftGear::updateMines(deltaTime);
        UpdateFlameTrail(deltaTime);
        if (stopped()) return;
    }

    UpdateEngineExhaust(deltaTime);
    if (!academy::active()) SamplePlaytestLog(deltaTime);

    // BACKGROUND UPDATE
    stars.Update(deltaTime);
    if (backdrop.active()) backdrop.update(GetEnemyWave(),deltaTime,GetRiftRival());

    if (academy::active()) {
        academy::update(deltaTime);
        return;
    }
    if (wingLeaderChallenge && player.life > 0 && GetEnemyWave() == RIFT_WING_WAVE && !IsBossEncounter()) {
        currentRun.combat.clearWave(currentRun.score);
        TriggerVictory("Wing leader defeated!");
        FinishPlaytestLog("victory");
        return;
    }

    if (!gameOver) {
        if (hunt && GetEnemyWave()>RAIDER_HUNT_WAVES)
            radio.UpdateVex(deltaTime,player.life/player.maxHealth,campaign::vex::status());
        else {
            const int wave = enemiesOn && !asteroidsMode && !endlessMode ? GetEnemyWave() : 0;
            const auto status = HasRiftCommander(wave) ? GetRiftEncounterStatus() : RiftEncounterStatus{};
            const bool signature = status.boss &&
                (status.boss->reversalReturning || status.boss->wingSlide.sliding());
            WingRadioState wing;
            if (wave == RIFT_WING_WAVE && status.captain) {
                wing.inCombat = status.boss && !status.boss->enteringScreen && status.boss->health > 0;
                wing.rivalry = LastRiftRivalry(GetRiftBossName(wave), status.captain->name);
            }
            radio.Update(deltaTime, player.life / player.maxHealth, wave, status.captain, signature, wing);
        }
        if (!hunt) {
            if (enemiesOn && !asteroidsMode && !wingLeaderChallenge) RecordBestRiftRound(GetEnemyWave());
            UpdateHighScores();
        }
    }
}

static void DrawDecoyBeacon(flight::View view) {
    using namespace riftGear;
    if (!active(Kind::Decoy) || player.life <= 0) return;
    const bool armed = fused(Fusion::TrojanBeacon);
    const Color signal = armed ? Color{255,115,77,255} : Color{64,242,255,255};
    constexpr float size = .5f * flight::hull::fighterSize;
    const float pulse = std::fmod(elapsed(Kind::Decoy)*1.6f,1.f);
    for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x) {
        const Vector2 p{rack.beacon.x + x*gameWidth,rack.beacon.y + y*gameHeight};
        if (!view.visible(p,armed ? bomb::blastRadius : 90)) continue;
        if (armed) trojanBeacon::drawSignal(Owner{rack},p);
        const float radius = size*.5f + 1.f + pulse*65.f;
        DrawRing(p,radius-1.5f,radius,0,360,48,Fade(signal,.55f*(1-pulse)));
        DrawUpgradeIcon(decoyId,p,size,signal);
    }
}

void Game::Draw() {
    const bool hunt = campaign::raiderHuntActive();

    const auto view = flight::arcadeView(player.position, GetShakeOffset());
    // Distant scenery stays outside the shake and the Vita follow camera.
    if (backdrop.active()) {
        stars.Draw(currentRun.time + std::max(0.f, victoryScene.elapsed));
        waveSky::draw(backdrop,player.ship.allegiance);
    }
    if (InVictorySequence()) {
        riftVictory::draw(victoryScene, hullBeforeRepair);
        BeginMode2D({{}, {}, 0.f, uiScale});
        if (pauseMenuOpen) DrawPauseMenu();
        else if (victoryScene.elapsed < riftVictory::reportAt) radio.Draw();
        EndMode2D();
        return;
    }
    BeginMode2D(view.camera());

    // BACKGROUND DRAW
    if (!backdrop.active()) stars.Draw();
    if constexpr (flight::arcadeZoom > 1.f) {
        // One Vita pixel, inside the actual map edges and behind the ships.
        DrawRectangleLinesEx({0, 0, gameWidth, gameHeight}, gameCanvas::divisor / view.zoom,
                             {74, 155, 245, 86});
    }

    if (riftGear::rack.enabled) {
        DrawFlameTrail(view);
        riftGear::drawTraps(view);
    }
    DrawAllEngineExhaust(view);

    if (asteroidsOn) {
        AsteroidDrawAll();
    }
    if (enemiesOn) {
        EnemyDrawAll(view);
    }
    if (asteroidsOn || enemiesOn) {
        DrawFalseWreck(view);
        if (!hunt) arcade3d::drawDebris();
        DrawEffects();
        DrawScrapPickups();
    }

    DrawBombs(view);
    DrawDecoyBeacon(view);
    if (academy::active()) academy::drawMarkers();
    if (hunt) campaign::vex::draw(view);

    // PLAYER DRAW
    if (hunt) campaign::drawRaiderWings(view);
    if (!hunt && launchSignalAt>=0 && !gameOver) {
        const double now = GetTime();
        const auto pose = player.pose();
        const auto tail = pose.world(pose.model.sprite.width * .5f, pose.model.sprite.height * .87f);
        if (const auto* look=arcadeCosmox::equipped(player.starshipType))
            arcadeLivery::drawLaunchFlare(tail, pose.forward, float(now - launchSignalAt), 55,look->victoryColor);
    }
    if (player.life > 0 || (!hunt && DeathAnimating() && deathElapsed < DeathBurstTime()))
        player.Draw(gameWidth, gameHeight);
    DrawBurningHulls(view);
    if (riftGear::rack.enabled) {
        riftGear::drawDrones();
        riftGear::drawInterceptors(view);
        riftGear::drawMissiles(view);
        if (player.life > 0.0f) {
            riftGear::drawCaptainGear();
            riftGear::drawAdmiralGear();
        }
    }
    if (!riftGear::rack.enabled && riftGear::rack.prototype.left>0) riftGear::drawCaptainGear();
    DrawLasers(view);

    EndMode2D();

    // OVERLAY DRAW
    BeginMode2D({{}, {}, 0.0f, uiScale});
    DrawGameOverlay(player, player.life/ player.maxHealth, player.ship.boostTimer / GetEffectiveBoostCapacity(), player.ship.boostStaller,
                    currentRun.score, currentRun.totalScrap, currentRun.time);

    if (hunt) campaign::drawRaiderWingHud();
    if (pauseMenuOpen) DrawPauseMenu();
    else if (academy::active()) academy::drawHud();
    else if (!hunt) DrawRunSummary();

    if (!academy::active() && !pauseMenuOpen && !cardDraftOpen && (!gameOver || hunt || (victory && !endlessMode))) radio.Draw();

    if (debugging){
        DrawText("Game Started!", 5, 5, 15, GREEN);
    }
    EndMode2D();
}

void Game::FinishHuntRadio(bool facingVex) {
    if (facingVex) radio.EndVex(victory);
    else radio.Stop();
}

void Game::RecordDeathCause(std::string cause, Vector2 asteroidNormal) {
    deathCause = std::move(cause);
    deathImpactNormal = asteroidNormal;
}

float Game::DeathBurstTime() const {
    return deathTurnRate != 0.0f ? 0.37f : 0.49f;
}

bool Game::BeginArcadeDeath() {
    if (player.life > 0.0f || gameOver) return false;
    if (academy::active()) {
        academy::fail();
        return true;
    }

    // Settle the run at the lethal hit, even if the player closes the game during the animation.
    gameOver = true;
    player.life = 0.0f;
    FinalizeRunCredits();
    UpdateHighScores();
    LogPlaytestEvent("death", "cause", deathCause.c_str());
    FinishPlaytestLog("death");
    if (currentRun.time > 0 && !PlaytestLogPath().empty()) finalMoments = FinalMoments::Ready;
    radio.Stop();

    deathElapsed = 0.0f;
    player.isBoosting = player.isBraking = false;
    player.velocity = Vector2Add(player.travelVelocity, player.velocity);
    player.travelVelocity = {};
    if (Vector2LengthSqr(deathImpactNormal) > 0.0f) {
        const auto forward = flight::forward(player.direction);
        const auto normal = Vector2Normalize(deathImpactNormal);
        const float turn = forward.x * normal.y - forward.y * normal.x;
        deathTurnRate = std::copysign(660.0f, turn);
        const Vector2 sideways = Vector2Scale({-normal.y, normal.x}, std::copysign(105.0f, turn));
        player.velocity = Vector2Add(Vector2Scale(player.velocity, 0.24f),
                                     Vector2Add(Vector2Scale(normal, 375.0f), sideways));
        const auto impact = Vector2Subtract(player.position, Vector2Scale(normal, player.pose().radius() * 0.7f));
        SpawnWreckSparks(WrapPosition(impact, gameWidth, gameHeight), normal);
    } else {
        SpawnWreckSparks(player.position);
    }
    return true;
}

void Game::UpdateDeathAnimation(float deltaTime) {
    const float previous = deathElapsed;
    deathElapsed = std::min(deathDuration, deathElapsed + deltaTime);
    const float burst = DeathBurstTime();
    if (previous < burst) {
        const float step = std::min(deathElapsed, burst) - previous;
        const float drag = deathTurnRate != 0.0f ? 4.8f : 10.0f;
        const auto drift = Vector2Scale(player.velocity, -std::expm1(-drag * step) / drag);
        player.position = WrapPosition(Vector2Add(player.position, drift), gameWidth, gameHeight);
        player.velocity = Vector2Scale(player.velocity, std::exp(-drag * step));
        player.direction = flight::turn(player.direction, deathTurnRate * step);

        if (deathElapsed >= burst) {
            arcade3d::breakApart(player.ship.type,player.pose(),player.velocity);
            SpawnPlayerDeathExplosion(player.position, player.pose().radius());
        } else if (int(previous / 0.09f) != int(deathElapsed / 0.09f)) {
            const auto tail = Vector2Subtract(player.position, Vector2Scale(flight::forward(player.direction), 14.0f));
            SpawnWreckSparks(WrapPosition(tail, gameWidth, gameHeight));
        }
    }
    if (!DeathAnimating()) {
        CaptureRunSummaryRecords();
        PlaySfx(SfxId::GAME_OVER);
    }
}

void Game::OnRiftFlagshipDefeated(ShipAllegiance fleet, float repair) {
    backdrop.defeatCarrier(fleet);
    if (GetEnemyWave() != RIFT_FINALE_WAVE) return;
    flagshipRepair = repair;
    TriggerVictory(TextFormat("%s has been destroyed!", GetRiftBossName(RIFT_FINALE_WAVE)));
}

void Game::UpdateVictorySequence(float dt, bool advance) {
    if (!InVictorySequence() || pauseMenuOpen) return;
    using namespace riftVictory;
    auto& scene = victoryScene;
    const float before = scene.elapsed;
    const bool confirmed = advance && scene.choosing();
    if (confirmed) scene.transition = 0;
    else if (scene.transition >= 0) scene.transition += dt;
    scene.elapsed = advance && before < reportAt ? reportAt : before + dt;
    const float step = scene.elapsed - before;
    radio.Tick(step);
    stars.Update(step);
    backdrop.update(GetEnemyWave(), step, GetRiftRival());
    if (before < flagshipCinematic::burstAt && scene.elapsed >= flagshipCinematic::burstAt &&
        scene.elapsed < reportAt) PlaySfx(SfxId::EXPLOSION_LARGE);
    if (before < reportAt && scene.elapsed >= reportAt) {
        const auto records = NewRiftRecords();
        PlaySfx(records.score || records.time ? SfxId::UPGRADE_SELECT : SfxId::MENU_CONFIRM);
    }
    if (scene.selected == Hangar) {
        // The winning hit already banked this run. Bring the ship home at
        // its current hull strength, without starting recovery or wave 21.
        if (confirmed) PlaySfx(SfxId::MENU_CONFIRM);
        if (!scene.active()) returnToMainMenu = true;
        return;
    }
    if (confirmed) {
        // No pending charges or stray shots from the old fleet can follow
        // the player into survival. Keep scrap, ammo and fitted equipment.
        InitEffects();
        arcade3d::resetDebris();
        InitLasers();
        ResetFlameTrail();
        riftGear::resetMissiles();
        ClearDeployedBombs();
        // The paused field resumes with the pilot after the countdown.
        asteroidSpawnTimer = 0;
        player.RecoverForSurvival();
        hullBeforeRepair = player.life;
        const float amount = GetEffectiveHealthPickupAmount(flagshipRepair);
        player.life = std::min(player.maxHealth, player.life + amount);
        const float healed = player.life - hullBeforeRepair;
        const float shield = GrantOverhealShield(amount - healed);
        LogPlaytestEvent("healing_pickup", "flagship", "Recovery", healed, amount, shield);
        PlaySfx(SfxId::HEALTH_PICKUP);
    }
    if (!scene.active()) {
        endlessMode = true;
        StartNextRiftCycle();
        backdrop.update(GetEnemyWave(), 0, GetRiftRival());
        RecordBestRiftRound(GetEnemyWave());
        LogPlaytestEvent("phase", "survival");
    }
}

void Game::TriggerVictory(const char* message)
{
    if (gameOver || victory || (player.life <= 0.0f && !campaign::raiderHuntActive())) return;

    if (message && message[0] != '\0') {
        strncpy(victoryMessage, message, sizeof(victoryMessage) - 1);
        victoryMessage[sizeof(victoryMessage) - 1] = '\0';
    } else {
        strncpy(victoryMessage, "The flagship has been destroyed!", sizeof(victoryMessage) - 1);
        victoryMessage[sizeof(victoryMessage) - 1] = '\0';
    }

    victory = true;
    radio.Win();
    if (enemiesOn && !asteroidsMode && !wingLeaderChallenge && !campaign::raiderHuntActive()) {
        victoryScene = {};
        victoryScene.elapsed = 0;
        player.isBoosting = player.isBraking = false;
        PlaySfx(SfxId::EXPLOSION_SMALL);
        return;
    }
    FinalizeRunCredits();
    PlaySfx(SfxId::EXPLOSION_LARGE);
    LogPlaytestEvent("victory", "objective", victoryMessage);
    CaptureRunSummaryRecords();
    FinishPlaytestLog("victory");
    gameOver = true;
}

void Game::TimerLogic(float deltaTime)
{
    currentRun.time += deltaTime;
    if (debugging) {
        if (time >= 10.0f) {
            printf("Game time: %.2f seconds\n", time);
        }
    }
}
