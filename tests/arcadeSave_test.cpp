#include "campaignFaction.hpp"
#include "academy.hpp"
#include "arcadeEquipment.hpp"
#include "arcadeCosmox.hpp"
#include <filesystem>
#include "equipmentCards.hpp"
#include "fusionDiscovery.hpp"
#include "globals.hpp"
#include "metaProgression.hpp"
#include "runHistory.hpp"
#include "saveData.hpp"
#include "savePaths.hpp"
#include "unlocks.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>

// These two counters come from the live flight in a normal build.
static int wave = 20;
int GetEnemyWave() { return wave; }
int GetAsteroids100TimeMs() { return 0; }

static void checkBossHistory() {
    InitRunHistory();
    assert(LastRiftRivalry("Dispatch", "Ian Bell") == WingRivalry::Neutral);
    // A survival lap updates the victory row without crediting the first kill twice.
    RecordRiftBossEncounter(1, "Iron Edict", "Admiral Edda Holt");
    RecordRiftBossDestroyed(1, true);
    RecordRiftRunHistory(0, 20, 3, 50, 400, 100, true);
    assert(LastRiftRivalry("Iron Edict", "Admiral Edda Holt") == WingRivalry::DefeatedByPlayer);
    RecordRiftBossEncounter(2, "Iron Edict");
    RecordRiftBossEncounter(2, "Iron Edict");
    RecordRiftBossDestroyed(2, false);
    RecordRiftBossDestroyed(2, true);
    RecordRiftBossLoss(2, 0, "Iron Edict bomb");
    RecordRiftBossLoss(0, 0, "Your own bomb");
    UpdateLatestRiftRunHistory(35, 5, 80, 700);
    SaveGameData();
    LoadGameData();
    assert(GetRunHistoryCount(RunHistoryMode::RIFT) == 1);
    const auto& late = GetRiftRunHistoryEntry(0)->bossHistory;
    assert(late.killerBoss == "Iron Edict" && late.bossDuringDeath.empty());
    assert(late.causeOfDeath == "Iron Edict bomb" && late.bosses.size() == 1);
    assert(late.bosses[0].pilot == "Admiral Edda Holt");
    assert(LastRiftRivalry("Iron Edict", "Admiral Edda Holt") == WingRivalry::KilledPlayer);
    assert(late.bosses[0].encountered == 2 && late.bosses[0].defeated == 1 &&
           late.bosses[0].destroyedByOther == 1);

    // The escort shares a name with a boss but has a different spawn ID.
    RecordRiftBossEncounter(3, "Dispatch");
    RecordRiftBossLoss(4, 3, "Dispatch laser fire");
    RecordRiftRunHistory(1, 2, 0, 20, 45, 40, false, true);
    assert(LastRiftRivalry("Dispatch", "Ian Bell") == WingRivalry::Neutral);
    ResetRiftBossHistory();
    RecordRiftBossEncounter(5, "Dispatch", "Ian Bell");
    RecordRiftBossLoss(5, 5, "Collision with Dispatch");
    RecordRiftRunHistory(1, 5, 2, 20, 85, 40, false);
    SaveGameData();
    LoadGameData();
    assert(LastRiftRivalry("Dispatch", "Ian Bell") == WingRivalry::KilledPlayer);
    assert(LastRiftRivalry("Dispatch", "Nell Sayer") == WingRivalry::Neutral);
    assert(LastRiftRivalry("Lifeline", "Ian Bell") == WingRivalry::Neutral);
    ResetRiftBossHistory();
    RecordRiftBossLoss(5, 0, "Large asteroid");
    RecordRiftRunHistory(1, 3, 1, 0, 40, 20, false);
    SaveGameData();
    LoadGameData();
    const auto& early = GetRiftRunHistoryEntry(0)->bossHistory;
    assert(early.bosses.empty() && early.killerBoss.empty() && early.causeOfDeath == "Large asteroid");
    // An intervening flight clears the rematch even though the lifetime record remains.
    assert(LastRiftRivalry("Dispatch", "Ian Bell") == WingRivalry::Neutral);
    const auto& collision = GetRiftRunHistoryEntry(1)->bossHistory;
    assert(collision.killerBoss == "Dispatch" && collision.bossDuringDeath == "Dispatch");
    assert(collision.causeOfDeath == "Collision with Dispatch");
    const auto& escort = GetRiftRunHistoryEntry(2)->bossHistory;
    assert(GetRiftRunHistoryEntry(2)->wingLeaderChallenge && escort.killerBoss.empty());
    assert(escort.bossDuringDeath == "Dispatch" && escort.causeOfDeath == "Dispatch laser fire");

    // Older challenge records carry the ship name without a pilot name.
    ResetRiftBossHistory();
    RecordRiftBossEncounter(6, "Lifeline");
    RecordRiftBossLoss(6, 6, "Lifeline laser fire");
    RecordRiftRunHistory(1, 2, 0, 20, 45, 40, false, true);
    assert(LastRiftRivalry("Lifeline", "Nell Sayer") == WingRivalry::KilledPlayer);
    assert(LastRiftRivalry("Dispatch", "Ian Bell") == WingRivalry::Neutral);

    // Fill the recent history with long, fully upgraded runs and retire the old rows.
    const char* names[] = {"Black Warrant", "Furnace Door", "Loose Change", "Short Count",
        "Lifeline", "Rivet Sickle", "Iron Caravan", "Jackdaw Ace", "Gilt Talon", "Daybreak",
        "Last Light", "Furnace", "Rook Prime"};
    runMods.acquiredCount = MAX_ACQUIRED_UPGRADES;
    for (int i = 0; i < MAX_RUN_HISTORY; ++i) {
        ResetRiftBossHistory();
        unsigned spawn = 0;
        for (const auto* name : names) {
            RecordRiftBossEncounter(++spawn, name);
            RecordRiftBossDestroyed(spawn, true);
        }
        RecordRiftRunHistory(0, 80, 70, 10, 900, 200, true);
    }
    SaveGameData();
    LoadGameData();
    assert(GetRiftRunHistoryEntry(MAX_RUN_HISTORY - 1)->bossHistory.bosses.size() == std::size(names));
    assert(GetRiftRunHistoryEntry(0)->bossHistory.bosses.back().name == "Rook Prime");
    assert(GetRiftRunHistoryEntry(0)->upgradeCount == MAX_ACQUIRED_UPGRADES);
    const auto* dispatch = GetRiftBossRecord("Dispatch");
    assert(dispatch && dispatch->encountered == 2 && !dispatch->defeated);
    assert(dispatch->killedPlayer == 1 && dispatch->lastKillingBlow == "Collision with Dispatch");
    assert(dispatch->playerLostToOther == 1 && dispatch->lastOtherCause == "Dispatch laser fire");
    const auto* admiral = GetRiftBossRecord("Iron Edict");
    assert(admiral && admiral->encountered == 2 && admiral->defeated == 1 && admiral->killedPlayer == 1);
    assert(admiral->lastKillingBlow == "Iron Edict bomb" && !admiral->playerLostToOther);
    assert(GetRiftBossRecord("Furnace Door")->defeated == MAX_RUN_HISTORY);
    runMods.acquiredCount = 0;
}

