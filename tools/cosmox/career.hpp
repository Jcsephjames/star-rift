#pragma once

#include "designs.hpp"
#include <fstream>

namespace cosmox::profileData {
struct Career {
    int bestWave = 0, melee = 0;
    bool victory = false, ghost = false, hasWinCount = false;
    unsigned admirals = 0;
};

// Read only the prefix of the fixed Arcade event schema. The game quotes
// event, kind and subject, and none of the relevant ship names contain commas.
inline void readRun(const std::string& path, Profile& profile, Career& career) {
    std::ifstream log(path);
    std::string line;
    std::getline(log, line);
    if (line.find("time_s,wave,event,kind,subject,amount,raw,shield,context,") != 0) return;
    int ship = -1, previousWave = 0, cleanWaves = 0;
    bool damaged = false;
    Career run;
    while (std::getline(log, line)) {
        std::string_view row = line;
        auto field = [&row]() {
            const auto comma = row.find(',');
            const auto item = row.substr(0, comma);
            row.remove_prefix(comma == row.npos ? row.size() : comma + 1);
            return item;
        };
        field();
        const auto number = field();
        const auto event = field();
        const auto kind = field();
        auto subject = field();
        if (subject.size() >= 2 && subject.front() == '"' && subject.back() == '"')
            subject = subject.substr(1, subject.size() - 2);
        if (event == "\"run_start\"") {
            if (kind != "\"rift\"") return;
            if (subject == "Quick Draft") subject = "Dispatch";
            for (int i = 0; i < shipCount; ++i) if (subject == ships[i].name) ship = i;
        }
        if (ship < 0) return;
        if (event == "\"settings\"" && kind == "\"spawns\"") {
            field(); field(); field();
            if (field() == "1") return; // Debug flight.
        } else if (event == "\"wave_start\"") {
            int wave;
            if (!(std::istringstream(std::string(number)) >> wave) || wave <= 0) return;
            if (previousWave > 0 && wave == previousWave + 1 && !damaged) ++cleanWaves;
            else cleanWaves = 0;
            run.ghost |= cleanWaves >= 5;
            run.bestWave = std::max(run.bestWave, wave);
            previousWave = wave;
            damaged = false;
        } else if (event == "\"player_hit\"") {
            // Amount is actual hull loss after shielding. Any positive loss spoils the wave.
            if (field() != "0") damaged = true;
        } else if (event == "\"kill\"") {
            if ((kind == "\"ram\"" || kind == "\"blades\"") &&
                subject.find("asteroid") == subject.npos && subject.find("meteor") == subject.npos)
                ++run.melee;
            if (subject == "Daybreak") run.admirals |= 1;
            if (subject == "Iron Edict") run.admirals |= 2;
            if (subject == "Gilt Talon") run.admirals |= 4;
        } else if (event == "\"victory\"") {
            run.victory = true;
        } else if (event == "\"run_end\"") {
            // A win followed by a survival death is still one winning sortie.
            auto& stats = profile.stats[ship];
            ++stats.sorties;
            if (run.victory) {
                ++stats.wins;
                if (!career.hasWinCount) ++profile.wins;
            }
            career.victory |= run.victory;
            career.ghost |= run.ghost;
            career.bestWave = std::max(career.bestWave, run.bestWave);
            career.admirals |= run.admirals;
            career.melee += run.melee;
            return;
        }
    }
}

inline void applyCareer(Profile& profile,const Career& career) {
    for (int i=0;i<shipCount;++i) {
        profile.unlocked[i]={career.victory,profile.stats[i].kills>=1000,career.melee>=100,
                             career.ghost,career.bestWave>=40,career.bestWave>=60,career.admirals==7};
        auto& collections=profile.collectionUnlocked[i];
        collections.fill(true);
        collections[1]=career.victory;
        collections[7]=career.bestWave>=40;
        collections[8]=profile.stats[i].sorties>=25;
        collections[10]=career.melee>=100;
    }
    if (profile.wins>=10) profile.owned[precision]=true;
}
} // namespace cosmox::profileData
