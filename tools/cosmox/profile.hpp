#pragma once

#include "career.hpp"
#include <filesystem>
#include <unistd.h>
#include <utility>

namespace cosmox {
namespace profileData {
namespace fs = std::filesystem;
inline const fs::path looks = "build/cosmox/designs-v3.txt";
inline const fs::path previousLooks = "build/cosmox/designs-v2.txt";
inline const fs::path legacyLooks = "build/cosmox/looks.txt";

// Only read game records. The workshop writes to its own versioned file below.
inline void readSave(Profile& profile, Career& career) {
    std::ifstream saved("starrift_save.txt");
    std::string line;
    while (std::getline(saved, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const auto key = line.substr(0, eq);
        int value;
        if (!(std::istringstream(line.substr(eq + 1)) >> value) || value < 0) continue;
        if (key == "bestRiftRound") career.bestWave = value;
        if (key == "playerCredits") profile.credits = value;
        if (key == "riftVictories") {
            profile.wins = value;
            career.hasWinCount = true;
            career.victory = value > 0;
        }
        for (int i = 0; i < shipCount; ++i) {
            if (key == "ship" + std::to_string(i) + "Kills") profile.stats[i].kills = value;
        }
    }
}

// The original preview wrote every ship, even if it had never been touched.
// Keep names on the hull; give only non-stock paint an initial appearance slot.
inline bool readLegacy(Profile& profile,std::istream& previous) {
    int selected;
    if (!(previous>>selected) || selected<0 || selected>=shipCount) return false;
    profile.selected=selected;
    std::string line;
    while (std::getline(previous,line)) {
        if (line.empty()) continue;
        std::istringstream row(line);
        int id;
        Design design;
        if (!(row>>id>>std::quoted(design.name)) || id<0 || id>=shipCount ||
            !validName(design.name) || !readPaint(row,design.paint,true)) return false;
        profile.designs[id].name=design.name;
        const auto& paint=design.paint;
        const auto stock=factoryPaint(id);
        const bool untouched=paint.preset==0 && paint.reward==-1 && paint.metal==stock.metal &&
            paint.wear==stock.wear && std::equal(paint.colors.begin(),paint.colors.end(),stock.colors.begin(),
                [](Color a,Color b) { return rgb(a)==rgb(b); });
        if (!untouched) profile.store(id,0,"Imported design",paint);
    }
    return previous.eof();
}

inline bool readCurrent(Profile& profile,std::istream& file,bool fromV2) {
    if (!(file>>profile.selected>>profile.credits) || profile.selected<0 ||
        profile.selected>=shipCount || profile.credits<0) return false;
    return readInventory(profile,file,fromV2);
}

inline bool readDesigns(Profile& profile) {
    const struct { const fs::path& path; int version; } sources[]={
        {looks,3},{previousLooks,2},{legacyLooks,1}
    };
    std::error_code error;
    for (const auto& source:sources) {
        if (!fs::exists(source.path,error)) {
            if (error) return false;
            continue;
        }
        std::ifstream file(source.path);
        std::string version;
        if (!std::getline(file,version) || version!="CosmoX "+std::to_string(source.version)) return false;
        return source.version==1 ? readLegacy(profile,file) : readCurrent(profile,file,source.version==2);
    }
    return true;
}
} // namespace profileData

inline Profile loadProfile() {
    using namespace profileData;
    Profile profile;
    Career career;
    readSave(profile,career);
    std::error_code error;
    for (fs::directory_iterator entry("playtest-logs",error),end;
         !error && entry!=end; entry.increment(error)) {
        if (entry->path().extension()==".csv" && entry->is_regular_file(error))
            readRun(entry->path().string(),profile,career);
    }
    for (int i=0;i<shipCount;++i) profile.designs[i].paint=factoryPaint(i);
    // Reject partial migrations as a whole and leave the source untouched.
    Profile saved=profile;
    if (readDesigns(saved)) profile=std::move(saved);
    else profile.writable=false;
    applyCareer(profile,career);
    return profile;
}

inline bool saveProfile(const Profile& profile) {
    using namespace profileData;
    if (!profile.writable || profile.selected<0 || profile.selected>=shipCount ||
        profile.credits<0 || !validPurchases(profile)) return false;
    std::error_code error;
    fs::create_directories(looks.parent_path(),error);
    if (error) return false;
    const auto temporary=looks.string()+"."+std::to_string(getpid())+".tmp";
    std::ofstream file(temporary);
    if (!file) return false;
    file << "CosmoX 3\n" << profile.selected << ' ' << profile.credits << ' ';
    if (!writeInventory(profile,file)) file.setstate(std::ios::failbit);
    file.close();
    if (file) fs::rename(temporary,looks,error);
    if (file && !error) return true;
    fs::remove(temporary,error);
    return false;
}
} // namespace cosmox
