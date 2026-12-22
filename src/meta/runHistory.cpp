#include "runHistory.hpp"
#include "runModifiers.hpp"
#include "combatScore.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>

static RiftRunEntry riftEntries[MAX_RUN_HISTORY];
static int riftEntryCount = 0;
static int bestRiftRound = 0;
static int bestRiftScore = 0;
static AsteroidsRunEntry asteroidsEntries[MAX_RUN_HISTORY];
static int asteroidsEntryCount = 0;
static int asteroids100BestMs[RIFT_DIFFICULTY_COUNT]{};

namespace {
struct BossSpawn {
    unsigned id;
    std::size_t bossIndex;
    bool destroyed = false;
};
RiftBossHistory currentBossHistory;
std::map<std::string, RiftBossRecord> bossRecords;
// Retain the original owner of late shots after a ship's pool slot is reused.
std::vector<BossSpawn> bossSpawns;

BossSpawn* FindBossSpawn(unsigned id) {
    for (auto& spawn : bossSpawns)
        if (spawn.id == id) return &spawn;
    return nullptr;
}
}

const RiftBossRecord* GetRiftBossRecord(const std::string& name) {
    const auto it = bossRecords.find(name);
    return it == bossRecords.end() ? nullptr : &it->second;
}

WingRivalry LastRiftRivalry(const char* ship, const char* pilot) {
    const auto* last = GetRiftRunHistoryEntry(0);
    if (!last || !ship || !*ship || !pilot || !*pilot) return WingRivalry::Neutral;
    const auto& history = last->bossHistory;
    for (const auto& boss : history.bosses) {
        // Older saves only recorded the unique ship name.
        if (boss.name != ship || (!boss.pilot.empty() && boss.pilot != pilot)) continue;
        // A delayed shot can kill the player after the captain goes down.
        if (history.killerBoss == ship) return WingRivalry::KilledPlayer;
        if (boss.defeated > 0) return WingRivalry::DefeatedByPlayer;
    }
    return WingRivalry::Neutral;
}

void ResetRiftBossHistory() {
    currentBossHistory = {};
    bossSpawns.clear();
}

void RecordRiftBossEncounter(unsigned spawnId, const char* name, const char* pilot) {
    if (!spawnId || !name || !*name || FindBossSpawn(spawnId)) return;
    auto& results = currentBossHistory.bosses;
    const auto existing = std::find_if(results.begin(), results.end(),
        [name](const BossRunResult& boss) { return boss.name == name; });
    const auto index = std::size_t(existing - results.begin());
    if (existing == results.end()) results.push_back({name, 0, 0, 0, pilot});
    ++results[index].encountered;
    ++bossRecords[name].encountered;
    bossSpawns.push_back({spawnId, index});
}

void RecordRiftBossDestroyed(unsigned spawnId, bool playerKill) {
    auto* spawn = FindBossSpawn(spawnId);
    if (!spawn || spawn->destroyed) return;
    spawn->destroyed = true;
    auto& boss = currentBossHistory.bosses[spawn->bossIndex];
    if (playerKill) {
        ++boss.defeated;
        ++bossRecords[boss.name].defeated;
    } else {
        ++boss.destroyedByOther;
    }
}

void RecordRiftBossLoss(unsigned sourceSpawnId, unsigned activeBossSpawnId, const std::string& cause) {
    auto& history = currentBossHistory;
    if (!history.causeOfDeath.empty()) return;
    history.causeOfDeath = cause;
    if (const auto* killer = FindBossSpawn(sourceSpawnId)) {
        history.killerBoss = history.bosses[killer->bossIndex].name;
        auto& record = bossRecords.at(history.killerBoss);
        ++record.killedPlayer;
        record.lastKillingBlow = cause;
    }
    if (const auto* active = FindBossSpawn(activeBossSpawnId)) {
        history.bossDuringDeath = history.bosses[active->bossIndex].name;
        if (activeBossSpawnId != sourceSpawnId) {
            auto& record = bossRecords.at(history.bossDuringDeath);
            ++record.playerLostToOther;
            record.lastOtherCause = cause;
        }
    }
}

static void ShiftRiftEntries() {
    for (int i = MAX_RUN_HISTORY - 1; i > 0; i--) {
        riftEntries[i] = riftEntries[i - 1];
    }
}

