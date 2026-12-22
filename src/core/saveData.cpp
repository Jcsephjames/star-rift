#include "saveData.hpp"
#include "academy.hpp"
#include "savePaths.hpp"
#include "arcadeCosmox.hpp"
#include "arcadeEquipment.hpp"
#include "fusionDiscovery.hpp"
#include "textures.hpp"
#include "globals.hpp"
#include "unlocks.hpp"
#include "player.hpp"
#include "metaProgression.hpp"
#include "runHistory.hpp"
#include "difficulty.hpp"
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string_view>

static constexpr int CURRENT_SHIP_LAYOUT = 1;
static_assert(MAX_SHIPS==cosmox::shipCount);

// Preserve an unrecognised or truncated workshop record when saving other
// progress. Never substitute an empty inventory for a paid one.
static std::string unreadCosmox;

static void LoadCosmox(const std::string& rows) {
    using namespace cosmox;
    auto& profile=arcadeCosmox::profile;
    if (!rows.empty()) {
        auto loaded=arcadeCosmox::stock();
        std::istringstream input(rows);
        int version=0;
        if ((input>>version) && version==1 && profileData::readInventory(loaded,input)) {
            profile=std::move(loaded);
        } else {
            unreadCosmox=rows;
            profile.writable=false;
            TraceLog(LOG_WARNING,"Preserving unreadable CosmoX inventory");
        }
    } else {
        // Honour purchases from the retired shop once. The active combination
        // becomes an editable design, and removing it stays removed on reload.
        if (IsMetaOwned(META_CRIMSON_HULL)) profile.owned[1]=true;
        if (IsMetaOwned(META_GOLD_HULL)) profile.owned[3]=true;
        if (IsMetaOwned(META_NEON_TRAIL)) profile.owned[5]=true;
        Paint grants;
        for (auto [item,style] : {std::pair{META_ION_TRAIL,1}, {META_EMBER_TRAIL,2}, {META_NEON_TRAIL,3}}) {
            if (!IsMetaOwned(item)) continue;
            grants.trail=style;
            profileData::importEffects(profile,grants);
        }
        if (IsMetaOwned(META_SALVAGE_SIGNAL)) {
            grants.victory=1;
            profileData::importEffects(profile,grants);
        }
        // Hazard paint is the Industrial collection, available to every pilot.
        for (int i=0;i<shipCount && GetMetaEnabledBitmask();++i) {
            auto p=factoryPaint(i);
            if (IsMetaEnabled(META_HAZARD_PAINT)) p=presets[3].paint;
            if (IsMetaEnabled(META_GOLD_HULL)) {
                p.preset=-1;
                p.colors[0]={255,195,54,255};
                p.colors[1]={255,223,126,255};
                p.metal=.94f;
            } else if (IsMetaEnabled(META_CRIMSON_HULL)) {
                p.preset=-1;
                p.colors[0]={176,26,40,255};
                p.colors[1]={255,90,90,255};
            }
            if (IsMetaEnabled(META_ION_TRAIL)) { p.trail=1; p.trailColor={97,139,255,255}; }
            if (IsMetaEnabled(META_EMBER_TRAIL)) { p.trail=2; p.trailColor={255,128,48,255}; }
            if (IsMetaEnabled(META_NEON_TRAIL)) { p.trail=3; p.trailColor={114,255,171,255}; }
            if (p.trail) p.colors[4]=p.trailColor;
            if (IsMetaEnabled(META_SALVAGE_SIGNAL)) { p.victory=1; p.victoryColor={255,213,80,255}; }
            profile.store(i,0,"Arcade original",p);
        }
    }
    profile.wins=riftVictories;
    profile.credits=playerCredits;
}