static void checkWingRivalries() {
    InitRunHistory();
    // A challenge win earns revenge even after restarting the game.
    RecordRiftBossEncounter(1, "Dispatch", "Ian Bell");
    RecordRiftBossDestroyed(1, true);
    RecordRiftRunHistory(1, 2, 1, 20, 45, 40, true, true);
    SaveGameData();
    LoadGameData();
    assert(LastRiftRivalry("Dispatch", "Ian Bell") == WingRivalry::DefeatedByPlayer);
    assert(LastRiftRivalry("Dispatch", "Nell Sayer") == WingRivalry::Neutral);
    assert(LastRiftRivalry("Lifeline", "Ian Bell") == WingRivalry::Neutral);

    // A win without player credit supersedes the earlier revenge greeting.
    RecordRiftBossEncounter(2, "Dispatch", "Ian Bell");
    RecordRiftBossDestroyed(2, false);
    RecordRiftRunHistory(1, 2, 0, 20, 45, 40, true, true);
    assert(GetRiftBossRecord("Dispatch")->defeated == 1);
    assert(LastRiftRivalry("Dispatch", "Ian Bell") == WingRivalry::Neutral);

    // Losing to a later enemy does not erase the earlier wing leader kill.
    ResetRiftBossHistory();
    RecordRiftBossEncounter(3, "Loose Change", "Mox");
    RecordRiftBossDestroyed(3, true);
    RecordRiftBossEncounter(4, "Jackdaw Ace", "Captain Vex");
    RecordRiftBossLoss(4, 4, "Jackdaw Ace laser fire");
    RecordRiftRunHistory(0, 10, 5, 20, 130, 80, false);
    SaveGameData();
    LoadGameData();
    assert(LastRiftRivalry("Loose Change", "Mox") == WingRivalry::DefeatedByPlayer);

    // A missile can land after the captain dies. The killing blow takes precedence.
    RecordRiftBossEncounter(5, "Loose Change", "Mox");
    RecordRiftBossDestroyed(5, true);
    RecordRiftBossLoss(5, 0, "Loose Change missile");
    RecordRiftRunHistory(0, 5, 2, 20, 75, 60, false);
    SaveGameData();
    LoadGameData();
    assert(LastRiftRivalry("Loose Change", "Mox") == WingRivalry::KilledPlayer);
}

