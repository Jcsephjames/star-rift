#include "academy.hpp"
#include "riftTraps.hpp"
#include "fusionCombat.hpp"
#include "factionPassives.hpp"
#include "engineExhaust.hpp"
#include "raiderHunt.hpp"
#include "raiderWings.hpp"
#include "campaignProfile.hpp"
#include "arcadeEquipment.hpp"
#include "equipmentCards.hpp"
#include "capturedTech.hpp"
#include "classicRift.hpp"
#include "fusionChoice.hpp"
#include "fusionDiscovery.hpp"
#include "captainGear.hpp"
#include "admiralGear.hpp"
#include "buildCards.hpp"
#include "riftDrones.hpp"
#include "riftInterceptors.hpp"
#include "riftMissiles.hpp"
#include "riftMelee.hpp"
#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include "asteroids.hpp"
#include "bombs.hpp"
#include "difficulty.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "globals.hpp"
#include "laserManager.hpp"
#include "metaProgression.hpp"
#include "pickups.hpp"
#include "playtestLog.hpp"
#include "flightFrames.hpp"
#include "runModifiers.hpp"
#include "runHistory.hpp"
#include "runSummary.hpp"
#include "scrap.hpp"
#include "unlocks.hpp"
#include "vexDrones.hpp"
#include "../tools/hangar/studies/hall/blackBox.hpp"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

// Exercise the live Game loop without opening a window or using wall time.
static double now;
static int key = KEY_NULL;
static int heldKey = KEY_NULL;
static int button = -1;
static Vector2 rightStick{};
static Vector2 mouse{-1,-1};
float GetFrameTime() { return 1.f/60; }
double GetTime() { return now; }
bool IsKeyPressed(int code) { return code==key; }
bool IsKeyDown(int code) { return code == heldKey; }
bool IsGamepadAvailable(int pad) { return pad==0 && button!=-1; }
bool IsGamepadButtonPressed(int pad,int code) { return pad==0 && code==button; }
bool IsGamepadButtonDown(int pad,int code) { return IsGamepadButtonPressed(pad,code); }
float GetGamepadAxisMovement(int,int axis) {
    return axis==GAMEPAD_AXIS_RIGHT_X ? rightStick.x : axis==GAMEPAD_AXIS_RIGHT_Y ? rightStick.y : 0;
}
bool IsMouseButtonPressed(int code) { return code==MOUSE_BUTTON_LEFT && mouse.x>=0; }
Vector2 GetMousePosition() { return Vector2Scale(mouse,uiScale); }
int GetMouseX() { return int(GetMousePosition().x); }
int GetMouseY() { return int(GetMousePosition().y); }

// Capture the coloured text passes without the black outlines or a graphics context.
struct DrawnText { std::string text; Vector2 position; float size; unsigned char alpha; };
static std::vector<DrawnText> drawnText;
void DrawTextEx(Font, const char* text, Vector2 pos, float size, float, Color tint) {
    if (tint.r || tint.g || tint.b) drawnText.push_back({text, pos, size, tint.a});
}