static void ShiftAsteroidsEntries() {
    for (int i = MAX_RUN_HISTORY - 1; i > 0; i--) {
        asteroidsEntries[i] = asteroidsEntries[i - 1];
    }
}

void InitRunHistory() {
    ResetRiftBossHistory();
    bossRecords.clear();
    riftEntryCount = 0;
    bestRiftRound = 0;
    bestRiftScore = 0;
    asteroidsEntryCount = 0;
    std::fill_n(asteroids100BestMs, RIFT_DIFFICULTY_COUNT, 0);
    for (int i = 0; i < MAX_RUN_HISTORY; i++) {
        riftEntries[i] = {};
        asteroidsEntries[i] = {};
    }
}

int GetRunHistoryCount(RunHistoryMode mode) {
    return mode == RunHistoryMode::RIFT ? riftEntryCount : asteroidsEntryCount;
}

int GetBestRiftRound() {
    int best = bestRiftRound;
    for (int i = 0; i < riftEntryCount; ++i) {
        if (!riftEntries[i].wingLeaderChallenge) best = std::max(best, riftEntries[i].wave);
    }
    return best;
}

void RecordBestRiftRound(int round) {
    bestRiftRound = std::max(bestRiftRound, round);
}

int GetBestRiftScore() {
    return bestRiftScore;
}

const RiftRunEntry* GetRiftRunHistoryEntry(int index) {
    if (index < 0 || index >= riftEntryCount) return nullptr;
    return &riftEntries[index];
}

const AsteroidsRunEntry* GetAsteroidsRunHistoryEntry(int index) {
    if (index < 0 || index >= asteroidsEntryCount) return nullptr;
    return &asteroidsEntries[index];
}

int GetAsteroids100Best(RiftDifficulty difficulty) {
    return asteroids100BestMs[static_cast<int>(difficulty)];
}

bool RecordAsteroids100Best(RiftDifficulty difficulty, int timeMs) {
    auto& best = asteroids100BestMs[static_cast<int>(difficulty)];
    if (timeMs <= 0 || (best > 0 && best <= timeMs)) return false;
    best = timeMs;
    return true;
}

static void SetRiftStats(RiftRunEntry& entry, int wave, int kills, int scrap, float timeSeconds,
                         int score, int peakMultiplier) {
    entry.wave = wave;
    entry.kills = kills;
    entry.score = score;
    entry.peakMultiplier = peakMultiplier;
    entry.scrap = scrap;
    entry.timeSeconds = timeSeconds;
    entry.upgradeCount = std::min(runMods.acquiredCount, MAX_ACQUIRED_UPGRADES);
    std::copy_n(runMods.acquired, entry.upgradeCount, entry.upgrades);
    entry.bossHistory = currentBossHistory;
    if (!entry.wingLeaderChallenge) bestRiftScore = std::max(bestRiftScore, score);
}

void RecordRiftRunHistory(int shipType, int wave, int kills, int scrap, float timeSeconds, int creditsEarned,
                          bool victory, bool wingLeaderChallenge, int score, int peakMultiplier, bool classic) {
    if (timeSeconds < 5.0f) return;

    if (!wingLeaderChallenge) RecordBestRiftRound(std::max(GetBestRiftRound(), wave));
    ShiftRiftEntries();

    RiftRunEntry& entry = riftEntries[0];
    entry.shipType = shipType;
    entry.creditsEarned = creditsEarned;
    entry.victory = victory;
    entry.wingLeaderChallenge = wingLeaderChallenge;
    entry.classic = classic;
    SetRiftStats(entry, wave, kills, scrap, timeSeconds, score, peakMultiplier);

    if (riftEntryCount < MAX_RUN_HISTORY) {
        riftEntryCount++;
    }
}

void UpdateLatestRiftRunHistory(int wave, int kills, int scrap, float timeSeconds, int score, int peakMultiplier) {
    if (riftEntryCount <= 0 || timeSeconds < 5.0f) return;

    RecordBestRiftRound(std::max(GetBestRiftRound(), wave));
    SetRiftStats(riftEntries[0], wave, kills, scrap, timeSeconds, score, peakMultiplier);
}