static void checkDiscoveries() {
    using namespace riftGear;
    // These fixtures live in the runner's private temporary directory.
    assert(!DirectoryExists("playtest-logs"));
    assert(MakeDirectory("playtest-logs") == 0);
    constexpr auto header = "time_s,wave,event,kind,subject,amount\n";
    std::ofstream("playtest-logs/run-1-rift-1.csv") << header
        << "1,1,\"fusion_declined\",\"Solar Engine\",\"\",0\n"
        << "2,2,\"fusion_combined\",\"Carrier Group\",\"\",2\n"
        << "3,2,\"fusion_combined\",\"Carrier Group\",\"\",2\n"
        << "4,3,\"fusion_combined\",\"Juggernaut prototype\",\"\",1\n"
        << "5,4,\"other\",\"fusion_combined\",\"Trojan Beacon\",0\n";
    std::ofstream("playtest-logs/run-2-wing_leader-1.csv") << header
        << "6,1,\"fusion_combined\",\"Rail Cannon\",\"\",1\n";
    std::ofstream("playtest-logs/run-3-campaign-1.csv") << header
        << "7,1,\"fusion_combined\",\"Salvage Bay\",\"\",1\n";
    std::ofstream(savePaths::arcade) << "shipLayoutVersion=1\nplayerCredits=42\n";
    LoadGameData();
    assert(fusionDiscoveries.count() == 2 && discovered(Fusion::CarrierGroup) && discovered(Fusion::RailCannon));
    assert(!discovered(Fusion::None) && !discovered(Fusion(100)));
    assert(playerCredits == 42);
    SaveGameData();
    fusionDiscoveries.reset();
    std::ofstream("playtest-logs/run-4-rift-1.csv") << header
        << "8,2,\"fusion_combined\",\"Juggernaut\",\"\",1\n";
    LoadGameData();
    assert(fusionDiscoveries.count() == 2 && !discovered(Fusion::Juggernaut));
    fusionDiscoveries.set();
    SaveGameData();
    fusionDiscoveries.reset();
    LoadGameData();
    assert(fusionDiscoveries.all());
    for (const auto* value : {"0", "-1", "99999", "23oops"}) {
        std::ofstream(savePaths::arcade) << "shipLayoutVersion=1\nfusionDiscoveries=" << value << '\n';
        LoadGameData();
        assert(fusionDiscoveries.none());
    }
}