namespace {
using namespace campaign;
#include "raiderAsteroids.inl"
#include "raiderSquadrons.inl"

void frame(int pressed=KEY_NULL) {
    now+=GetFrameTime();
    key=pressed;
    game.Update();
    key=KEY_NULL;
}

// Fund one choice even if an earlier random card improved scrap yield.
void earnOneDraft() {
    const int needed = GetNextDraftScrapTarget() - currentRun.draftScrap;
    assert(needed > 0);
    AddScrap(int(std::ceil(needed / runMods.scrapMult)));
    assert(game.cardDraftOpen);
}

void checkScrapEconomy() {
    player.SetStarshipType(kestrel.id);
    enemiesOn = true;
    asteroidsMode = asteroidsOn = wingLeaderChallenge = false;
    game.InitGame();
    assert(!currentRun.totalScrap && !currentRun.draftScrap && GetNextUpgradeTotal() == 100);
    currentRun.time = 60.f;
    currentRun.score = 2500;
    runMods.scrapMult = 1.25f;
    AddScrap(0);
    AddScrap(-1);
    SpawnScrapPickup(player.position, 96, {}, "test", "salvage");
    UpdateScrapPickups(GetFrameTime());
    assert(currentRun.totalScrap == 120 && currentRun.draftScrap == 120 && game.cardDraftOpen);
    assert(GetNextUpgradeTotal() == 210);
    now += 1;
    frame(KEY_FIVE);
    assert(!game.cardDraftOpen && currentRun.totalScrap == 120 && currentRun.draftScrap == 20);
    assert(GetNextUpgradeTotal() == 210 && GetNextDraftScrapTarget() == 110);

    // Two pickups in the same frame cross two thresholds. Both cards must open.
    SpawnScrapPickup(player.position, 72, {}, "test", "second");
    SpawnScrapPickup(player.position, 96, {}, "test", "third");
    UpdateScrapPickups(GetFrameTime());
    assert(game.cardDraftOpen && currentRun.totalScrap == 330 && GetNextUpgradeTotal() == 330);
    now += 1;
    frame(KEY_FIVE);
    assert(game.cardDraftOpen && currentRun.draftScrap == 120 && GetNextUpgradeTotal() == 460);
    const auto before = CalculateRunCredits(currentRun, RunHistoryMode::RIFT, GetEnemyWave(), false);
    now += 1;
    frame(KEY_ONE);
    assert(!game.cardDraftOpen && currentRun.totalScrap == 330 && !currentRun.draftScrap);
    assert(currentRun.score == 2500 && GetNextUpgradeTotal() == 460);
    const int balance = playerCredits;
    player.life = 0;
    frame();
    assert(game.gameOver && playerCredits == balance + before.total());
    assert(lastRunCredits.scrap == 13 && lastRunCredits.score == 2);
    const auto* entry = GetRiftRunHistoryEntry(0);
    assert(entry && entry->scrap == 330 && entry->score == 2500 && entry->creditsEarned == before.total());
    game.InitGame();
    assert(!currentRun.totalScrap && !currentRun.draftScrap && GetNextUpgradeTotal() == 100);
    FinishPlaytestLog("test_end");
    std::puts("Scrap bonuses, carry-over, queued drafts and credits on death passed");
}

void checkCombatScoreLifecycle() {
    player.SetStarshipType(kestrel.id);
    enemiesOn = true;
    asteroidsMode = asteroidsOn = wingLeaderChallenge = false;
    game.InitGame();
    const auto& combat = currentRun.combat;
    assert(combat.enabled && combat.multiplier == 1 && !currentRun.score && !currentRun.kills);
    const auto& multikills = combat.totals[arcade::CombatScore::Multikill];
    const auto target = enemies[0];
    DamageEnemyWithBomb(enemies[0],100,false);
    assert(currentRun.kills == 1 && currentRun.score == 100 && !multikills.count);
    frame(KEY_P);
    frame(KEY_DOWN);
    frame(KEY_DOWN);
    frame(KEY_ENTER); // Score breakdown
    for (int i=0; i<150; ++i) frame();
    frame(KEY_ESCAPE);
    assert(game.pauseMenuOpen && !game.returnToMainMenu && currentRun.time == 0);
    frame(KEY_P);
    AddScrap(GetNextDraftScrapTarget());
    for (int i=0; i<150; ++i) frame();
    assert(game.cardDraftOpen && currentRun.time == 0);
    frame(KEY_FIVE);
    assert(!game.cardDraftOpen);
    DamageEnemyWithBomb(enemies[1],100,false);
    assert(currentRun.kills == 2 && currentRun.score == 400 && multikills.count == 1);
    enemySpawnTimer = -10;
    for (int i=0; i<122; ++i) frame();
    enemies[0] = target;
    DamageEnemyWithBomb(enemies[0],100,false);
    assert(currentRun.kills == 3 && currentRun.score == 600 && multikills.count == 1 && combat.multiplier == 2);
    game.InitGame();
    assert(combat.multiplier == 1 && combat.peak == 1 && !currentRun.score && !currentRun.kills);
    DamageEnemyWithBomb(enemies[0],100,false);
    assert(currentRun.score == 100 && combat.multiplier == 1 && !multikills.count);
    FinishPlaytestLog("test_end");
    std::puts("Combat score, pause and draft clocks, multikill expiry and restart passed");
}

void checkKillPopups() {
    game.InitGame();
    InitEffects();
    auto& enemy = enemies[0];
    enemy.position = {800,400};
    enemy.direction = 90;
    const Laser shot(enemy.position,{1,0},600,{5,10},1000,800);
    HitEnemyWithLaser(enemy,shot,0);
    assert(currentRun.score == 300 && currentRun.combat.multiplier == 2);
    enemies[1].position = {gameWidth-5.f,10};
    DamageEnemyWithBomb(enemies[1],1000,false);
    assert(currentRun.combat.multiplier == 3);
    currentRun.combat.hullHit();
    UpdateFloatingTexts(.2f);
    drawnText.clear();
    DrawFloatingTexts();
    // Each kill keeps the rate it paid, even after the next bonus and hull hit.
    assert(drawnText.size() == 4);
    assert(drawnText[0].text == "BLASTED! +100" && drawnText[1].text == "×1");
    assert(drawnText[2].text == "DESTROYED! +100" && drawnText[3].text == "×2");
    for (int i : {0,2}) {
        const auto& label = drawnText[i];
        const auto& rate = drawnText[i+1];
        const float end = label.position.x + ArcadeWidth(label.text.c_str(),label.size);
        assert(rate.position.x > end && rate.position.x < end + 10);
        assert(rate.size < label.size && rate.alpha == label.alpha && rate.alpha < 255);
        assert(std::abs(rate.position.y + rate.size/2 - label.position.y - label.size/2) <= 1);
        const float right = rate.position.x + ArcadeWidth(rate.text.c_str(),rate.size);
        if (!i) {
            assert(std::abs((label.position.x + right)/2 - 800) <= 1);
            assert(label.position.y > 330 && label.position.y + label.size < 400);
        } else {
            assert(right <= gameWidth && label.position.y > 10 && label.position.y < 50);
        }
    }
    UpdateFloatingTexts(1);
    SpawnShipKillText({500,400},rift::Kill::Ram,500);
    drawnText.clear();
    DrawFloatingTexts();
    assert(drawnText.size() == 2 && drawnText[0].text == "RAMMED! +100" && drawnText[1].text == "×5");
    UpdateFloatingTexts(1);
    SpawnShipKillText({500,400},rift::Kill::Ram);
    SpawnHealingText({300,300},5);
    drawnText.clear();
    DrawFloatingTexts();
    assert(drawnText.size() == 2 && drawnText[0].text == "RAMMED!" && drawnText[1].text == "+5 HP");
    FinishPlaytestLog("test_end");
    std::puts("Kill popup location, multiplier, fade and slot reuse passed");
}

void checkWingLeaderDraftRepair() {
    auto pick = [](int keyCode) {
        const int before = runMods.acquiredCount;
        earnOneDraft();
        now += 1;
        frame(keyCode);
        assert(!game.cardDraftOpen && runMods.acquiredCount == before + 1);
        return runMods.acquired[before].upgradeId;
    };

    player.SetStarshipType(kestrel.id);
    asteroidsMode = asteroidsOn = false;
    enemiesOn = true;
    for (bool equipment : {false, true}) {
        riftGear::cardsEnabled = equipment;
        wingLeaderChallenge = true;
        game.InitGame();
        // Wing Leader always uses equipment and leaves the pilot's Rift preference intact.
        assert(riftGear::rack.enabled && riftGear::cardsEnabled == equipment);
        const float oldMax = player.maxHealth;
        player.life = 50;
        assert(pick(KEY_ONE) != 0);
        const float hullAfterUpgrade = 50 + std::max(0.f, player.maxHealth - oldMax);
        assert(std::abs(player.life - (hullAfterUpgrade + .25f * player.maxHealth)) < .001f);

        player.life = player.maxHealth - 2;
        assert(pick(KEY_ONE) != 0 && player.life == player.maxHealth);
        player.life = 30;
        assert(pick(KEY_FIVE) == 0 && player.life == player.maxHealth);

        wingLeaderChallenge = false;
        game.InitGame();
        assert(riftGear::rack.enabled == equipment);
        const float riftMax = player.maxHealth;
        player.life = 50;
        assert(pick(KEY_ONE) != 0);
        assert(std::abs(player.life - 50.f - std::max(0.f, player.maxHealth - riftMax)) < .001f);
    }
    FinishPlaytestLog("test_end");
    std::puts("Wing Leader equipment, draft repair, hull cap and Full Repair passed for both saved preferences");
}

void fitDebriefEquipment() {
    using namespace riftGear;
    assert(ApplyRunUpgrade(id(Kind::Repair),UpgradeRarity::COMMON));
    assert(ApplyRunUpgrade(id(Kind::Sniper),UpgradeRarity::COMMON));
}

// Earn real per-item totals. The repair pulse is capped by the missing hull.
void earnDebriefStats() {
    using namespace riftGear;
    tick(cooldown(Kind::Sniper));
    player.life = player.maxHealth - 3;
    updateDrones(GetFrameTime());
    assert(player.life == player.maxHealth);
    for (auto& enemy : enemies) enemy = {};
    auto& target = enemies[0];
    target.active = true;
    target.ship = TieFighterShip;
    target.tier = EnemyTier::GRUNT;
    target.health = target.maxHealth = 1;
    target.position = Vector2Add(player.position,Vector2Scale(player.pose().forward,200));
    target.radius = target.pose().radius();
    assert(activate(slotFor(Kind::Sniper)));
    FireSniperLaser(player.pose());
    assert(!target.active);
}

void checkDebriefStats(int shots) {
    using namespace riftGear;
    assert(game.IsRunSummaryReady() && rack.count == 2);
    const auto repair = performance(rack.slots[0]), sniper = performance(rack.slots[1]);
    assert(repair.restored == 3 * shots && !repair.kills);
    assert(sniper.kills == shots && sniper.uses == shots && !sniper.restored);
}

void checkRiftVictory(bool returnHome) {
    enemiesOn = riftGear::cardsEnabled = true;
    asteroidsMode = asteroidsOn = wingLeaderChallenge = false;
    player.SetStarshipType(sootMoth.id);
    InitRunHistory();
    highScoreQuickPlay = 600;
    game.InitGame();
    fitDebriefEquipment();
    earnDebriefStats();
    // Move the real wave scheduler through the earlier encounters. Keep the
    // flagship alive for a lethal Flashpoint tick before this frame's volleys.
    for (int i=0; i<1200 && !(GetEnemyWave()==20 && GetRiftEncounterStatus().boss); ++i) {
        for (auto& enemy : enemies) enemy.active = false;
        EnemyUpdateLoop(.5f);
    }
    assert(GetEnemyWave()==20 && GetRiftEncounterStatus().boss);
    for (auto& enemy : enemies) if (enemy.active && enemy.tier==EnemyTier::DEATH_STAR) {
        enemy.health = 1;
        enemy.flashpoint.ignite();
        enemy.flashpoint.untilTick = .01;
    }
    const int balance = playerCredits, wins = riftVictories;
    currentRun.time = 573.f;
    currentRun.score = 150000;
    player.life = 12;
    frame();
    assert(game.victory && game.InVictorySequence() && !game.endlessMode && !game.gameOver);
    assert(NewRiftRecords().score && !NewRiftRecords().time);
    const auto* record = GetRiftRunHistoryEntry(0);
    assert(game.runCreditsFinalized && record && record->wave==20 && record->victory);
    assert(record->bossHistory.bosses.size() == 4);
    assert(record->bossHistory.bosses.back().name == GetRiftBossName(20));
    assert(record->bossHistory.bosses.back().defeated == 1);
    const int payout = lastRunCredits.total();
    assert(record->score==currentRun.score && record->creditsEarned==payout && playerCredits==balance+payout);
    const float stopped = currentRun.time, cooldown = riftGear::rack.slots[0].recharge;
    frame(KEY_P);
    frame(KEY_ENTER); // Resume from pause without advancing the cinematic.
    assert(!game.pauseMenuOpen);
    frame(KEY_ENTER);
    assert(player.life==12 && game.InVictorySequence());
    frame(KEY_ENTER); // A double tap on the skip must not accept Survival.
    for (int i=0; i<660; ++i) frame();
    mouse = {210,375}; // A click in the score panel is not a choice.
    frame();
    mouse = {-1,-1};
    assert(GetEnemyWave()==20 && player.life==12 && !game.endlessMode && !game.returnToMainMenu);
    assert(currentRun.time==stopped && riftGear::rack.slots[0].recharge==cooldown);
    if (returnHome) {
        button = GAMEPAD_BUTTON_LEFT_FACE_RIGHT;
        frame();
        button = -1;
        frame(KEY_P);
        frame(KEY_ENTER); // Resume with Return to hangar still highlighted.
        assert(!game.pauseMenuOpen && !game.returnToMainMenu);
        frame(KEY_ENTER);
        for (int i=0; i<30 && !game.returnToMainMenu; ++i) frame();
        assert(game.returnToMainMenu && game.victory && !game.endlessMode && !game.InVictorySequence());
        assert(player.life==12 && GetEnemyWave()==20 && currentRun.time==stopped);
        FinalizeRunCredits(); // Same exit path as the live Arcade loop.
        assert(GetRunHistoryCount(RunHistoryMode::RIFT)==1 && record->victory && record->wave==20);
        assert(playerCredits==balance+payout && riftVictories==wins+1);
        FinishPlaytestLog("victory");
        std::puts("Victory report waits for a choice and banks one wave 20 win with the damaged hull");
        return;
    }
    button = GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
    frame();
    button = -1;
    assert(player.life==player.maxHealth && GetEnemyWave()==20);
    for (int i=0; i<178; ++i) frame();
    assert(game.InVictorySequence() && !game.endlessMode);
    for (int i=0; i<4 && game.InVictorySequence(); ++i) frame();
    assert(game.endlessMode && GetEnemyWave()==21 && GetWaveTimeRemaining()==15.f);
    assert(currentRun.time==stopped && riftGear::rack.slots[0].recharge==cooldown);
    assert(GetRiftEnemyDamageMultiplier()==2 && riftGear::rack.count==2);
    earnDebriefStats(); // Survival adds to the same totals. Recovery is not a drone repair.
    player.life = 0;
    frame();
    assert(game.gameOver && GetRunHistoryCount(RunHistoryMode::RIFT)==1);
    assert(record->wave==21 && record->victory && playerCredits==balance+payout && riftVictories==wins+1);
    for (int i=0; i<70 && !game.IsRunSummaryReady(); ++i) frame();
    checkDebriefStats(2);
    now += 1;
    // An endless death belongs to this recording even though the win was banked.
    assert(game.finalMoments == Game::FinalMoments::Ready);
    frame(KEY_RIGHT);
    frame(KEY_RIGHT);
    frame(KEY_ENTER);
    assert(game.finalMoments == Game::FinalMoments::Requested && !game.returnToMainMenu);
    game.finalMoments = Game::FinalMoments::Ready;
    frame(KEY_R);
    assert(game.finalMoments == Game::FinalMoments::Hidden);
    assert(!game.InVictorySequence() && !game.victory && !game.endlessMode && GetEnemyWave()==1);
    assert(!riftGear::rack.count);
    fitDebriefEquipment();
    for (const auto& stats : riftGear::rack.stats)
        assert(!stats.kills && !stats.restored && !stats.uses && !stats.scrap);
    FinishPlaytestLog("test_end");
    std::puts("Flagship payout, personal best, pause, skip, recovery and wave 21 handoff passed");
}

void checkArcadeChallengeModes() {
    player.SetStarshipType(kestrel.id);
    asteroidsMode = asteroidsOn = false;
    wingLeaderChallenge = enemiesOn = true;
    runDifficulty = RiftDifficulty::RIFT;
    ApplyDifficultySpawnSettings();
    game.InitGame();
    const int normalBest = GetBestRiftRound(), normalVictories = riftVictories;
    assert(GetEnemyWave() == WING_LEADER_CHALLENGE_SQUAD_WAVE && CountActiveEnemies() == 0);
    assert(!IsAsteroidFieldWave());
    for (int i = 0; i < 120 && CountActiveEnemies() == 0; ++i) frame();
    assert(CountActiveEnemies() >= 4 && CountActiveEnemies() <= 6);
    for (int i = 0; i < 1950 && GetEnemyWave() != RIFT_WING_WAVE; ++i) {
        for (auto& enemy : enemies) enemy.active = false;
        frame();
    }
    assert(GetEnemyWave() == RIFT_WING_WAVE && GetRiftEncounterStatus().bossIncoming);
    for (int i = 0; i < 240 && !GetRiftEncounterStatus().boss; ++i) frame();
    const auto* ace = GetRiftEncounterStatus().boss;
    assert(ace && ace->tier == EnemyTier::WING_LEADER && ace->maxHealth == 360);
    for (auto& enemy : enemies) {
        if (enemy.active && enemy.tier == EnemyTier::WING_LEADER) DamageEnemyWithBomb(enemy, 10000, false);
    }
    frame();
    assert(game.gameOver && game.victory && !game.endlessMode);
    assert(game.finalMoments == Game::FinalMoments::Hidden);
    assert(GetBestRiftRound() == normalBest && riftVictories == normalVictories);
    const auto* challenge = GetRiftRunHistoryEntry(0);
    assert(challenge && challenge->wingLeaderChallenge && challenge->victory && challenge->wave == 2);
    assert(challenge->bossHistory.bosses.size() == 1 && challenge->bossHistory.bosses[0].name == ace->ship.name);
    assert(challenge->bossHistory.bosses[0].defeated == 1 && challenge->bossHistory.causeOfDeath.empty());
    assert(challenge->score == currentRun.score && challenge->peakMultiplier == currentRun.combat.peak);
    assert(currentRun.combat.totals[arcade::CombatScore::Untouchable].count == 2);
    game.InitGame();
    assert(!game.gameOver && GetEnemyWave() == WING_LEADER_CHALLENGE_SQUAD_WAVE);

    wingLeaderChallenge = enemiesOn = false;
    asteroidsMode = asteroidsOn = true;
    ApplyDifficultySpawnSettings();
    game.InitGame();
    for (auto& rock : asteroids) rock = {};
    assert(!currentRun.combat.enabled && !currentRun.kills);
    assert(GetAsteroidPressureTier() == 1);
    AsteroidSpawnTimer(.7f);
    assert(CountActiveAsteroids() == 0);
    currentRun.time = 250;
    AsteroidSpawnTimer(.7f);
    assert(GetAsteroidPressureTier() == 11 && CountActiveAsteroids() == 1);
    for (auto& rock : asteroids) {
        if (!rock.active) continue;
        assert(rock.health > 35.f * rock.size);
        assert(Vector2Length(rock.velocity) >= 299.f);
        rock = {};
    }
    currentRun.time = 80.125f;
    for (int i = 0; i < ASTEROIDS_SPRINT_CLEARS + 1; ++i) {
        const int slot = AddAsteroidAt({300, 300}, {}, SMALL, 0.f);
        assert(slot >= 0);
        DamageAsteroidWithBomb(slot, 1000);
        if (i < ASTEROIDS_SPRINT_CLEARS - 1) assert(GetAsteroids100TimeMs() == 0);
        if (i == ASTEROIDS_SPRINT_CLEARS - 1) currentRun.time += 1.f;
    }
    assert(GetAsteroids100TimeMs() == 80125 && GetAsteroids100Best(runDifficulty) == 80125);
    assert(GetAsteroidsCleared() == 101 && !game.gameOver && !game.victory);
    currentRun.time = 301;
    currentRun.score = 5100;
    AddScrap(120);
    assert(!game.cardDraftOpen && !currentRun.draftScrap && currentRun.totalScrap == 120);
    frame();
    assert(!game.gameOver);
    const int secured = asteroidsVictories;
    player.life = 0;
    frame();
    assert(game.gameOver && asteroidsVictories == secured + 1);
    assert(GetAsteroidsRunHistoryEntry(0)->sprintTimeMs == 80125);
    assert(GetAsteroidsRunHistoryEntry(0)->scrap == 120 && lastRunCredits.scrap == 30 && !lastRunCredits.score);
    game.InitGame();
    assert(GetAsteroids100TimeMs() == 0 && GetAsteroids100Best(runDifficulty) == 80125);
    std::puts("Wing Leader Challenge and escalating Asteroids sprint passed");
}

void checkArcadeDeathAnimations() {
    player.SetStarshipType(kestrel.id);
    riftGear::cardsEnabled = true;
    wingLeaderChallenge = false;
    for (bool asteroidHit : {false, true}) {
        asteroidsMode = asteroidsOn = asteroidHit;
        enemiesOn = !asteroidHit;
        game.InitGame();
        assert(!game.IsRunSummaryReady());
        if (!asteroidHit) {
            fitDebriefEquipment();
            earnDebriefStats();
        }
        currentRun.time = 20.0f;
        player.life = 1.0f;
        player.isBoosting = true;
        player.travelVelocity = {420.0f, 0.0f};
        const Vector2 origin = player.position;
        if (asteroidHit) {
            for (auto& rock : asteroids) rock = {};
            assert(AddAsteroidAt(Vector2Add(origin, {35.0f, 0.0f}), {}, LARGE, 0.0f) >= 0);
        } else {
            activeLasers.emplace_back(Vector2Add(origin, {0.0f, -25.0f}), Vector2{0.0f, 1.0f},
                                      800.0f, Vector2{5.0f, 16.0f}, 50, 300.0f, true);
        }
        frame();
        assert(game.gameOver && !game.IsRunSummaryReady() && game.runCreditsFinalized);
        assert(player.life == 0.0f && !player.isBoosting);
        assert(game.deathCause == (asteroidHit ? "Large asteroid" : "Enemy laser fire"));
        const float stoppedTime = currentRun.time;
        const int stoppedCredits = playerCredits;
        const float speedAtHit = Vector2Length(player.velocity);
        for (int i = 0; i < 12; ++i) frame(KEY_M);
        assert(!game.returnToMainMenu && !game.IsRunSummaryReady());
        assert(Vector2Length(player.velocity) < speedAtHit * 0.5f);
        if (asteroidHit) {
            assert(player.position.x < origin.x - 10.0f && player.direction != 0.0f);
        } else {
            assert(player.position.x > origin.x + 10.0f && player.direction == 0.0f);
        }

        for (int i = 12; i < 65; ++i) frame();
        assert(!game.IsRunSummaryReady());
        const Vector2 wreck = player.position;
        frame();
        if (!game.IsRunSummaryReady()) frame(); // Account for float rounding at 66 frames.
        assert(game.IsRunSummaryReady() && currentRun.time == stoppedTime && playerCredits == stoppedCredits);
        assert(game.finalMoments == Game::FinalMoments::Ready && std::filesystem::exists(PlaytestLogPath()));
        now += .5;
        if (!asteroidHit) {
            assert(!game.victory && GetEnemyWave()==1);
            checkDebriefStats(1);
            frame(KEY_RIGHT);
            frame(KEY_ENTER); // Open and close the score breakdown before watching.
            frame(KEY_ESCAPE);
            button = GAMEPAD_BUTTON_LEFT_FACE_RIGHT;
            frame();
            button = GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
            frame();
            button = -1;
        } else {
            mouse = {uiWidth * .5f, 600}; // Middle action when scoring is disabled.
            frame();
            mouse = {-1, -1};
        }
        assert(game.finalMoments == Game::FinalMoments::Requested && !game.returnToMainMenu);
        passage::BlackBox viewer;
        assert(viewer.openDeath(PlaytestLogPath()));
        assert(viewer.direct && viewer.record.file == PlaytestLogPath());
        assert(viewer.clip && viewer.tab == passage::BlackBox::Impact && viewer.speed == .25f);
        assert(viewer.cursor == viewer.start && viewer.start == viewer.end - 8);
        assert(std::abs(viewer.end - stoppedTime) < .001f);
        viewer.advance(4);
        assert(viewer.cursor == viewer.start + 1);
        // Never fall back to a previous death if this recording disappears.
        assert(!viewer.openDeath(PlaytestLogPath() + ".missing") && viewer.record.path.empty());
        game.finalMoments = Game::FinalMoments::Unavailable;
        frame(KEY_ENTER);
        assert(game.finalMoments == Game::FinalMoments::Unavailable && !game.returnToMainMenu);
        assert(currentRun.time == stoppedTime && playerCredits == stoppedCredits);
        assert(Vector2Distance(wreck, player.position) == 0.0f);
        frame(KEY_M);
        assert(game.returnToMainMenu);
    }
    game.InitGame();
    assert(!game.gameOver && !game.IsRunSummaryReady() && player.life > 0.0f);
    FinishPlaytestLog("test_end");
    std::puts("Arcade laser slowdown, asteroid tumble, and 1.1-second debrief delay passed");
}

#include "arcadeEquipment.inl"
#include "equipmentInputs.inl"
#include "buildCombat.inl"
#include "buildBombs.inl"
#include "riftDrones.inl"
#include "riftMelee.inl"
#include "captainGear.inl"
#include "outcastPassive.inl"
#include "flashpoint.inl"
#include "flightRecording.inl"
#include "playingDead.inl"
#include "admiralGear.inl"
#include "capturedTech.inl"
#include "fusionCombat.inl"
#include "fusionChoice.inl"
#include "academy.inl"

void checkInterceptorDeployment() {
    using namespace riftGear;
    cardsEnabled = true;
    asteroidsMode = false;
    enemiesOn = true;
    asteroidsOn = false;
    for (int type : {kestrel.id, shrike.id, blackDraft.id}) {
        player.SetStarshipType(type);
        game.InitGame();
        bool offered = false;
        for (int i = 0; i < draftItemCount(player.ship); ++i) {
            AddScrap(GetNextDraftScrapTarget());
            assert(game.cardDraftOpen);
            now += 1;
            frame(KEY_FOUR);
            assert(!game.cardDraftOpen);
            if (runMods.acquired[runMods.acquiredCount - 1].upgradeId == interceptorId) {
                assert(level(Kind::Interceptors) && !offered);
                offered = true;
            }
            reset(true); // Keep the draft bag cycling with all slots free.
        }
        assert(offered);
        assert(ApplyRunUpgrade(interceptorId, UpgradeRarity::COMMON));
        assert(level(Kind::Interceptors) == 1 && binding(Kind::Interceptors) == 0);
        player.position = {gameWidth * .5f, gameHeight * .8f};
        for (auto& enemy : enemies) enemy.active = false;
        const float leftLane = gameWidth * .40f, rightLane = gameWidth * .60f;
        const auto nearby = [](float lane) {
            return interceptorTarget({lane,0},{player.position,{},player.radius});
        };
        frame(KEY_ONE);
        assert(active(Kind::Interceptors) && activeLasers.empty());
        assert(nearby(leftLane).position.y == player.position.y); // Still offscreen.
        auto& target = enemies[0];
        target = {};
        target.active = true;
        target.position = {leftLane,350};
        target.velocity = {};
        target.health = 100;
        // The stationary target isolates the reinforcement flight and firing runs.
        for (int i = 0; i < 45; ++i) updateInterceptors(GetFrameTime());
        const auto left = nearby(leftLane), right = nearby(rightLane);
        assert(left.position.y > 0 && left.position.y < 150 && left.position.x < gameWidth*.5f);
        assert(right.position.y > 0 && right.position.y < 150 && right.position.x > gameWidth*.5f);
        player.position = {gameWidth * .95f,gameHeight * .95f};
        for (int i = 0; i < 45; ++i) updateInterceptors(GetFrameTime());
        assert(nearby(leftLane).position.y > left.position.y);
        assert(nearby(rightLane).position.x < player.position.x);
        for (int i = 0; i < 90 && activeLasers.empty(); ++i) updateInterceptors(GetFrameTime());
        assert(std::any_of(activeLasers.begin(),activeLasers.end(),[](const Laser& bolt) {
            return !bolt.fromEnemy && bolt.sourceName == name(Kind::Interceptors);
        }));

        const auto victim = nearby(leftLane).position;
        const int hull = type == kestrel.id ? quickDraft.hull : type == blackDraft.id ? sootMoth.hull : jackdaw.hull;
        const auto shoot = [&](int damage) {
            InitLasers();
            activeLasers.emplace_back(Vector2{victim.x,victim.y-80},Vector2{0,1},650,
                                      Vector2{3,10},damage,160,true);
            UpdateLasers(.23f);
            CheckLaserCollisions();
            assert(activeLasers.empty());
        };
        shoot(hull-1);
        assert(Vector2DistanceSqr(nearby(leftLane).position,victim) < 1.f);
        shoot(1);
        assert(Vector2DistanceSqr(nearby(leftLane).position,victim) > 1.f);
        updateInterceptors(GetFrameTime());
        assert(Vector2DistanceSqr(nearby(leftLane).position,victim) > 1.f);
        tick(remaining(Kind::Interceptors));
        assert(!active(Kind::Interceptors) && !activate(0));
        tick(cooldown(Kind::Interceptors));
        assert(activate(0));
        game.InitGame();
        assert(!level(Kind::Interceptors) && activeLasers.empty());
    }
    std::puts("Reinforcement faction drafts, top entry, independent attack runs, hull damage and cooldown passed");
}

void checkPlayerDodges() {
    for (int mode=0;mode<3;++mode) {
        const bool hunt=mode==2;
        asteroidsMode=mode==1;
        enemiesOn=!asteroidsMode;
        player.SetStarshipType(blackDraft.id);
        if (hunt) startRaiderHunt(Profile{});
        else game.InitGame();
        auto step=[](Vector2 stick,int held=GAMEPAD_BUTTON_UNKNOWN){
            rightStick=stick;
            button=held;
            UpdateMenuStick();
            player.Update(GetFrameTime());
        };
        player.direction=135;
        step({},GAMEPAD_BUTTON_LEFT_TRIGGER_1);
        assert(player.isBoosting && !player.isBraking);
        const auto start=player.position;
        const auto downLeft=flight::forward(225);
        for (int n=0;n<30;++n)step(downLeft);
        assert(Vector2Distance(player.position,Vector2Add(start,Vector2Scale(downLeft,90)))<.01f);
        assert(player.direction==135);
        for (int n=0;n<40;++n)step(downLeft); // No repeat after cooldown.
        step({},GAMEPAD_BUTTON_RIGHT_TRIGGER_1);
        assert(player.isBraking && !player.isBoosting);
        const auto rear=flight::forward(315);
        for(int n=0;n<30;++n)step(rear);
        assert(std::abs(player.direction-315)<.001f);
        assert(Vector2DotProduct(player.travelVelocity,rear)>0);
        button=-1;
        rightStick={};
        UpdateMenuStick();
        if(hunt) endRaiderHunt(true);
    }
}

void checkFleet() {
    int tested=0;
    for (int f=0; f<playableFactionCount; ++f) {
        Profile p;
        p.faction=Faction(f);
        p.pilots[0].wins=4;
        for (int i=0; i<craftCountFor(p.faction); ++i) {
            ++tested;
            const auto& craft=craftFor(p.faction,i);
            auto& lead=p.berths[0];
            lead={i,commander,Role::Escort,{1,2,3,1,0,3},{Module::Laser,Module::Shield}};
            auto& escort=p.berths[1];
            escort={i,0,Role::Wing,lead.upgrades,lead.loadout};
            assert(lead.loadout.valid(craft,lead.upgrades));
            startRaiderHunt(p);
            assert(raiderHuntActive() && player.starshipType==craft.id && shipStyle==ShipStyle::Modern);
            assert(GetEnemyWave()==1 && enemiesOn && asteroidsOn && !asteroidsMode);
            assert(player.maxHealth==lead.upgrades.maxHull(craft) && player.life==player.maxHealth);
            assert(GetEffectiveDamage()==lead.upgrades.power(craft));
            assert(GetEffectiveSpeed()==craft.stats.speed*lead.upgrades.speedScale());
            assert(player.ship.maxBoost==lead.upgrades.boostCapacity(craft));
            assert(GetBombAmmo()==lead.upgrades.capacity(craft));
            auto& sortie=raiderFlight();
            assert(raiderWingCount()==1);
            auto& wing=sortie.wings.front();
            auto& ship=wing.ship;
            assert(ship.hp==escort.upgrades.maxHull(craft,2) && wing.training==2);
            assert(wing.rack.capacity==escort.upgrades.capacity(craft));
            assert(raiderTarget(ship.pos).position.x==ship.pos.x);
            player.timeSinceLastShot=1;
            player.position={1,500};
            player.direction=270;
            player.Update(GetFrameTime());
            assert(player.position.x>gameWidth-10);
            assert(activeLasers.size()==std::size_t(player.pose().guns()+1));
            assert(activeLasers.back().damage==sortie.player.systems.extraDamage);
            ApplyLoggedDamage("test","",30,30);
            assert(!sortie.player.systems.shield && player.life==player.maxHealth-5);
            ApplyRunUpgrade(24,UpgradeRarity::EPIC);
            assert(player.maxHealth==lead.upgrades.maxHull(craft)+20);

            // A bolt passing through a wing's hull is consumed exactly once.
            InitLasers();
            activeLasers.emplace_back(Vector2{ship.pos.x,ship.pos.y-100},Vector2{0,1},600,
                                      Vector2{5,10},20,800,true);
            UpdateLasers(.35f);
            CheckLaserCollisions();
            assert(activeLasers.empty() && ship.systems.shield==5 && ship.hp==ship.maxHp);
            ship.hit=0;
            damageRaiderWings(ship.pos,140,500);
            assert(raiderWingCount()==0);
            const auto result=endRaiderHunt(true);
            assert(result.disabled==1 && !result.bankedScrap() && !result.credits());
            assert(escort.craft==i && !p.pilots[0].recovering && escort.loadout.has(Module::Shield));
            assert(!raiderHuntActive() && !runMods.campaignHull && runMods.acquiredCount==0);
        }
    }
    std::printf("Lead and escort upgrades passed on %d hulls\n",tested);
}

void checkDrones() {
    Profile p;
    p.berths[0].loadout={Module::Laser,Module::Tractor,Module::Shield,Module::Drones};
    p.berths[1].loadout={Module::Drones,Module::Drones};
    startRaiderHunt(p);
    auto& lead=raiderFlight().player;
    auto& wing=raiderFlight().wings.front().ship;
    ApplyRunUpgrade(24,UpgradeRarity::EPIC);
    player.life=player.maxHealth-4.5f;
    wing.hp-=10;
    lead.systems.droneTime=wing.systems.droneTime=ShipSystems::repairSeconds-2*GetFrameTime();
    frame();
    assert(player.life==player.maxHealth-4.5f && wing.hp==wing.maxHp-10);
    frame();
    assert(player.life==player.maxHealth-.5f && wing.hp==wing.maxHp-2);
    assert(lead.systems.repairFlash>0 && wing.systems.repairFlash>0);
    endRaiderHunt(true);
}

void checkVexSalvage() {
    startRaiderHunt(Profile{});
    auto& boss=enemies[0];
    boss={};
    boss.active=boss.enteringScreen=true;
    boss.ship=*GetShipForType(jackdaw.id);
    boss.tier=EnemyTier::FALCON;
    boss.radius=boss.pose().radius();
    boss.position={400,400};
    boss.health=boss.maxHealth=650;
    vex::launch(boss);
    const auto& bay=vex::status();
    const auto& a=bay.drones[0];
    const auto& b=bay.drones[1];
    auto tick=[](int frames) { while (frames-- > 0) vex::update(GetFrameTime()); };
    tick(5);
    assert(boss.bombs.ammo==1 && !bay.deployed);
    boss.enteringScreen=false;
    SpawnScrapPickup({490,400},20,{},"test","");
    SpawnScrapPickup({400,500},44,{},"test","");
    tick(60);
    assert(bay.deployed && a.cargo==20 && b.cargo==44 && !bay.scrapUsed);
    assert(!NearestScrapPickup(boss.position,gameWidth) && !currentRun.draftScrap && !raiderFlight().scrap);
    boss.health=640;
    tick(1);
    assert(boss.health==650 && bay.repaired==10 && bay.scrapUsed==20);
    boss.health=400;
    tick(120);
    assert(boss.health==460 && bay.repaired==70 && bay.scrapUsed==64);
    const auto repairs=endRaiderHunt(true);
    assert(repairs.captainRepaired==70);

    startRaiderHunt(Profile{});
    boss={};
    boss.ship=*GetShipForType(jackdaw.id);
    boss.tier=EnemyTier::FALCON;
    boss.radius=boss.pose().radius();
    boss.active=true;
    boss.position={25,300};
    boss.health=400;
    boss.maxHealth=650;
    vex::launch(boss);
    SpawnScrapPickup(player.position,10,{},"test","");
    tick(1);
    UpdateScrapPickups(GetFrameTime());
    assert(raiderFlight().scrap==10 && currentRun.draftScrap==10);
    SpawnScrapPickup({gameWidth-100.f,300},30,{},"test","");
    for (int i=0;i<30 && !a.cargo;++i) tick(1);
    assert(a.cargo==30 && !b.cargo && !bay.repaired && a.position.x>gameWidth-120);
    const auto intercept=a.position;
    activeLasers.emplace_back(Vector2{intercept.x,intercept.y-60},Vector2{0,1},600,
                              Vector2{5,10},20,800,false);
    UpdateLasers(.18f);
    CheckLaserCollisions();
    const auto* cargo=NearestScrapPickup(intercept,1);
    assert(activeLasers.empty() && !a.hp && !a.cargo && bay.lost==1);
    assert(cargo && cargo->amount==30 && !currentRun.kills && currentRun.draftScrap==10);
    assert(vex::touchesDrone(b.position,1));
    vex::blastDrones(b.position,1,20);
    tick(120);
    assert(!b.hp && bay.lost==2 && !bay.repaired && !bay.scrapUsed);
    player.position=intercept;
    UpdateScrapPickups(GetFrameTime());
    assert(raiderFlight().scrap==40 && currentRun.draftScrap==40);
    const auto result=endRaiderHunt(true);
    assert(result.dronesDestroyed==2 && !bay.deployed && !bay.lost);
}

void checkCargoAndDraft() {
    Profile p;
    p.berths[0].loadout.slots[0]=Module::Salvage;
    p.berths[1].loadout.slots[3]=Module::Tractor;
    startRaiderHunt(p);
    auto& fleet=raiderFlight();
    auto& wing=fleet.wings.front();
    wing.ship.pos={45,300};
    wing.ship.hp-=15;
    --wing.rack.ammo;
    const Vector2 acrossSeam{gameWidth-100.f,300};
    SpawnHealthPickup(acrossSeam,10,{});
    SpawnBomberPickup(YWingShip,acrossSeam);
    SpawnScrapPickup(acrossSeam,20,{},"test","");
    UpdatePickups(.01f);
    UpdateBombs(.01f);
    UpdateScrapPickups(.01f);
    assert(wing.ship.hp==wing.ship.maxHp-5 && wing.rack.ammo==wing.rack.capacity);
    assert(fleet.scrap==20);
    for (int i=0;i<4;++i) SpawnScrapPickup(player.position,20,{},"test","");
    UpdateScrapPickups(.01f);
    assert(currentRun.draftScrap==120 && fleet.scrap==120 && game.cardDraftOpen);
    frame(KEY_P);
    assert(game.pauseMenuOpen && game.cardDraftOpen);
    frame(KEY_P);
    now+=1;
    frame(KEY_ONE);
    assert(!game.cardDraftOpen && !currentRun.draftScrap && fleet.scrap==120);
    assert(GetNextDraftScrapTarget()==110 && runMods.acquiredCount==1 && currentRun.time==0);
    player.life=0;
    assert(!updateRaiderOutcome(.01f) && game.gameOver && !game.victory);
    assert(updateRaiderOutcome(2));
    auto loss=endRaiderHunt(false);
    assert(!loss.won && !loss.aborted && loss.bankedScrap()==60 && loss.drafts==1);
    p.bankRaiderHunt(loss);
    assert(p.scrap==60 && !p.credits && !p.map.rounds && !p.sorties);

    startRaiderHunt(p);
    assert(!raiderFlight().scrap && !currentRun.draftScrap && GetNextDraftScrapTarget()==100);
    frame(KEY_P);
    frame(KEY_UP);
    frame(KEY_ENTER);
    frame(KEY_DOWN);
    frame(KEY_ENTER);
    assert(game.returnToMainMenu && updateRaiderOutcome(.01f));
    const auto aborted=endRaiderHunt(true);
    assert(aborted.aborted && !game.returnToMainMenu && !aborted.credits());
}

void checkWingTraining() {
    // Compare the same pilot and hull on a crossing pass. A veteran should
    // aim farther ahead and get a second shot off sooner than a rookie.
    auto pass=[](int wins) {
        Profile p;
        p.pilots[0].wins=wins;
        startRaiderHunt(p);
        auto& wing=raiderFlight().wings.front();
        auto& enemy=enemies[0];
        enemy={};
        enemy.active=true;
        enemy.ship=TieFighterShip;
        enemy.position={500,300};
        enemy.velocity={80,0};
        player.position={610,620};
        player.direction=0;
        wing.ship.pos={500,600};
        wing.ship.dir=Vector2Normalize({.10f,-1});
        wing.ship.charge=1;
        wing.boost=0;
        updateRaiderWings(.001f);
        assert(!activeLasers.empty());
        const float lead=activeLasers.front().direction.x;
        InitLasers();
        int ticks=0;
        while (activeLasers.empty() && ++ticks<60) updateRaiderWings(GetFrameTime());
        assert(!activeLasers.empty());
        endRaiderHunt(true);
        return std::pair{lead,ticks};
    };
    const auto rookie=pass(0), veteran=pass(6);
    assert(rookie.first<veteran.first && rookie.second>veteran.second);
    assert(veteran.second>=14);
}

void checkHuntCover() {
    startRaiderHunt(Profile{});
    auto& wing=raiderFlight().wings.front();
    auto& enemy=enemies[0];
    enemy={};
    enemy.active=true;
    enemy.ship=TieFighterShip;
    enemy.position={500,300};
    player.position={610,620};
    player.direction=180;
    wing.ship.pos={500,600};
    wing.ship.dir={0,-1};
    wing.ship.charge=1;
    wing.boost=0;
    // No banking a volley or chasing distant enemies behind the lead.
    updateRaiderWings(.001f);
    assert(activeLasers.empty() && wing.ship.charge==0);
    player.direction=0;
    updateRaiderWings(.001f);
    assert(activeLasers.empty() && wing.ship.charge>0);
    // A close threat remains eligible even when the lead turns away.
    player.position={610,375};
    player.direction=180;
    wing.ship.charge=1;
    updateRaiderWings(.001f);
    assert(!activeLasers.empty());

    // A ram still earns a kill, but never creates a repair under the hull.
    enemy.health=enemy.maxHealth=10;
    enemy.healthDrop=5;
    RamRaiderEnemy(enemy,15);
    assert(currentRun.kills==1 && !currentRun.score && !currentRun.combat.enabled &&
           !NearestRepairPickup(enemy.position,100));
    endRaiderHunt(true);
}

void checkHuntContacts() {
    // Meet head-on across the wrap seam, even during gunfire protection.
    Profile p;
    p.berths[1].loadout={Module::Shield};
    startRaiderHunt(p);
    auto& wing=raiderFlight().wings.front();
    auto& ship=wing.ship;
    wing.boost=0;
    player.position={gameWidth-6.f,350};
    player.direction=90;
    player.travelVelocity={350,0};
    player.damageCooldown=ship.hit=.6f;
    ship.pos={6,350};
    ship.dir={-1,0};
    updateRaiderWings(.001f);
    assert(player.velocity.x<0 && ship.recoil.x>0);
    assert(player.life==player.maxHealth-12 && player.damageCooldown==.6f);
    assert(ship.systems.shield==ship.systems.maxShield-12 && ship.hp==ship.maxHp);
    assert(Vector2Length(ContactOffset(player.position,ship.pos))>12);
    // Recreate the same overlap without first moving clear.
    player.position={gameWidth-6.f,350};
    ship.pos={6,350};
    ship.recoil=player.velocity={};
    updateRaiderWings(.001f);
    assert(player.life==player.maxHealth-12 && ship.systems.shield==ship.systems.maxShield-12);
    assert(player.velocity.x==0 && ship.recoil.x==0);
    endRaiderHunt(true);

    // A gentle catch-up separates the ships without taking hull or shield.
    startRaiderHunt(p);
    auto& follower=raiderFlight().wings.front();
    follower.boost=0;
    player.position={500,350};
    player.direction=90;
    follower.ship.pos={512,350};
    follower.ship.dir={1,0};
    player.travelVelocity={craftFor(p.faction,follower.craft).stats.speed*WORLD_TRAVEL_SPEED_SCALE+30,0};
    updateRaiderWings(.001f);
    assert(Vector2Distance(player.position,follower.ship.pos)>13);
    assert(player.life==player.maxHealth && follower.ship.systems.shield==follower.ship.systems.maxShield);
    endRaiderHunt(true);

    // Escorts collide with one another, independently of the lead ship.
    p.berths[1].loadout={};
    p.berths[2]={1,1};
    p.pilots[1].hired=true;
    startRaiderHunt(p);
    auto& left=raiderFlight().wings[0];
    auto& right=raiderFlight().wings[1];
    left.boost=right.boost=0;
    left.ship.pos={300,300};
    left.ship.dir={1,0};
    right.ship.pos={312,300};
    right.ship.dir={-1,0};
    updateRaiderWings(.001f);
    assert(left.ship.recoil.x<0 && right.ship.recoil.x>0);
    assert(left.ship.hp<left.ship.maxHp && right.ship.hp<right.ship.maxHp);
    assert(player.life==player.maxHealth);
    endRaiderHunt(true);

    // A raider and an escort both pay for a ram after a laser hit.
    startRaiderHunt(Profile{});
    auto& pilot=raiderFlight().wings.front();
    auto& enemy=enemies[0];
    enemy={};
    enemy.active=true;
    enemy.ship=TieFighterShip;
    enemy.health=enemy.maxHealth=200;
    enemy.position={312,300};
    enemy.velocity={-240,0};
    enemy.direction=270;
    pilot.boost=0;
    pilot.ship.hit=.6f;
    pilot.ship.pos={300,300};
    pilot.ship.dir={1,0};
    updateRaiderWings(.001f);
    assert(enemy.health<enemy.maxHealth && pilot.ship.hp<pilot.ship.maxHp);
    assert(pilot.ship.hit>0 && pilot.ship.recoil.x<0 && enemy.contactRecoil.x>0);

    // The same rule applies to the lead when a second raider collides.
    player.position={500,300};
    player.direction=90;
    player.damageCooldown=.6f;
    player.travelVelocity={240,0};
    auto& second=enemies[1];
    second={};
    second.active=true;
    second.ship=TieFighterShip;
    second.health=second.maxHealth=200;
    second.position={512,300};
    second.direction=270;
    second.formationTime=.5f;
    EnemyUpdateLoop(.001f);
    assert(player.life<player.maxHealth && second.health<second.maxHealth && player.damageCooldown==.6f);
    // Hit a different ship inside the impact grace period. Protection should
    // prevent free damage to this fresh target as well as a second hull hit.
    const auto hpAfterImpact=player.life;
    second.active=false;
    auto& third=enemies[2];
    third=second;
    third.active=true;
    third.touchingPlayer=false;
    third.health=third.maxHealth;
    third.collisionDamageCooldown=0;
    third.contactRecoil={};
    player.position={500,300};
    player.velocity={};
    third.position={512,300};
    EnemyUpdateLoop(.001f);
    assert(player.life==hpAfterImpact && third.health==third.maxHealth && player.velocity.x<0);
    endRaiderHunt(true);
}

void checkEncounter() {
    Profile p;
    p.faction=Faction::Outcasts;
    p.berths[2]={2,1};
    p.berths[3]={3,2};
    p.pilots[1].hired=p.pilots[2].hired=true;
    startRaiderHunt(p);
    assert(raiderWingCount()==3);
    bool warned=false;
    int waves=0;
    for (int i=0;i<60*85 && !GetRiftEncounterStatus().boss;++i) {
        frame();
        assert(!game.gameOver && !game.cardDraftOpen);
        if (GetEnemyWave()<=RAIDER_HUNT_WAVES) waves|=1<<(GetEnemyWave()-1);
        warned|=GetRiftEncounterStatus().bossIncoming;
        for (auto& enemy:enemies) if (enemy.active) {
            assert(enemy.ship.allegiance==ShipAllegiance::OUTCASTS);
            if (enemy.tier!=EnemyTier::FALCON) DamageEnemyWithBomb(enemy,1000,false);
        }
        // Remove ordinary drops so this clock test needs no draft input.
        InitScrapPickups();
    }
    assert(waves==(1<<RAIDER_HUNT_WAVES)-1 && warned);
    assert(currentRun.time>=RAIDER_HUNT_WAVES*rift::openingWaveSeconds);
    assert(GetEnemyWave()==RAIDER_HUNT_WAVES+1);
    // A rock can be destroyed and collected in the same frame, before the
    // clock test clears drops. Check the captain's exact bonus on top of it.
    const int haul=raiderFlight().scrap;
    for (auto& enemy:enemies) if (enemy.active && enemy.tier==EnemyTier::FALCON) {
        assert(enemy.ship.name==RAIDER_CAPTAIN_NAME);
        assert(enemy.bombs.ammo==1 && enemy.maxHealth==500+150*raiderWingCount());
        enemy.position={player.position.x,player.position.y-300};
        enemy.enteringScreen=false;
        player.direction=0;
        for (int i=0;i<26;++i) updateRaiderWings(GetFrameTime());
        assert(raiderFocusActive());
        DamageEnemyWithBomb(enemy,1000,false);
    }
    assert(RaiderCaptainDefeated() && !updateRaiderOutcome(.01f) && game.gameOver && game.victory);
    assert(!updateRaiderOutcome(2) && updateRaiderOutcome(1.6f));
    const auto win=endRaiderHunt(false);
    p.bankRaiderHunt(win);
    assert(win.won && win.kills>RAIDER_HUNT_WAVES && p.credits==huntCredits);
    assert(p.scrap==haul+rift::scrapDrop(EnemyTier::FALCON) && !p.map.rounds && !p.sorties);
    p.credits=p.scrap=Inventory::limit-1;
    p.bankRaiderHunt(win);
    assert(p.credits==Inventory::limit && p.scrap==Inventory::limit);
}
}

