#pragma once
#ifndef META_PROGRESSION_HPP
#define META_PROGRESSION_HPP

#include <raylib.h>
#include <cstddef>

enum MetaItemId {
    META_NEON_TRAIL = 0,
    META_GOLD_HULL,
    META_CRIMSON_HULL = 3,
    META_ION_TRAIL,
    META_HAZARD_PAINT = 8,
    META_EMBER_TRAIL,
    META_SALVAGE_SIGNAL,
    META_ITEM_COUNT
};

class Game;
enum class RunHistoryMode;

struct RunCredits {
    static constexpr int perKill = 2, perWave = 8, secondsPerCredit = 2;
    static constexpr int scrapPerCredit = 25, pointsPerCredit = 1000, asteroidScrapPerCredit = 4;
    static constexpr int minimum = 5;

    int kills = 0, scrap = 0, score = 0, time = 0, wave = 0, bonus = 0, topUp = 0;
    int total() const { return kills + scrap + score + time + wave + bonus + topUp; }
};

extern int playerCredits;
extern RunCredits lastRunCredits;
extern int riftVictories;
extern int asteroidsVictories;

void InitMetaProgression();
bool IsMetaOwned(int itemId);
bool IsMetaEnabled(int itemId);
int GetMetaOwnedBitmask();
void ApplyMetaOwnedBitmask(int mask);
int GetMetaEnabledBitmask();
void ApplyMetaEnabledBitmask(int mask);
RunCredits CalculateRunCredits(const Game& run, RunHistoryMode mode, int wave, bool victory);
void FinalizeRunCredits();
void DrawCreditsBadge(int x, int y, int fontSize = 18);

enum class CreditGoalLocation {
    COSMETICS,
    FLIGHT_DECK
};

struct CreditGoal {
    char name[48];
    int totalCost;
    int creditsNeeded;
    CreditGoalLocation location;
};

bool GetNextCreditGoal(CreditGoal& out);
void FormatCreditsWithCommas(int value, char* buffer, size_t bufferSize);
void DrawCreditGoalNudge(int centerX, int y, int fontSize = 14);

#endif
