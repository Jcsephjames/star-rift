#pragma once
#ifndef RUN_HISTORY_HPP
#define RUN_HISTORY_HPP

#include "runModifiers.hpp"
#include "wingRivalry.hpp"
#include "difficulty.hpp"
#include <cstddef>
#include <string>
#include <vector>

#define MAX_RUN_HISTORY 10

enum class RunHistoryMode {
    RIFT,
    ASTEROIDS
};

struct BossRunResult {
    std::string name;
    int encountered = 0, defeated = 0, destroyedByOther = 0;
    std::string pilot;
};

struct RiftBossHistory {
    std::vector<BossRunResult> bosses;
    std::string causeOfDeath, killerBoss, bossDuringDeath;
};

// Kept beyond the ten most recent flights so returning pilots have a record.
struct RiftBossRecord {
    int encountered = 0, defeated = 0, killedPlayer = 0, playerLostToOther = 0;
    std::string lastKillingBlow, lastOtherCause;
};

struct RiftRunEntry {
    int shipType = 0;
    int wave = 0;
    int kills = 0;
    int score = 0;
    int peakMultiplier = 0; // Older runs have no combat score.
    int scrap = 0;
    float timeSeconds = 0.0f;
    int creditsEarned = 0;
    bool victory = false;
    bool wingLeaderChallenge = false;
    bool classic = false;
    int upgradeCount = 0;
    AcquiredUpgrade upgrades[MAX_ACQUIRED_UPGRADES];
    RiftBossHistory bossHistory;
};

struct AsteroidsRunEntry {
    int shipType = 0;
    int score = 0;
    int scrap = 0;
    float timeSeconds = 0.0f;
    int creditsEarned = 0;
    bool victory = false;
    int sprintTimeMs = 0;
};

void InitRunHistory();
void ResetRiftBossHistory();
void RecordRiftBossEncounter(unsigned spawnId, const char* name, const char* pilot = "");
void RecordRiftBossDestroyed(unsigned spawnId, bool playerKill);
void RecordRiftBossLoss(unsigned sourceSpawnId, unsigned activeBossSpawnId, const std::string& cause);
const RiftBossRecord* GetRiftBossRecord(const std::string& name);
WingRivalry LastRiftRivalry(const char* ship, const char* pilot);
int GetBestRiftRound();
int GetBestRiftScore();
void RecordBestRiftRound(int round);
int GetAsteroids100Best(RiftDifficulty difficulty);
bool RecordAsteroids100Best(RiftDifficulty difficulty, int timeMs);
int GetRunHistoryCount(RunHistoryMode mode);
const RiftRunEntry* GetRiftRunHistoryEntry(int index);
const AsteroidsRunEntry* GetAsteroidsRunHistoryEntry(int index);
void RecordRiftRunHistory(int shipType, int wave, int kills, int scrap, float timeSeconds, int creditsEarned,
                          bool victory, bool wingLeaderChallenge = false, int score = 0, int peakMultiplier = 1,
                          bool classic = false);
void UpdateLatestRiftRunHistory(int wave, int kills, int scrap, float timeSeconds, int score = 0, int peakMultiplier = 1);
void RecordAsteroidsRunHistory(int shipType, int score, int scrap, float timeSeconds, int creditsEarned,
                               bool victory, int sprintTimeMs = 0);
bool TryParseRunHistoryKey(const char* key, const char* value);
void AppendRunHistorySaveLines(char* text, int* offset, size_t capacity);
void AppendBossHistorySaveLines(std::string& text);

#endif