int main() {
    GlyphInfo glyph{'?',0,0,10,{}};
    Rectangle rect{0,0,10,10};
    arcadeFont={10,1,0,{1},&rect,&glyph};
    SetRandomSeed(524);
    audioMuted=true;
    InitShips();
    player.SetStarshipType(5);
    shipStyle=ShipStyle::Retro;
    runDifficulty=RiftDifficulty::SURGE;
    playerCredits=123;
    asteroidSpawnTimer=3.25f;
    asteroidSpawnInterval=7.5f;
    enemySpawnTimer=.75f;
    checkFleet();
    checkDrones();
    checkCargoAndDraft();
    checkWingTraining();
    checkHuntCover();
    checkHuntContacts();
    checkRaiderAsteroids();
    checkEncounter();
    checkRaiderSquadrons();
    checkVexSalvage();
    assert(asteroidSpawnTimer==3.25f && asteroidSpawnInterval==7.5f && enemySpawnTimer==.75f);
    assert(starshipType==5 && player.starshipType==5 && shipStyle==ShipStyle::Retro);
    assert(runDifficulty==RiftDifficulty::SURGE && !enemiesOn && asteroidsOn);
    assert(!highScoreQuickPlay && !totalShipsDestroyed && playerCredits==123 && !riftVictories);
    for (int i=0;i<MAX_SHIPS;++i) assert(!shipKills[i] && !shipPlayTime[i]);
    assert(!std::filesystem::exists("starrift_save.txt"));
    enemiesOn=true;
    InitEnemies();
    assert(!RaiderCaptainDefeated() && GetEnemyWave()==1);
    assert(GetEffectiveMaxHealth()==100 && GetEffectiveDamage()==player.damage);
    std::puts("Raider Hunt, squadron, drafts, payouts and Arcade isolation passed");
    checkAcademy();
    checkEquipmentSelection();
    checkArcadeEquipment();
    checkEquipmentInputs();
    checkBombBay();
    checkBuildCards();
    checkBuildCombat();
    checkBuildBombs();
    checkRiftDrones();
    checkRiftMelee();
    checkPhase();
    checkCaptainGear();
    checkAdmiralGear();
    checkCapturedTech();
    checkPlayerDodges();
    checkInterceptorDeployment();
    checkFusionCombat();
    checkFusionChoice();
    checkArcadeChallengeModes();
    checkArcadeDeathAnimations();
    checkWingLeaderDraftRepair();
    checkPlasmaDraft();
    checkSniperEquipment();
    checkDecoyBeacon();
    checkOverdrive();
    checkMissileSwarm();
    checkFlameTrail();
    checkTraps();
    checkCombatScoreLifecycle();
    checkKillPopups();
    checkScrapEconomy();
    checkOutcastPassive();
    checkFlashpoint();
    checkPlayingDead();
    checkRiftVictory(true);
    checkRiftVictory(false);
    checkFlightRecording();
}