// Pre-collection profiles kept ingredients in run history, but that alone
// can't distinguish "Keep both" from an actual combination. Only import
// explicit confirmations from the local Arcade log, once per legacy save.
static void RecoverFusionDiscoveries() {
    using namespace riftGear;
    const auto directory = std::string(savePaths::directory) + "playtest-logs";
    if (!DirectoryExists(directory.c_str())) return;
    const auto files = LoadDirectoryFilesEx(directory.c_str(), ".csv", false);
    for (unsigned i = 0; i < files.count && !fusionDiscoveries.all(); ++i) {
        const auto path = files.paths[i];
        const std::string_view file = GetFileName(path);
        if (file.substr(0,4) != "run-" || (file.find("-rift-") == file.npos &&
            file.find("-wing_leader-") == file.npos)) continue;
        std::ifstream log(path);
        char row[2048];
        constexpr std::string_view header = "time_s,wave,event,kind,subject,";
        if (!log.getline(row,sizeof row) || std::string_view(row).substr(0,header.size()) != header) continue;
        while (log.getline(row,sizeof row)) {
            const std::string_view line(row);
            constexpr std::string_view accepted = "\"fusion_combined\",\"";
            const auto time = line.find(',');
            if (time == line.npos) continue;
            const auto wave = line.find(',',time+1);
            if (wave == line.npos || line.substr(wave+1,accepted.size()) != accepted) continue;
            const auto start = wave+1+accepted.size();
            const auto end = line.find("\",",start);
            if (end == line.npos) continue;
            const auto recipe = line.substr(start,end-start);
            for (unsigned j=0; j<fusionRecipes.size(); ++j)
                if (recipe == fusionRecipes[j].name) fusionDiscoveries.set(j);
        }
    }
    UnloadDirectoryFiles(files);
}

static void LoadShipEquipment(int type, const char* value) {
    // Round-trip pre-draft loadouts for older builds. Arcade no longer equips these.
    // Reject the whole row if a slot is missing, unknown or unusable on this hull.
    campaign::Loadout fit;
    for (int slot = 0; slot < campaign::equipmentSlotCount; ++slot) {
        if (slot && *value++ != ',') return;
        char* end;
        const long id = std::strtol(value, &end, 10);
        if (end == value || id < 0 || id >= int(campaign::Module::Count)) return;
        fit.slots[slot] = campaign::Module(id);
        value = end;
    }
    if (!*value && arcade::validLoadout(type, fit)) arcade::loadouts[type] = fit;
}

static int UnlockedShipsBitmask() {
    int mask = 0;
    for (int i = 0; i < MAX_SHIPS; i++) {
        if (shipUnlocked[i]) {
            mask |= (1 << i);
        }
    }
    return mask;
}

static void ApplyUnlockedBitmask(int mask) {
    for (int i = 0; i < MAX_SHIPS; i++) {
        shipUnlocked[i] = (mask & (1 << i)) != 0;
    }
    // Older masks have no bits for newly added starters.
    InitDefaultUnlocks();
}

static void MigrateShipLayoutV1() {
    bool unlocked[4];
    int scores[4];
    float times[4];
    int kills[4];

    for (int i = 0; i < 4; i++) {
        unlocked[i] = shipUnlocked[5 + i];
        scores[i] = shipHighScores[5 + i];
        times[i] = shipPlayTime[5 + i];
        kills[i] = shipKills[5 + i];
    }

    // Old: 5 Death Fighter, 6 Slasher, 7 Falcon, 8 Ship Two
    shipUnlocked[5] = unlocked[3];
    shipUnlocked[6] = unlocked[0];
    shipUnlocked[7] = unlocked[1];
    shipUnlocked[8] = unlocked[2];

    shipHighScores[5] = scores[3];
    shipHighScores[6] = scores[0];
    shipHighScores[7] = scores[1];
    shipHighScores[8] = scores[2];

    shipPlayTime[5] = times[3];
    shipPlayTime[6] = times[0];
    shipPlayTime[7] = times[1];
    shipPlayTime[8] = times[2];

    shipKills[5] = kills[3];
    shipKills[6] = kills[0];
    shipKills[7] = kills[1];
    shipKills[8] = kills[2];

    switch (starshipType) {
        case 5: starshipType = 6; break;
        case 6: starshipType = 7; break;
        case 7: starshipType = 8; break;
        case 8: starshipType = 5; break;
        default: break;
    }
}