void RecordAsteroidsRunHistory(int shipType, int score, int scrap, float timeSeconds, int creditsEarned,
                               bool victory, int sprintTimeMs) {
    if (timeSeconds < 5.0f) return;

    ShiftAsteroidsEntries();

    AsteroidsRunEntry& entry = asteroidsEntries[0];
    entry.shipType = shipType;
    entry.score = score;
    entry.scrap = scrap;
    entry.timeSeconds = timeSeconds;
    entry.creditsEarned = creditsEarned;
    entry.victory = victory;
    entry.sprintTimeMs = sprintTimeMs;

    if (asteroidsEntryCount < MAX_RUN_HISTORY) {
        asteroidsEntryCount++;
    }
}

static bool ParseUpgrades(const char* upgradesText, RiftRunEntry& entry) {
    entry.upgradeCount = 0;
    if (!upgradesText || upgradesText[0] == '\0') return true;

    char buffer[512];
    snprintf(buffer, sizeof(buffer), "%s", upgradesText);

    char* token = strtok(buffer, ",");
    while (token && entry.upgradeCount < MAX_ACQUIRED_UPGRADES) {
        int upgradeId = 0;
        int rarity = 0;
        if (sscanf(token, "%d:%d", &upgradeId, &rarity) == 2) {
            entry.upgrades[entry.upgradeCount].upgradeId = upgradeId;
            entry.upgrades[entry.upgradeCount].rarity = static_cast<UpgradeRarity>(rarity);
            entry.upgradeCount++;
        }
        token = strtok(nullptr, ",");
    }
    return true;
}

static bool ParseRiftEntry(const char* value, RiftRunEntry& entry) {
    entry = {};

    char buffer[768];
    snprintf(buffer, sizeof(buffer), "%s", value);

    char* tokens[12];
    int tokenCount = 0;
    char* token = strtok(buffer, "|");
    while (token && tokenCount < 12) {
        tokens[tokenCount++] = token;
        token = strtok(nullptr, "|");
    }

    if (tokenCount < 6) return false;

    entry.shipType = atoi(tokens[0]);
    entry.wave = atoi(tokens[1]);
    entry.kills = atoi(tokens[2]);
    entry.scrap = atoi(tokens[3]);
    entry.timeSeconds = (float)atof(tokens[4]);
    entry.creditsEarned = atoi(tokens[5]);

    if (tokenCount == 6) {
        return true;
    }

    if (tokenCount == 7) {
        if (strchr(tokens[6], ':') != nullptr || strchr(tokens[6], ',') != nullptr) {
            ParseUpgrades(tokens[6], entry);
        } else {
            entry.victory = (atoi(tokens[6]) != 0);
        }
        return true;
    }

    entry.victory = (atoi(tokens[6]) != 0);
    if (tokenCount >= 8) {
        ParseUpgrades(tokens[7], entry);
    }
    if (tokenCount >= 9) entry.wingLeaderChallenge = (atoi(tokens[8]) != 0);
    if (tokenCount >= 12) entry.classic = (atoi(tokens[11]) != 0);
    if (tokenCount >= 11) {
        entry.peakMultiplier = std::clamp(atoi(tokens[10]), 0, arcade::CombatScore::maxMultiplier);
        if (entry.peakMultiplier) entry.score = std::max(0, atoi(tokens[9]));
    }
    return true;
}

static bool ParseAsteroidsEntry(const char* value, AsteroidsRunEntry& entry) {
    entry = {};

    char buffer[256];
    snprintf(buffer, sizeof(buffer), "%s", value);

    char* tokens[7];
    int tokenCount = 0;
    char* token = strtok(buffer, "|");
    while (token && tokenCount < 7) {
        tokens[tokenCount++] = token;
        token = strtok(nullptr, "|");
    }

    if (tokenCount < 5) return false;

    entry.shipType = atoi(tokens[0]);
    entry.score = atoi(tokens[1]);
    entry.scrap = atoi(tokens[2]);
    entry.timeSeconds = (float)atof(tokens[3]);
    entry.creditsEarned = atoi(tokens[4]);

    if (tokenCount >= 6) {
        entry.victory = (atoi(tokens[5]) != 0);
    }
    if (tokenCount >= 7) entry.sprintTimeMs = std::max(0, atoi(tokens[6]));

    return true;
}