int main() {
    using campaign::Module;
    // The runner supplies an empty directory. Never overwrite a pilot's actual save.
    constexpr auto file = savePaths::arcade;
    if (FileExists(file)) return 1;
    InitShips();
    riftGear::cardsEnabled = false;
    LoadGameData();
    assert(riftGear::cardsEnabled);
    assert(ArcadeModelsEnabled()==defaultArcadeModels);
    assert(riftGear::fusionDiscoveries.none());
    assert(academy::completedLessons == 0);
    assert(!showFps);
    assert(CountUnlockedShips() == 5 && IsShipUnlocked(campaign::lifelineId));
    assert(IsShipUnlocked(campaign::shrike.id) && IsShipUnlocked(campaign::magpie.id));

    // A first save already uses today's layout, including the existing ships at 5–8.
    playerCredits = 6000;
    assert(TryPurchaseShip(5));
    player.SetStarshipType(5);
    const campaign::Loadout first{Module::Drones, Module::Shield, Module::Shield, Module::Laser};
    const campaign::Loadout second{Module::None, Module::Salvage, Module::None, Module::Tractor};
    arcade::loadouts[5] = first;
    arcade::loadouts[0] = second;
    showFps = true;
    arcadeModels = false;
    riftGear::cardsEnabled = false;
    academy::completedLessons = (1u << academy::FirstFlight) | (1u << academy::Final);
    SaveGameData();
    academy::completedLessons = 0;
    showFps = false;
    arcadeModels = true;
    riftGear::cardsEnabled = true;
    arcade::loadouts = {};
    LoadGameData();
    assert(showFps);
    assert(academy::completed(academy::FirstFlight) && academy::completed(academy::Final));
    assert(!academy::completed(academy::Engineering));
    assert(shipStyle==ShipStyle::Modern && !ArcadeModelsEnabled());
    assert(!riftGear::cardsEnabled);
    assert(starshipType == 5 && IsShipUnlocked(5) && !IsShipUnlocked(6));
    assert(arcade::loadouts[5].slots == first.slots);
    assert(arcade::loadouts[0].slots == second.slots);
    assert(arcade::loadouts[2].empty());

    // A nine-ship save with only the two original starters and Iron Caravan unlocked.
    std::ofstream(file) << "shipLayoutVersion=1\nstarshipType=8\nunlockedShips=261\n"
                           "ship8HighScore=161\nship8Kills=20\nship8PlayTime=72.5\n"
                           "playerCredits=9000\nriftRunHistoryCount=2\nriftRunHistory0=8|4|22|3|75.0|80|0|\n"
                           "riftRunHistory1=8|2|5|16|25.0|70|1|30:2,17:1|1\n";
    LoadGameData();
    assert(!showFps); // Saves predating the counter still start with a clean HUD.
    assert(!academy::completedLessons);
    assert(ArcadeModelsEnabled()==defaultArcadeModels);
    assert(GetRiftRunHistoryEntry(0)->kills == 22 && !GetRiftRunHistoryEntry(0)->peakMultiplier);
    assert(GetRiftRunHistoryEntry(0)->bossHistory.bosses.empty() && !GetRiftBossRecord("Dispatch"));
    assert(GetRiftRunHistoryEntry(1)->wingLeaderChallenge && !GetRiftRunHistoryEntry(1)->peakMultiplier);
    assert(GetRiftRunHistoryEntry(1)->upgradeCount == 2 && GetRiftRunHistoryEntry(1)->upgrades[1].upgradeId == 17);
    assert(GetBestRiftScore() == 0);
    assert(riftGear::cardsEnabled); // A missing draft preference uses the new default.
    for (const auto& fit : arcade::loadouts) assert(fit.empty());
    assert(starshipType == 8 && IsShipUnlocked(8) && !IsShipUnlocked(5));
    assert(IsShipUnlocked(campaign::lifelineId));
    assert(IsShipUnlocked(0) && IsShipUnlocked(2));
    assert(IsShipUnlocked(campaign::shrike.id) && IsShipUnlocked(campaign::magpie.id));
    assert(!IsShipUnlocked(campaign::jackdaw.id) && !IsShipUnlocked(campaign::rook.id));
    player.SetStarshipType(starshipType);
    assert(TryPurchaseShip(campaign::jackdaw.id) && playerCredits == 6000);
    assert(TryPurchaseShip(campaign::rook.id) && playerCredits == 0);

    player.SetStarshipType(campaign::rook.id);
    UpdateShipStats(14.5f);
    shipKills[campaign::rook.id] = 5;
    runMods.acquiredCount = MAX_ACQUIRED_UPGRADES;
    for (int i = 0; i < runMods.acquiredCount; ++i) runMods.acquired[i] = {i, UpgradeRarity::RARE};
    runMods.acquired[0] = {riftGear::id(riftGear::Kind::Shield), UpgradeRarity::EPIC};
    runMods.acquired[1] = {int(riftGear::Perk::Recharge), UpgradeRarity::COMMON};
    runMods.acquired[2] = {riftGear::id(riftGear::Kind::Bomb), UpgradeRarity::RARE};
    runMods.acquired[3] = {UPGRADE_SIEGE_PAYLOAD, UpgradeRarity::LEGENDARY};
    runMods.acquired[4] = {UPGRADE_RELENTLESS, UpgradeRarity::EPIC};
    runMods.acquired[5] = {riftGear::id(riftGear::Kind::Cloak), UpgradeRarity::LEGENDARY};
    runMods.acquired[6] = {riftGear::id(riftGear::Kind::Siphon), UpgradeRarity::LEGENDARY};
    RecordRiftRunHistory(player.starshipType, 6, 5, 10, 14.5f, 80, false, false, 2750, 3);
    RecordAsteroidsRunHistory(campaign::magpie.id, 3, 1, 11.0f, 15, false);
    RecordAsteroidsRunHistory(campaign::magpie.id, 2570, 50, 163.f, 515, true, 80125);
    assert(RecordAsteroids100Best(RiftDifficulty::SURGE, 80125));
    assert(!RecordAsteroids100Best(RiftDifficulty::SURGE, 90125));
    assert(RecordAsteroids100Best(RiftDifficulty::COLLAPSE, 75250));
    SaveGameData();
    showFps = true;
    riftGear::cardsEnabled = false;
    starshipType = 0;
    shipUnlocked[campaign::rook.id] = shipUnlocked[campaign::jackdaw.id] = false;
    shipKills[8] = shipKills[campaign::rook.id] = 0;
    shipPlayTime[8] = shipPlayTime[campaign::rook.id] = 0;
    shipHighScores[8] = 0;
    LoadGameData();
    assert(!showFps);
    assert(riftGear::cardsEnabled);
    assert(starshipType == campaign::rook.id && IsShipUnlocked(starshipType));
    assert(IsShipUnlocked(campaign::jackdaw.id) && IsShipUnlocked(8));
    assert(shipHighScores[8] == 161 && shipKills[8] == 20 && shipPlayTime[8] == 72.5f);
    assert(shipKills[starshipType] == 5 && shipPlayTime[starshipType] == 14.5f);
    assert(GetRunHistoryCount(RunHistoryMode::RIFT) == 3);
    assert(GetRiftRunHistoryEntry(0)->shipType == campaign::rook.id);
    assert(GetRiftRunHistoryEntry(0)->score == 2750 && GetRiftRunHistoryEntry(0)->kills == 5);
    assert(GetRiftRunHistoryEntry(0)->peakMultiplier == 3 && GetBestRiftScore() == 2750);
    assert(GetRiftRunHistoryEntry(0)->upgradeCount == MAX_ACQUIRED_UPGRADES);
    assert(GetRiftRunHistoryEntry(0)->upgrades[0].upgradeId == riftGear::id(riftGear::Kind::Shield));
    assert(GetRiftRunHistoryEntry(0)->upgrades[0].rarity == UpgradeRarity::EPIC);
    assert(GetRiftRunHistoryEntry(0)->upgrades[1].upgradeId == int(riftGear::Perk::Recharge));
    assert(GetRiftRunHistoryEntry(0)->upgrades[2].upgradeId == riftGear::id(riftGear::Kind::Bomb));
    assert(GetRiftRunHistoryEntry(0)->upgrades[3].upgradeId == UPGRADE_SIEGE_PAYLOAD);
    assert(GetRiftRunHistoryEntry(0)->upgrades[4].upgradeId == UPGRADE_RELENTLESS);
    assert(GetRiftRunHistoryEntry(0)->upgrades[5].upgradeId == riftGear::id(riftGear::Kind::Cloak));
    assert(GetRiftRunHistoryEntry(0)->upgrades[6].upgradeId == riftGear::id(riftGear::Kind::Siphon));
    assert(GetRiftRunHistoryEntry(1)->shipType == 8);
    assert(!GetRiftRunHistoryEntry(1)->classic); // Rows before Classic have no mode field.
    assert(!GetRiftRunHistoryEntry(1)->peakMultiplier && GetRiftRunHistoryEntry(1)->kills == 22);
    assert(GetRunHistoryCount(RunHistoryMode::ASTEROIDS) == 2);
    assert(GetAsteroidsRunHistoryEntry(0)->shipType == campaign::magpie.id);
    assert(GetAsteroidsRunHistoryEntry(0)->sprintTimeMs == 80125);
    assert(GetAsteroidsRunHistoryEntry(1)->sprintTimeMs == 0);
    assert(GetAsteroids100Best(RiftDifficulty::RIFT) == 0);
    assert(GetAsteroids100Best(RiftDifficulty::SURGE) == 80125);
    assert(GetAsteroids100Best(RiftDifficulty::COLLAPSE) == 75250);

    runMods.acquiredCount = 0;
    RecordRiftRunHistory(player.starshipType, 2, 8, 42, 35.f, 550, true, true, 12500, 5);
    SaveGameData();
    LoadGameData();
    assert(GetRiftRunHistoryEntry(0)->wingLeaderChallenge && GetRiftRunHistoryEntry(0)->victory);
    assert(GetRiftRunHistoryEntry(0)->score == 12500 && GetRiftRunHistoryEntry(0)->peakMultiplier == 5);
    assert(GetBestRiftScore() == 2750);
    assert(!GetRiftRunHistoryEntry(1)->wingLeaderChallenge && GetBestRiftRound() == 6);

    // The old wave-16 log had 4,457 collected and 207 left. Give it a
    // synthetic combat score to check rounding and independence of the meter.
    currentRun.kills = 133;
    currentRun.score = 69999;
    currentRun.totalScrap = 4457;
    currentRun.draftScrap = 207;
    currentRun.time = 364.988f;
    const auto credits = CalculateRunCredits(currentRun, RunHistoryMode::RIFT, 16, false);
    assert(credits.scrap == 178 && credits.score == 69 && credits.total() == 823);
    currentRun.draftScrap = 0;
    assert(CalculateRunCredits(currentRun, RunHistoryMode::RIFT, 16, false).total() == credits.total());
    currentRun.score++;
    assert(CalculateRunCredits(currentRun, RunHistoryMode::RIFT, 16, false).total() == credits.total() + 1);
    currentRun.time = 4.99f;
    assert(!CalculateRunCredits(currentRun, RunHistoryMode::RIFT, 16, true).total());
    currentRun.time = 5.f;
    currentRun.totalScrap = 0;
    assert(CalculateRunCredits(currentRun, RunHistoryMode::ASTEROIDS, 0, false).total() == 5);
    currentRun.totalScrap = 43;
    assert(CalculateRunCredits(currentRun, RunHistoryMode::ASTEROIDS, 0, true).total() == 512);

    // Survival updates the saved totals without changing the flagship payout.
    game.victory = enemiesOn = true;
    currentRun.kills = 46;
    currentRun.score = 71000;
    currentRun.combat.peak = 4;
    currentRun.totalScrap = 500;
    currentRun.draftScrap = 40;
    currentRun.time = 400.f;
    FinalizeRunCredits();
    const int payout = 46 * 2 + 500 / 25 + 71000 / 1000 + 400 / 2 + 20 * 8 + 500 + 20 * 25;
    assert(playerCredits == payout && lastRunCredits.total() == payout);
    assert(GetRiftRunHistoryEntry(0)->scrap == 500);
    assert(GetBestRiftScore() == 71000 && GetRiftRunHistoryEntry(0)->peakMultiplier == 4);
    game.endlessMode = game.returnToMainMenu = true;
    wave = 23;
    currentRun.kills = 57;
    currentRun.score = 88600;
    currentRun.combat.peak = 5;
    currentRun.totalScrap = 650;
    currentRun.draftScrap = 50;
    currentRun.time = 455.f;
    FinalizeRunCredits();
    LoadGameData();
    const auto* endless = GetRiftRunHistoryEntry(0);
    assert(GetRunHistoryCount(RunHistoryMode::RIFT) == 5 && endless->victory && endless->wave == 23);
    assert(playerCredits == payout && endless->creditsEarned == payout);
    assert(endless->scrap == 650 && lastRunCredits.scrap == 20 && lastRunCredits.score == 71);
    assert(endless->kills == 57 && endless->score == 88600 && endless->peakMultiplier == 5);
    assert(GetBestRiftScore() == 88600);
    for (int i = 0; i < MAX_RUN_HISTORY; ++i)
        RecordRiftRunHistory(player.starshipType, 1, 1, 0, 6.f, 14, false, false, 100, 1);
    SaveGameData();
    LoadGameData();
    assert(GetBestRiftScore() == 88600 && GetRiftRunHistoryEntry(MAX_RUN_HISTORY - 1)->score == 100);
    RecordRiftRunHistory(0, 10, 4, 81, 181.f, 102, false, false, 1200, 2, true);
    SaveGameData();
    LoadGameData();
    assert(GetRiftRunHistoryEntry(0)->classic && !GetRiftRunHistoryEntry(0)->wingLeaderChallenge);
    assert(!GetRiftRunHistoryEntry(1)->classic);

    // Legacy upgrade bits refund their original cost and preserve equipped cosmetics.
    std::ofstream(file) << "shipLayoutVersion=1\nmetaEnabled=255\nmetaOwned=255\nplayerCredits=150\n";
    LoadGameData();
    assert(playerCredits == 5000);
    assert(GetBestRiftScore() == 0);
    assert(GetMetaOwnedBitmask() == 27);
    assert(IsMetaEnabled(META_GOLD_HULL) && IsMetaEnabled(META_ION_TRAIL));
    assert(!IsMetaEnabled(META_CRIMSON_HULL) && !IsMetaEnabled(META_NEON_TRAIL));
    using cosmox::EffectKind;
    auto& looks=arcadeCosmox::profile;
    assert(looks.owns(1) && looks.owns(3) && looks.owns(5));
    assert(looks.owns(EffectKind::Trail,1) && looks.owns(EffectKind::Trail,3));
    assert(arcadeCosmox::equipped(0) && arcadeCosmox::equipped(0)->trail==1);
    assert(looks.erase(0,0));
    SaveGameData();
    LoadGameData();
    assert(!arcadeCosmox::equipped(0) && playerCredits==5000);

    // Import all three newer legacy slots, then save and buy through the
    // actual Arcade wallet. Quoted callsigns may contain spaces and '='.
    std::ofstream(file) << "shipLayoutVersion=1\nmetaOwned=1792\nmetaEnabled=1792\nplayerCredits=3300\n";
    LoadGameData();
    assert(looks.equipped[0]==0 && looks.designs[0].paint.preset==3);
    assert(looks.designs[0].paint.trail==2 && looks.designs[0].paint.victory==1);
    assert(looks.owns(EffectKind::Trail,2) && looks.owns(EffectKind::Victory,1));
    auto edit=looks;
    edit.designs[0].name="Pilot = A";
    assert(edit.buy(EffectKind::Exhaust,2));
    auto design=edit.designs[0].paint;
    design.exhaust=2;
    assert(edit.store(0,1,"My \"brass\" ship",design));
    auto stale=edit;
    stale.credits=playerCredits;
    assert(!arcadeCosmox::commit(stale) && playerCredits==3300);
    // A blocked temporary path cannot deduct credits or change the design.
    const auto pending=std::string(file)+".tmp";
    std::filesystem::create_directory(pending);
    assert(!arcadeCosmox::commit(edit) && playerCredits==3300 && looks.equipped[0]==0);
    std::filesystem::remove(pending);
    assert(arcadeCosmox::commit(edit) && playerCredits==1500);
    LoadGameData();
    assert(playerCredits==1500 && looks.equipped[0]==1 && looks.owns(EffectKind::Exhaust,2));
    assert(looks.slots[0][1].name=="My \"brass\" ship" && arcadeCosmox::nickname(0)=="Pilot = A");
    assert(!looks.buy(EffectKind::Exhaust,2));
    assert(looks.equip(0,0) && !looks.designs[0].paint.exhaust);
    playerCredits+=123;
    SaveGameData();
    LoadGameData();
    assert(playerCredits==1623 && looks.credits==1623 && looks.equipped[0]==0);
    assert(looks.slots[0][1].paint.exhaust==2 && looks.equipped[1]==0);
    // Invalid or future inventory records survive unrelated progress saves.
    std::ofstream(file) << "playerCredits=520\ncosmox=99 future\n";
    LoadGameData();
    assert(playerCredits==520 && !looks.writable && !arcadeCosmox::commit(looks));
    SaveGameData();
    std::ifstream saved(file);
    const std::string contents((std::istreambuf_iterator<char>(saved)),{});
    assert(contents.find("cosmox=99 future\n")!=std::string::npos);

    // A damaged row cannot install partial gear or affect another ship's loadout.
    std::ofstream(file) << "shipLayoutVersion=1\nship0Loadout=1,2,3\nship1Loadout=1,2,3,6,0\n"
                           "ship2Loadout=4,0,0,0\nship3Loadout=1,2,x,0\nship4Loadout=1,2,3,99\n"
                           "ship9Loadout=5,5,5,5\nship10Loadout=0,5,0,3\n";
    LoadGameData();
    for (int type : {0, 1, 2, 3, 4, 9}) assert(arcade::loadouts[type].empty());
    assert(arcade::loadouts[10].slots == second.slots);

    std::ofstream(file) << "starshipType=5\nunlockedShips=37\nship5Kills=64\n";
    LoadGameData();
    assert(starshipType == 6 && IsShipUnlocked(6) && shipKills[6] == 64);
    assert(IsShipUnlocked(campaign::shrike.id) && IsShipUnlocked(campaign::magpie.id));
    checkBossHistory();
    checkWingRivalries();
    checkDiscoveries();
    puts("Arcade unlocks, selection, equipment, fusion discoveries, stats and run history passed");
}