void LoadGameData() {
    arcadeCosmox::profile=arcadeCosmox::stock();
    unreadCosmox.clear();
    shipStyle = ShipStyle::Modern;
    arcadeModels = defaultArcadeModels;
    showFps = false;
    arcade::loadouts = {};
    riftGear::cardsEnabled = true;
    riftGear::fusionDiscoveries.reset();
    academy::completedLessons = 0;
    playerCredits = 0;
    InitMetaProgression();
    InitDefaultUnlocks();
    InitRunHistory();

    savePaths::prepare();
    if (!savePaths::recover(savePaths::arcade) || !FileExists(savePaths::arcade)) {
        return;
    }

    char* text = LoadFileText(savePaths::arcade);
    if (!text) {
        return;
    }

    int shipLayoutVersion = 0;
    bool hasDiscoveries = false;
    int ownedMask = 0, enabledMask = 0;
    std::string cosmoxRows;
    // Run history tokenizes each record internally, so keep our line cursor separate.
    char* line = text;
    while (line) {
        char* next = strchr(line, '\n');
        if (next) *next++ = '\0';
        char key[64];
        char value[768];
        if (strncmp(line,"cosmox=",7)==0) {
            cosmoxRows.append(line+7);
            cosmoxRows+='\n';
        } else if (strncmp(line, "riftBoss", 8) == 0) {
            // Boss records contain spaces and empty fields. Keep the entire line.
            if (char* fields = strchr(line, '=')) {
                *fields++ = '\0';
                fields[strcspn(fields, "\r")] = '\0';
                TryParseRunHistoryKey(line, fields);
            }
        } else if (sscanf(line, "%63[^=]=%767s", key, value) == 2) {
            if (strcmp(key, "debugging") == 0) {
                debugging = (strcmp(value, "1") == 0);
            } else if (strcmp(key, "enemyDebugging") == 0) {
                enemyDebugging = (strcmp(value, "1") == 0);
            } else if (strcmp(key, "starshipType") == 0) {
                starshipType = atoi(value);
            } else if (strcmp(key, "directionPointerOn") == 0) {
                directionPointerOn = (strcmp(value, "1") == 0);
            } else if (strcmp(key, "showFps") == 0) {
                showFps = (strcmp(value, "1") == 0);
            } else if (strcmp(key, "equipmentCards") == 0) {
                riftGear::cardsEnabled = strcmp(value, "0") != 0;
            } else if (strcmp(key, "academyLessons") == 0) {
                char* end;
                const auto mask = std::strtoul(value, &end, 10);
                if (end != value && !*end && mask < (1u << academy::count))
                    academy::completedLessons = static_cast<unsigned>(mask);
            } else if (strcmp(key, "fusionDiscoveries") == 0) {
                hasDiscoveries = true;
                char* end;
                const auto mask = std::strtoul(value,&end,10);
                if (end != value && !*end && mask < (1ul << riftGear::fusionRecipes.size()))
                    riftGear::fusionDiscoveries = mask;
            } else if (strcmp(key, "asteroidsOn") == 0) {
                asteroidsOn = (strcmp(value, "1") == 0);
            } else if (strcmp(key, "asteroidSpawnInterval") == 0) {
                asteroidSpawnInterval = (float)atof(value);
            } else if (strcmp(key, "runDifficulty") == 0) {
                int diff = atoi(value);
                if (diff >= 0 && diff < RIFT_DIFFICULTY_COUNT) {
                    runDifficulty = static_cast<RiftDifficulty>(diff);
                }
            } else if (strcmp(key, "highScoreQuickPlay") == 0) {
                highScoreQuickPlay = atoi(value);
            } else if (strcmp(key, "highScoreAsteroids") == 0) {
                highScoreAsteroids = atoi(value);
            } else if (strcmp(key, "totalShipsDestroyed") == 0) {
                totalShipsDestroyed = atoi(value);
            } else if (strcmp(key, "playerCredits") == 0) {
                playerCredits = atoi(value);
            } else if (strcmp(key, "riftVictories") == 0) {
                riftVictories = atoi(value);
            } else if (strcmp(key, "asteroidsVictories") == 0) {
                asteroidsVictories = atoi(value);
            } else if (strcmp(key, "metaOwned") == 0) {
                ownedMask = atoi(value);
            } else if (strcmp(key, "metaEnabled") == 0) {
                enabledMask = atoi(value);
            } else if (strcmp(key, "unlockedShips") == 0) {
                ApplyUnlockedBitmask(atoi(value));
            } else if (strcmp(key, "shipLayoutVersion") == 0) {
                shipLayoutVersion = atoi(value);
            } else if (strcmp(key, "masterVolume") == 0) {
                masterVolume = (float)atof(value);
            } else if (strcmp(key, "sfxVolume") == 0) {
                sfxVolume = (float)atof(value);
            } else if (strcmp(key, "musicVolume") == 0) {
                musicVolume = (float)atof(value);
            } else if (strcmp(key, "arcadeModels") == 0) {
                arcadeModels = strcmp(value, "0") != 0;
            } else if (strcmp(key, "shipStyle") == 0) {
                if (strcmp(value, "classic") == 0) shipStyle = ShipStyle::Classic;
                else if (strcmp(value, "retro-original") == 0) shipStyle = ShipStyle::Retro;
                else if (strcmp(value, "steampunk-original") == 0) shipStyle = ShipStyle::Steampunk;
                // Older builds called the current faction artwork "steampunk".
                else shipStyle = ShipStyle::Modern;
            } else if (strcmp(key, "audioMuted") == 0) {
                audioMuted = (strcmp(value, "1") == 0);
            } else if (TryParseRunHistoryKey(key, value)) {
                // handled by run history
            } else {
                for (int i = 0; i < MAX_SHIPS; i++) {
                    char highKey[32];
                    char playKey[32];
                    char killsKey[32];
                    char loadoutKey[32];
                    snprintf(highKey, sizeof(highKey), "ship%dHighScore", i);
                    snprintf(playKey, sizeof(playKey), "ship%dPlayTime", i);
                    snprintf(killsKey, sizeof(killsKey), "ship%dKills", i);
                    snprintf(loadoutKey, sizeof(loadoutKey), "ship%dLoadout", i);
                    if (strcmp(key, highKey) == 0) {
                        shipHighScores[i] = atoi(value);
                    } else if (strcmp(key, playKey) == 0) {
                        shipPlayTime[i] = (float)atof(value);
                    } else if (strcmp(key, killsKey) == 0) {
                        shipKills[i] = atoi(value);
                    } else if (strcmp(key, loadoutKey) == 0) {
                        LoadShipEquipment(i, value);
                    }
                }
            }
        }
        line = next;
    }

    UnloadFileText(text);

    if (!hasDiscoveries) RecoverFusionDiscoveries();

    ApplyMetaOwnedBitmask(ownedMask);
    ApplyMetaEnabledBitmask(enabledMask);
    // The next save writes only cosmetic bits, so each retired purchase is refunded once.
    constexpr struct { int bit; int cost; } retiredUpgrades[] = {
        {2, 1000}, {5, 1250}, {6, 1100}, {7, 1500}
    };
    if (ownedMask >= 0) {
        for (const auto& upgrade : retiredUpgrades) {
            if (ownedMask & (1 << upgrade.bit))
                playerCredits = playerCredits > INT_MAX - upgrade.cost ? INT_MAX : playerCredits + upgrade.cost;
        }
    }

    LoadCosmox(cosmoxRows);
    if (shipLayoutVersion < 1) MigrateShipLayoutV1();

    if (starshipType < 0 || starshipType >= MAX_SHIPS) {
        starshipType = 0;
    }
    if (asteroidSpawnInterval < 0.5f) {
        asteroidSpawnInterval = 0.5f;
    } else if (asteroidSpawnInterval > 10.0f) {
        asteroidSpawnInterval = 10.0f;
    }
    if (masterVolume < 0.0f) masterVolume = 0.0f;
    else if (masterVolume > 1.0f) masterVolume = 1.0f;
    if (sfxVolume < 0.0f) sfxVolume = 0.0f;
    else if (sfxVolume > 1.0f) sfxVolume = 1.0f;
    if (musicVolume < 0.0f) musicVolume = 0.0f;
    else if (musicVolume > 1.0f) musicVolume = 1.0f;

    if (!IsShipUnlocked(starshipType)) {
        for (int i = 0; i < MAX_SHIPS; i++) {
            if (IsShipUnlocked(i)) {
                starshipType = i;
                break;
            }
        }
    }

#ifndef DEV_BUILD
    debugging = false;
    enemyDebugging = false;
    asteroidsOn = true;
    asteroidSpawnInterval = 5.0f;
#endif
}