// Names and causes are fixed game strings. Unlike the old upgrade rows,
// empty fields matter here (an escort can kill you with a boss still alive).
static RiftBossHistory ParseBossHistory(const char* value) {
    RiftBossHistory history;
    std::istringstream fields(value);
    std::getline(fields, history.causeOfDeath, '|');
    std::getline(fields, history.killerBoss, '|');
    std::getline(fields, history.bossDuringDeath, '|');
    std::string name, counts;
    // Six wing leaders and three bosses at each of the next three tiers.
    constexpr std::size_t rosterSize = 6 + 3 * 3;
    while (history.bosses.size() < rosterSize && std::getline(fields, name, '|') &&
           std::getline(fields, counts, '|')) {
        BossRunResult boss;
        boss.name = name;
        int consumed = 0;
        if (!name.empty() && sscanf(counts.c_str(), "%d,%d,%d%n", &boss.encountered, &boss.defeated,
                                    &boss.destroyedByOther, &consumed) == 3 && boss.encountered > 0 &&
            boss.defeated >= 0 && boss.destroyedByOther >= 0 && boss.defeated <= boss.encountered &&
            boss.destroyedByOther <= boss.encountered - boss.defeated) {
            if (counts[consumed] == ',') boss.pilot = counts.substr(consumed + 1);
            history.bosses.push_back(std::move(boss));
        }
    }
    return history;
}

static void ParseBossRecord(const char* value) {
    std::istringstream fields(value);
    std::string name, counts;
    RiftBossRecord record;
    if (!std::getline(fields, name, '|') || name.empty() || !std::getline(fields, counts, '|') ||
        sscanf(counts.c_str(), "%d,%d,%d,%d", &record.encountered, &record.defeated,
               &record.killedPlayer, &record.playerLostToOther) != 4 ||
        record.encountered <= 0 || record.defeated < 0 || record.defeated > record.encountered ||
        record.killedPlayer < 0 || record.killedPlayer > record.encountered ||
        record.playerLostToOther < 0 || record.playerLostToOther > record.encountered) return;
    std::getline(fields, record.lastKillingBlow, '|');
    std::getline(fields, record.lastOtherCause, '|');
    bossRecords[name] = std::move(record);
}

void AppendBossHistorySaveLines(std::string& text) {
    std::ostringstream rows;
    for (int i = 0; i < riftEntryCount; ++i) {
        const auto& history = riftEntries[i].bossHistory;
        if (history.bosses.empty() && history.causeOfDeath.empty()) continue;
        rows << "riftBossHistory" << i << '=' << history.causeOfDeath << '|'
             << history.killerBoss << '|' << history.bossDuringDeath;
        for (const auto& boss : history.bosses)
            rows << '|' << boss.name << '|' << boss.encountered << ',' << boss.defeated
                 << ',' << boss.destroyedByOther << ',' << boss.pilot;
        rows << '\n';
    }
    int index = 0;
    for (const auto& [name, record] : bossRecords) {
        rows << "riftBossRecord" << index++ << '=' << name << '|' << record.encountered << ','
             << record.defeated << ',' << record.killedPlayer << ',' << record.playerLostToOther
             << '|' << record.lastKillingBlow << '|' << record.lastOtherCause << '\n';
    }
    text += rows.str();
}

static void AppendRiftSaveLines(char* text, int* offset, size_t capacity) {
    *offset += snprintf(text + *offset, capacity - (size_t)*offset, "riftRunHistoryCount=%d\n", riftEntryCount);

    for (int i = 0; i < riftEntryCount; i++) {
        const RiftRunEntry& entry = riftEntries[i];
        char upgradesText[512] = { 0 };
        int upgradeOffset = 0;

        for (int j = 0; j < entry.upgradeCount; j++) {
            if (j > 0) {
                upgradeOffset += snprintf(
                    upgradesText + upgradeOffset,
                    sizeof(upgradesText) - (size_t)upgradeOffset,
                    ","
                );
            }
            upgradeOffset += snprintf(
                upgradesText + upgradeOffset,
                sizeof(upgradesText) - (size_t)upgradeOffset,
                "%d:%d",
                entry.upgrades[j].upgradeId,
                static_cast<int>(entry.upgrades[j].rarity)
            );
        }

        *offset += snprintf(
            text + *offset,
            capacity - (size_t)*offset,
            "riftRunHistory%d=%d|%d|%d|%d|%.1f|%d|%d|%s|%d|%d|%d|%d\n",
            i,
            entry.shipType,
            entry.wave,
            entry.kills,
            entry.scrap,
            entry.timeSeconds,
            entry.creditsEarned,
            entry.victory ? 1 : 0,
            upgradesText[0] ? upgradesText : "-",
            entry.wingLeaderChallenge ? 1 : 0,
            entry.score,
            entry.peakMultiplier,
            entry.classic ? 1 : 0
        );
    }
}

