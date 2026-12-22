#include "raiderHunt.hpp"
#include "playtestLog.hpp"
#include "raiderWings.hpp"
#include "vexDrones.hpp"
#include "audio.hpp"
#include "arcadeInput.hpp"
#include "bombs.hpp"
#include "campaignProfile.hpp"
#include "cardDraft.hpp"
#include "difficulty.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "globals.hpp"
#include "runModifiers.hpp"
#include <cassert>

namespace campaign {
namespace {
// Arcade saves the selected ship, difficulty and appearance, even on window
// close. Restore the selection before returning to either menu or saving.
struct ArcadeSettings {
    int type;
    ShipStyle style;
    RiftDifficulty difficulty;
    bool rocks, asteroids, fighters, debug;
    float rockTimer, rockInterval, fighterTimer, fighterInterval;
};
std::optional<ArcadeSettings> previous;
Flight fleet;
float finishDelay;
}

bool raiderHuntActive() { return previous.has_value(); }
Flight& raiderFlight() { return fleet; }

void startRaiderHunt(const Profile& profile) {
    assert(!raiderHuntActive());
    previous = ArcadeSettings{player.starshipType, shipStyle, runDifficulty,
                              asteroidsOn, asteroidsMode, enemiesOn, debugging,
                              asteroidSpawnTimer, asteroidSpawnInterval, enemySpawnTimer, enemySpawnInterval};
    const auto& lead = profile.berths[profile.leadBerth()];
    fleet.start(0, 1, lead.upgrades, profile.faction, lead.craft, profile.escorts(), {}, lead.loadout);
    finishDelay = 0;
    vex::reset();
    shipStyle = ShipStyle::Modern;
    debugging = false;
    player.starshipType = fleet.leadCraft().id;
    enemiesOn = true;
    asteroidsMode = false;
    asteroidsOn = true;
    runDifficulty = RiftDifficulty::RIFT;
    ApplyDifficultySpawnSettings();
    game.InitGame();
    const auto& craft = fleet.leadCraft();
    const auto& upgrades = lead.upgrades;
    player.speed = craft.stats.speed * upgrades.speedScale();
    player.damage = upgrades.power(craft);
    player.ship.boostTimer = player.ship.maxBoost = fleet.boostCapacity();
    AddBombCapacity(fleet.rack.capacity - GetBombCapacity());
    initRaiderWings();
    LogPlaytestEvent("settings", "hunt_squadron", rosters[int(fleet.factionId())].saveKey,
                     fleet.liveWings(), player.damage, GetBombCapacity(), player.ship.maxBoost);
}

bool updateRaiderOutcome(float dt) {
    if (game.returnToMainMenu) return true;
    if (game.gameOver) {
        finishDelay -= dt;
        return finishDelay <= 0 || ConfirmPressed();
    }
    if (!RaiderCaptainDefeated() && player.life > 0) return false;
    game.victory = RaiderCaptainDefeated();
    game.gameOver = true;
    game.cardDraftOpen=false;
    const bool facingVex=game.victory || GetRiftEncounterStatus().boss;
    finishDelay = facingVex ? 3.5f : 1.1f;
    game.FinishHuntRadio(facingVex);
    LogPlaytestEvent(game.victory ? "victory" : "death", "raider_hunt");
    if (!game.victory) SpawnShipExplosion(player.position);
    PlaySfx(game.victory ? SfxId::EXPLOSION_LARGE : SfxId::GAME_OVER);
    return false;
}

HuntResult endRaiderHunt(bool aborted) {
    assert(raiderHuntActive());
    const HuntResult result{game.victory && !aborted, aborted, currentRun.kills, fleet.scrap,
                            int(fleet.wings.size()) - fleet.liveWings(), GetEnemyWave(),
                            runMods.acquiredCount, currentRun.time, vex::status().lost, int(std::round(vex::status().repaired))};
    LogPlaytestEvent("hunt_result", "escorts_lost", "", result.disabled);
    LogPlaytestEvent("hunt_result", "vex_drones", "", vex::status().lost, vex::status().repaired);
    FinishPlaytestLog(aborted ? "abandoned" : game.victory ? "victory" : "death");
    vex::reset();
    shipStyle = previous->style;
    runDifficulty = previous->difficulty;
    asteroidsOn = previous->rocks;
    asteroidsMode = previous->asteroids;
    enemiesOn = previous->fighters;
    debugging = previous->debug;
    asteroidSpawnTimer = previous->rockTimer;
    asteroidSpawnInterval = previous->rockInterval;
    enemySpawnTimer = previous->fighterTimer;
    enemySpawnInterval = previous->fighterInterval;
    player.SetStarshipType(previous->type);
    previous.reset();
    StopRadioVoice();
    InitCardDraft();
    InitRunModifiers();
    game.gameOver = game.victory = game.returnToMainMenu = false;
    game.cardDraftOpen = game.pauseMenuOpen = false;
    return result;
}
}