static bool WriteGameData(const cosmox::Profile& inventory,int credits) {
    starshipType = player.starshipType;

#ifndef DEV_BUILD
    const int saveDebugging = 0;
    const int saveEnemyDebugging = 0;
    const int saveAsteroidsOn = 1;
    const float saveAsteroidSpawnInterval = 5.0f;
#else
    const int saveDebugging = debugging ? 1 : 0;
    const int saveEnemyDebugging = enemyDebugging ? 1 : 0;
    const int saveAsteroidsOn = asteroidsOn ? 1 : 0;
    const float saveAsteroidSpawnInterval = asteroidSpawnInterval;
#endif

    // Reserve room for each equipment row in addition to the existing run history.
    char text[8192 + MAX_SHIPS * (32 + 11 * campaign::equipmentSlotCount)];
    int offset = snprintf(text, sizeof(text),
        "debugging=%d\n"
        "enemyDebugging=%d\n"
        "starshipType=%d\n"
        "directionPointerOn=%d\n"
        "showFps=%d\n"
        "equipmentCards=%d\n"
        "fusionDiscoveries=%lu\n"
        "academyLessons=%u\n"
        "asteroidsOn=%d\n"
        "asteroidSpawnInterval=%.1f\n"
        "runDifficulty=%d\n"
        "highScoreQuickPlay=%d\n"
        "highScoreAsteroids=%d\n"
        "totalShipsDestroyed=%d\n"
        "playerCredits=%d\n"
        "riftVictories=%d\n"
        "asteroidsVictories=%d\n"
        "metaOwned=%d\n"
        "metaEnabled=%d\n"
        "unlockedShips=%d\n"
        "shipLayoutVersion=%d\n"
        "masterVolume=%.1f\n"
        "sfxVolume=%.1f\n"
        "musicVolume=%.1f\n"
        "audioMuted=%d\n"
        "arcadeModels=%d\n"
        "shipStyle=%s\n",
        saveDebugging,
        saveEnemyDebugging,
        starshipType,
        directionPointerOn ? 1 : 0,
        showFps ? 1 : 0,
        riftGear::cardsEnabled ? 1 : 0,
        riftGear::fusionDiscoveries.to_ulong(),
        academy::completedLessons,
        saveAsteroidsOn,
        saveAsteroidSpawnInterval,
        static_cast<int>(runDifficulty),
        highScoreQuickPlay,
        highScoreAsteroids,
        totalShipsDestroyed,
        credits,
        riftVictories,
        asteroidsVictories,
        GetMetaOwnedBitmask(),
        GetMetaEnabledBitmask(),
        UnlockedShipsBitmask(),
        CURRENT_SHIP_LAYOUT,
        masterVolume,
        sfxVolume,
        musicVolume,
        audioMuted ? 1 : 0,
        arcadeModels ? 1 : 0,
        shipStyle == ShipStyle::Modern ? "modern" :
        shipStyle == ShipStyle::Classic ? "classic" :
            (shipStyle == ShipStyle::Retro ? "retro-original" : "steampunk-original")
    );

    for (int i = 0; i < MAX_SHIPS; i++) {
        offset += snprintf(text + offset, sizeof(text) - (size_t)offset,
            "ship%dHighScore=%d\n"
            "ship%dPlayTime=%.1f\n"
            "ship%dKills=%d\n",
            i, shipHighScores[i],
            i, shipPlayTime[i],
            i, shipKills[i]
        );
        const auto& fit = arcade::loadouts[i];
        if (fit.empty()) continue;
        offset += snprintf(text + offset, sizeof(text) - (size_t)offset, "ship%dLoadout=", i);
        for (int slot = 0; slot < campaign::equipmentSlotCount; ++slot) {
            offset += snprintf(text + offset, sizeof(text) - (size_t)offset, "%d%c",
                int(fit.slots[slot]), slot + 1 == campaign::equipmentSlotCount ? '\n' : ',');
        }
    }

    AppendRunHistorySaveLines(text, &offset, sizeof(text));
    // Keep variable-length encounter records off the Vita's stack.
    std::string save(text);
    AppendBossHistorySaveLines(save);

    std::ostringstream data;
    if (unreadCosmox.empty()) {
        data<<"1 ";
        if (!cosmox::profileData::writeInventory(inventory,data)) return false;
    }
    std::istringstream rows(unreadCosmox.empty()?data.str():unreadCosmox);
    std::string row;
    while (std::getline(rows,row)) save+="cosmox="+row+'\n';

    // Ownership, equipped slots and the wallet are replaced together. A
    // failed write must leave both the old save and live balance intact.
    const auto pending = std::string(savePaths::arcade) + ".tmp";
    std::ofstream out(pending);
    out << save;
    out.close();
    return out && savePaths::replace(pending.c_str(), savePaths::arcade);
}

