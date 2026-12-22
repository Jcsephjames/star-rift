#include "metaProgression.hpp"
#include "arcadeCosmox.hpp"
#include "globals.hpp"
#include "saveData.hpp"
#include "game.hpp"
#include "classicRift.hpp"
#include "enemies.hpp"
#include "asteroids.hpp"
#include "runHistory.hpp"
#include "player.hpp"
#include "unlocks.hpp"
#include <cstdio>

extern Game game;

int playerCredits = 0;
RunCredits lastRunCredits;
int riftVictories = 0;
int asteroidsVictories = 0;

// Read the old shop bits solely for importing an existing pilot. Keep the
// original bit positions for old builds, including gaps for retired upgrades.
static int legacyOwned=0,legacyEnabled=0;
static constexpr int bit(int id) { return id>=0 && id<META_ITEM_COUNT ? (1<<id) : 0; }
static constexpr int paints=bit(META_HAZARD_PAINT)|bit(META_GOLD_HULL)|bit(META_CRIMSON_HULL);
static constexpr int trails=bit(META_EMBER_TRAIL)|bit(META_ION_TRAIL)|bit(META_NEON_TRAIL);

void InitMetaProgression() { legacyOwned=legacyEnabled=0; }
bool IsMetaOwned(int id) { return (legacyOwned&bit(id))!=0; }
bool IsMetaEnabled(int id) { return (legacyEnabled&bit(id))!=0; }
int GetMetaOwnedBitmask() { return legacyOwned; }
int GetMetaEnabledBitmask() { return legacyEnabled; }
void ApplyMetaOwnedBitmask(int mask) {
    legacyOwned=mask<0 ? 0 : mask&(paints|trails|bit(META_SALVAGE_SIGNAL));
    legacyEnabled&=legacyOwned;
}
void ApplyMetaEnabledBitmask(int mask) {
    legacyEnabled=mask<0 ? 0 : mask&legacyOwned;
    if (IsMetaEnabled(META_HAZARD_PAINT)) legacyEnabled&=~(bit(META_GOLD_HULL)|bit(META_CRIMSON_HULL));
    else if (IsMetaEnabled(META_GOLD_HULL)) legacyEnabled&=~bit(META_CRIMSON_HULL);
    if (IsMetaEnabled(META_EMBER_TRAIL)) legacyEnabled&=~(bit(META_ION_TRAIL)|bit(META_NEON_TRAIL));
    else if (IsMetaEnabled(META_ION_TRAIL)) legacyEnabled&=~bit(META_NEON_TRAIL);
}

RunCredits CalculateRunCredits(const Game& run, RunHistoryMode mode, int wave, bool victory) {
    RunCredits credits;
    if (run.time < 5.f) return credits;
    credits.time = int(run.time / RunCredits::secondsPerCredit);
    if (mode == RunHistoryMode::RIFT) {
        credits.kills = run.kills * RunCredits::perKill;
        credits.scrap = run.totalScrap / RunCredits::scrapPerCredit;
        credits.score = run.score / RunCredits::pointsPerCredit;
        credits.wave = wave * RunCredits::perWave;
        if (victory) credits.bonus = 500 + wave * 25;
    } else {
        credits.scrap = run.totalScrap / RunCredits::asteroidScrapPerCredit;
        if (victory) credits.bonus = 500;
    }
    if (credits.total() < RunCredits::minimum) credits.topUp = RunCredits::minimum - credits.total();
    return credits;
}

static void AwardRunCredits(RunHistoryMode mode, int wave, bool victory) {
    // Keep the exact breakdown paid at the flagship even as survival stats grow.
    lastRunCredits = CalculateRunCredits(currentRun, mode, wave, victory);
    playerCredits += lastRunCredits.total();
}

void FinalizeRunCredits() {
    if (game.runCreditsFinalized) {
        // Survival continues after the flagship payout. Keep its single victory
        // entry current on death and when leaving from the pause menu.
        if (game.endlessMode && game.victory) {
            UpdateLatestRiftRunHistory(GetEnemyWave(), currentRun.kills, currentRun.totalScrap, currentRun.time,
                                       currentRun.score, currentRun.combat.peak);
            SaveGameData();
        }
        return;
    }
    game.runCreditsFinalized = true;

    if (enemiesOn && !asteroidsMode) {
        const int wave = wingLeaderChallenge ? (GetEnemyWave() == RIFT_WING_WAVE ? 2 : 1) : GetEnemyWave();
        AwardRunCredits(RunHistoryMode::RIFT, wave, game.victory);
        if (game.victory && !wingLeaderChallenge) {
            riftVictories++;
        }
        RecordRiftRunHistory(
            player.starshipType,
            wave,
            currentRun.kills,
            currentRun.totalScrap,
            currentRun.time,
            lastRunCredits.total(),
            game.victory,
            wingLeaderChallenge,
            currentRun.score,
            currentRun.combat.peak,
            classicRiftFight
        );
        SaveGameData();
    } else if (asteroidsMode) {
        const int sprintTimeMs = GetAsteroids100TimeMs();
        const bool secured = sprintTimeMs > 0;
        AwardRunCredits(RunHistoryMode::ASTEROIDS, 0, secured);
        if (secured) {
            asteroidsVictories++;
        }
        RecordAsteroidsRunHistory(
            player.starshipType,
            currentRun.score,
            currentRun.totalScrap,
            currentRun.time,
            lastRunCredits.total(),
            secured,
            sprintTimeMs
        );
        SaveGameData();
    }
}