static void AppendAsteroidsSaveLines(char* text, int* offset, size_t capacity) {
    *offset += snprintf(
        text + *offset,
        capacity - (size_t)*offset,
        "asteroidsRunHistoryCount=%d\n",
        asteroidsEntryCount
    );

    for (int i = 0; i < asteroidsEntryCount; i++) {
        const AsteroidsRunEntry& entry = asteroidsEntries[i];
        *offset += snprintf(
            text + *offset,
            capacity - (size_t)*offset,
            "asteroidsRunHistory%d=%d|%d|%d|%.1f|%d|%d|%d\n",
            i,
            entry.shipType,
            entry.score,
            entry.scrap,
            entry.timeSeconds,
            entry.creditsEarned,
            entry.victory ? 1 : 0,
            entry.sprintTimeMs
        );
    }
}

bool TryParseRunHistoryKey(const char* key, const char* value) {
    int difficulty;
    char suffix;
    if (sscanf(key, "asteroids100Best%d%c", &difficulty, &suffix) == 1 &&
        difficulty >= 0 && difficulty < RIFT_DIFFICULTY_COUNT) {
        asteroids100BestMs[difficulty] = std::max(0, atoi(value));
        return true;
    }
    if (strcmp(key, "bestRiftRound") == 0) {
        bestRiftRound = std::max(0, atoi(value));
        return true;
    }
    if (strcmp(key, "bestRiftScore") == 0) {
        bestRiftScore = std::max(bestRiftScore, atoi(value));
        return true;
    }

    if (strcmp(key, "riftRunHistoryCount") == 0 || strcmp(key, "runHistoryCount") == 0) {
        riftEntryCount = atoi(value);
        if (riftEntryCount < 0) riftEntryCount = 0;
        if (riftEntryCount > MAX_RUN_HISTORY) riftEntryCount = MAX_RUN_HISTORY;
        return true;
    }

    if (strcmp(key, "asteroidsRunHistoryCount") == 0) {
        asteroidsEntryCount = atoi(value);
        if (asteroidsEntryCount < 0) asteroidsEntryCount = 0;
        if (asteroidsEntryCount > MAX_RUN_HISTORY) asteroidsEntryCount = MAX_RUN_HISTORY;
        return true;
    }

    int index = 0;
    if (sscanf(key, "riftBossRecord%d%c", &index, &suffix) == 1) {
        if (index >= 0) ParseBossRecord(value);
        return true;
    }
    if (sscanf(key, "riftBossHistory%d%c", &index, &suffix) == 1) {
        if (index >= 0 && index < MAX_RUN_HISTORY) riftEntries[index].bossHistory = ParseBossHistory(value);
        return true;
    }
    if (sscanf(key, "riftRunHistory%d", &index) == 1 || sscanf(key, "runHistory%d", &index) == 1) {
        if (index < 0 || index >= MAX_RUN_HISTORY) return true;

        RiftRunEntry entry = {};
        if (ParseRiftEntry(value, entry)) {
            riftEntries[index] = entry;
            if (!entry.wingLeaderChallenge) bestRiftScore = std::max(bestRiftScore, entry.score);
        }
        return true;
    }

    if (sscanf(key, "asteroidsRunHistory%d", &index) == 1) {
        if (index < 0 || index >= MAX_RUN_HISTORY) return true;

        AsteroidsRunEntry entry = {};
        if (ParseAsteroidsEntry(value, entry)) {
            asteroidsEntries[index] = entry;
        }
        return true;
    }

    return false;
}

void AppendRunHistorySaveLines(char* text, int* offset, size_t capacity) {
    for (int difficulty = 0; difficulty < RIFT_DIFFICULTY_COUNT; ++difficulty) {
        *offset += snprintf(text + *offset, capacity - (size_t)*offset, "asteroids100Best%d=%d\n",
                            difficulty, asteroids100BestMs[difficulty]);
    }
    *offset += snprintf(text + *offset, capacity - (size_t)*offset, "bestRiftRound=%d\n", GetBestRiftRound());
    *offset += snprintf(text + *offset, capacity - (size_t)*offset, "bestRiftScore=%d\n", GetBestRiftScore());
    AppendRiftSaveLines(text, offset, capacity);
    AppendAsteroidsSaveLines(text, offset, capacity);
}