void SaveGameData() {
    if (!WriteGameData(arcadeCosmox::profile,playerCredits))
        TraceLog(LOG_WARNING,"Could not write Arcade save");
}

bool arcadeCosmox::commit(const cosmox::Profile& next) {
    using namespace cosmox;
    if (!profile.writable || !next.writable || next.credits<0) return false;
    // Price the change from the live wallet. A stale editor can neither
    // overwrite an award from a run nor grant itself a preview unlock.
    int charge=0;
    for (int i=0;i<paletteCount;++i) {
        const bool owned=profile.owns(i) || (i==precision && riftVictories>=10);
        if (owned && !next.owns(i)) return false;
        if (!owned && next.owns(i)) charge+=palettes[i].price;
    }
    for (auto kind : {EffectKind::Exhaust,EffectKind::Trail,EffectKind::Victory}) {
        for (int i=0;i<effectCount(kind);++i) {
            if (profile.owns(kind,i) && !next.owns(kind,i)) return false;
            if (!profile.owns(kind,i) && next.owns(kind,i)) charge+=effectItem(kind,i).price;
        }
    }
    if (playerCredits<charge || next.credits!=playerCredits-charge ||
        !WriteGameData(next,next.credits)) return false;
    profile=next;
    playerCredits=next.credits;
    return true;
}

void UpdateHighScores() {
    bool updated = false;

    if (asteroidsMode) {
        if (currentRun.score > highScoreAsteroids) {
            highScoreAsteroids = currentRun.score;
            updated = true;
        }
        int shipIdx = player.starshipType;
        if (shipIdx >= 0 && shipIdx < MAX_SHIPS) {
            if (currentRun.score > shipHighScores[shipIdx]) {
                shipHighScores[shipIdx] = currentRun.score;
                updated = true;
            }
        }
    } else if (!wingLeaderChallenge && currentRun.time > 0.0f) {
        int survivalSeconds = (int)currentRun.time;
        if (survivalSeconds > highScoreQuickPlay) {
            highScoreQuickPlay = survivalSeconds;
            updated = true;
        }
    }

    if (updated) {
        SaveGameData();
    }
}

void UpdateShipStats(float deltaTime) {
    int shipIdx = player.starshipType;
    if (shipIdx >= 0 && shipIdx < MAX_SHIPS) {
        shipPlayTime[shipIdx] += deltaTime;
    }
}
