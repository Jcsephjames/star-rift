#pragma once
#include "enemies.hpp"
#include "hall/flightRecording.hpp"
#include "riftEquipment.hpp"
#include "runHistory.hpp"
#include <array>
#include <bitset>
#include <fstream>
#include <string>
#include <vector>

namespace deckInterior {
struct Find { riftGear::Kind kind; std::string pilot; int wave; };

inline std::vector<Find> capturedParts() {
    using riftGear::Kind;
    const Find parts[] = {
        {Kind::Cloak, captainWard.name, RIFT_BOSS_WAVE},
        {Kind::Siege, captainRusk.name, RIFT_BOSS_WAVE},
        {Kind::Swarm, captainVex.name, RIFT_BOSS_WAVE},
        {Kind::Relay, captainKeel.name, RIFT_ADMIRAL_WAVE},
        {Kind::Drive, captainHolt.name, RIFT_ADMIRAL_WAVE},
        {Kind::Siphon, captainAsh.name, RIFT_ADMIRAL_WAVE}
    };
    std::bitset<std::size(parts)> found;
    // Installed equipment survives in the profile even when logs are missing.
    for (int i=0; i<GetRunHistoryCount(RunHistoryMode::RIFT); ++i) {
        const auto* run=GetRiftRunHistoryEntry(i);
        if (!run || run->wingLeaderChallenge || run->classic) continue;
        for (int j=0; j<run->upgradeCount; ++j)
            for (size_t k=0; k<std::size(parts); ++k)
                if (run->upgrades[j].upgradeId==riftGear::id(parts[k].kind)) found.set(k);
    }
    // Capture precedes the install/salvage choice. Both leave parts on the bench.
    std::array<std::string,9> row;
    std::string line;
    for (const auto& path : passage::recordings()) {
        if (found.all()) break;
        if (path.find("-rift-")==path.npos) continue;
        std::ifstream input(path);
        if (!std::getline(input,line) || !std::getline(input,line) ||
            !flightFrames::split(line,row) || row[2]!="run_start" || row[3]!="rift") continue;
        decltype(found) captured;
        while (std::getline(input,line)) {
            if (line.find("equipment_captured")==line.npos && line.find("settings")==line.npos &&
                line.find("run_end")==line.npos) continue;
            if (!flightFrames::split(line,row)) break;
            if (row[2]=="settings" && ((row[3]=="spawns" && row[8]=="1") ||
                                      (row[3]=="draft" && row[4]=="classic"))) break;
            if (row[2]=="equipment_captured") {
                for (size_t k=0; k<std::size(parts); ++k)
                    if (row[4]==riftGear::name(parts[k].kind) && row[3]==parts[k].pilot) captured.set(k);
            }
            if (row[2]=="run_end") {
                if (row[3]=="victory" || row[3]=="death") found |= captured;
                break;
            }
        }
    }
    std::vector<Find> result;
    for (size_t k=0; k<std::size(parts); ++k)
        if (found[k]) result.push_back(parts[k]);
    return result;
}
} // namespace deckInterior