void DrawCreditsBadge(int x, int y, int fontSize) {
    char buffer[48];
    snprintf(buffer, sizeof(buffer), "Credits: %d", playerCredits);
    int textW = MeasureText(buffer, fontSize);
    DrawRectangle(x - 8, y - 4, textW + 16, fontSize + 8, (Color){ 30, 30, 40, 180 });
    DrawText(buffer, x, y, fontSize, (Color){ 120, 220, 255, 255 });
}

void FormatCreditsWithCommas(int value, char* buffer, size_t bufferSize) {
    char raw[16];
    snprintf(raw, sizeof(raw), "%d", value);

    size_t rawLen = 0;
    while (raw[rawLen] != '\0') rawLen++;

    size_t commaCount = rawLen > 3 ? (rawLen - 1) / 3 : 0;
    size_t outLen = rawLen + commaCount;
    if (outLen + 1 > bufferSize) {
        snprintf(buffer, bufferSize, "%d", value);
        return;
    }

    size_t outIdx = outLen;
    buffer[outIdx] = '\0';
    for (size_t i = 0; i < rawLen; i++) {
        buffer[--outIdx] = raw[rawLen - 1 - i];
        if (i % 3 == 2 && i + 1 < rawLen) {
            buffer[--outIdx] = ',';
        }
    }
}

static void ConsiderCreditGoal(
    CreditGoal& best,
    bool& found,
    const char* name,
    int cost,
    CreditGoalLocation location
) {
    if (cost <= 0) return;

    int needed = cost - playerCredits;
    if (needed < 0) needed = 0;

    if (!found || needed < best.creditsNeeded ||
        (needed == best.creditsNeeded && cost < best.totalCost)) {
        found = true;
        best.totalCost = cost;
        best.creditsNeeded = needed;
        best.location = location;
        snprintf(best.name, sizeof(best.name), "%s", name);
    }
}

bool GetNextCreditGoal(CreditGoal& out) {
    CreditGoal best = {};
    bool found = false;

    const auto& inventory=arcadeCosmox::profile;
    for (int i=1;i<cosmox::paletteCount;++i) {
        if (inventory.owns(i) || (i==cosmox::precision && riftVictories>=10)) continue;
        const auto& palette=cosmox::palettes[i];
        ConsiderCreditGoal(best,found,palette.name,palette.price,CreditGoalLocation::COSMETICS);
    }
    using cosmox::EffectKind;
    for (auto kind : {EffectKind::Exhaust,EffectKind::Trail,EffectKind::Victory}) {
        for (int i=0;i<cosmox::effectCount(kind);++i) {
            if (inventory.owns(kind,i)) continue;
            const auto& item=cosmox::effectItem(kind,i);
            ConsiderCreditGoal(best,found,item.name,item.price,CreditGoalLocation::COSMETICS);
        }
    }

    for (int i = 0; i < MAX_SHIPS; i++) {
        if (IsShipUnlocked(i)) continue;
        const ShipStats* ship = shipSelection.GetShip(i);
        if (!ship) continue;
        ConsiderCreditGoal(best, found, ship->name.c_str(), GetShipCreditCost(i), CreditGoalLocation::FLIGHT_DECK);
    }

    if (!found) return false;
    out = best;
    return true;
}

void DrawCreditGoalNudge(int centerX, int y, int fontSize) {
    CreditGoal goal;
    if (!GetNextCreditGoal(goal)) {
        const char* done = "All ships and cosmetics unlocked!";
        DrawText(done, centerX - MeasureText(done, fontSize) / 2, y, fontSize, LIME);
        return;
    }

    char costStr[16];
    char line[128];
    FormatCreditsWithCommas(goal.totalCost, costStr, sizeof(costStr));

    Color textColor;
    if (goal.creditsNeeded == 0) {
        const char* location = goal.location == CreditGoalLocation::COSMETICS ? "CosmoX" : "Shipyard";
        snprintf(line, sizeof(line), "Unlock %s now! (%s credits in %s)",
                 goal.name, costStr, location);
        textColor = (Color){ 120, 255, 180, 255 };
    } else {
        char neededStr[16];
        FormatCreditsWithCommas(goal.creditsNeeded, neededStr, sizeof(neededStr));
        snprintf(line, sizeof(line), "%s credits until %s", neededStr, goal.name);
        textColor = (Color){ 210, 180, 100, 255 };
    }

    DrawText(line, centerX - MeasureText(line, fontSize) / 2, y, fontSize, textColor);
}
