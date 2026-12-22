#pragma once
#include "audio.hpp"
#include "savePaths.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <iomanip>
#include <set>
#include <string>
#include <vector>

namespace passage::records {
// Record indices are stable in the pilot's saved playlists.
struct Record {
    const char* title;
    const char* subtitle;
    const char* file;
    const char* remix = nullptr;
    const char* boss = nullptr;
};
inline constexpr Record catalogue[] = {
    {"Jukebox Song", "Orbital funk", nullptr, "funk"},
    {"Slipstream", "Relay vs Foundry", "starfighter/1/relay-vs-foundry.ogg", "1"},
    {"Rivet Line", "Foundry vs Relay", "starfighter/6/foundry-vs-relay.ogg", "6"},
    {"Afterburn", "Outcasts vs Foundry", "starfighter/11/outcasts-vs-foundry.ogg", "11"},
    {"Black Sun", "Relay vs Outcasts", "starfighter/16/relay-vs-outcasts.ogg", "16"},
#ifdef STAR_RIFT_KODI_BUILD
    {MusicTitle(MusicId::MENU), "Original score", "menu_music.mp3"},
    {MusicTitle(MusicId::GAME), "Original score", "game_music.mp3"},
#else
    {MusicTitle(MusicId::MENU), "Original score", "menu_music.ogg"},
    {MusicTitle(MusicId::GAME), "Original score", "game_music.ogg"},
#endif
    {"Captain Vex", "Rivet Line", "starfighter/6/relay-vs-outcasts.ogg", nullptr, "Jackdaw Ace"},
    {"Captain Ward", "Rivet Line", "starfighter/6/outcasts-vs-relay.ogg", nullptr, "Iron Caravan"},
    {"Captain Rusk", "Rivet Line", "starfighter/6/relay-vs-foundry.ogg", nullptr, "Rivet Sickle"},
    {"Admiral Ash", "Afterburn", "starfighter/11/foundry-vs-outcasts.ogg", nullptr, "Gilt Talon"},
    {"Admiral Keel", "Afterburn", "starfighter/11/foundry-vs-relay.ogg", nullptr, "Daybreak"},
    {"Admiral Holt", "Afterburn", "starfighter/11/relay-vs-foundry.ogg", nullptr, "Iron Edict"}
};
inline constexpr int count = std::size(catalogue);
inline constexpr int nameLimit = 24;
inline constexpr int savedBase = 10000;
// The source picker follows catalogue order and skips stereo-only releases.
inline constexpr int mixSongs[] = {0,1,2,3,4};
enum Shelf { Albums, Commanders, Favourites, SideA, SideB, Shelves };
inline constexpr const char* titles[] = {"Songs","Boss cuts","Favourites","Playlist A","Playlist B"};
inline constexpr const char* cuts[] = {"Live mix","Original","Relay","Foundry","Outcasts"};
inline constexpr const char* factions[] = {"relay","foundry","outcasts"};
inline int cutCount(int id) {
    return catalogue[id].remix && catalogue[id].file ? int(std::size(cuts)) : 1;
}
inline bool split(int id,int cut) {
    return catalogue[id].remix && cut == 0;
}
inline bool remixable(int id) {
    return id>=0 && id<count && catalogue[id].remix;
}
inline std::string mixSource(int id) {
    if (!remixable(id)) return {};
    return std::string("assets/audio/jukebox/mix/") + catalogue[id].remix;
}
inline std::string source(int id,int cut) {
    const Record& record = catalogue[id];
    const std::string root = "assets/audio/";
    if (split(id,cut)) return root + "jukebox/" + record.remix;
    if (cut >= 2) return root + "starfighter/" + record.remix + "/" + factions[cut-2] + "-4.ogg";
    return root + record.file;
}

struct Channel {
    // Percent, followed by three gains in dB.
    std::array<int,4> value{100,0,0,0};
    bool mute = false;
    bool valid() const {
        return value[0]>=0 && value[0]<=100 &&
               std::all_of(value.begin()+1,value.end(),[](int a){return a>=-12 && a<=6;});
    }
};
struct Mix {
    int cut = 0;
    unsigned variants = 0; // One bit for each of the three swappable records.
    std::array<Channel,4> parts{};
    Channel master;
    bool valid() const {
        return variants<=7 && master.valid() &&
               std::all_of(parts.begin(),parts.end(),[](const Channel& c){return c.valid();});
    }
};
struct SavedMix {
    std::string name;
    std::array<int,4> sources{};
    Mix mix;
};

struct Library {
    // Bound profile memory on handhelds. Even a minimal snapshot has 31
    // numeric fields (four sources, two mix settings and five channels).
    static constexpr int profileLimit = 4*1024*1024;
    static constexpr int minSongBytes = 2*31;
    std::array<Mix,count> mixes{};
    std::array<int,4> sources{{0,0,0,0}}; // Catalogue IDs in deck order.
    Mix custom;
    bool hasCustom = false;
    std::vector<SavedMix> saved; // Append only. IDs are independent of display order.
    std::array<std::vector<int>,Shelves> shelves;
    int hangar = -1;

    Library() {
        for (int i=0; i<count; ++i)
            shelves[catalogue[i].boss ? Commanders : Albums].push_back(i);
    }
    const SavedMix* song(int id) const {
        if (id<savedBase || size_t(id-savedBase)>=saved.size()) return nullptr;
        return &saved[id-savedBase];
    }
    const char* title(int id) const {
        if (const auto* item=song(id)) return item->name.c_str();
        return id>=0 && id<count ? catalogue[id].title : "";
    }
    static std::string folded(std::string name) {
        for (char& c:name) if (c>='A' && c<='Z') c+=('a'-'A');
        return name;
    }
    static bool validName(const std::string& name) {
        return !name.empty() && name.size()<=nameLimit && name.front()!=' ' && name.back()!=' ' &&
               std::all_of(name.begin(),name.end(),[](unsigned char c){return c>=32 && c<=126;});
    }
    bool nameTaken(const std::string& name) const {
        if (name.size()>nameLimit) return false;
        const auto key=folded(name);
        for (const auto& record:catalogue) if (folded(record.title)==key) return true;
        for (const auto& item:saved) if (folded(item.name)==key) return true;
        return false;
    }
    int addSong(const std::string& name) {
        if (!validName(name) || nameTaken(name) || !validCustom() || saved.size()>=profileLimit/minSongBytes)
            return -1;
        const int id=savedBase+int(saved.size());
        saved.push_back({name,sources,custom});
        shelves[Albums].insert(shelves[Albums].begin(),id);
        return id;
    }
    bool contains(int shelf,int id) const {
        const auto& list = shelves[shelf];
        return std::find(list.begin(),list.end(),id) != list.end();
    }
    void toggle(int shelf,int id) {
        auto& list = shelves[shelf];
        auto pos = std::find(list.begin(),list.end(),id);
        if (pos == list.end()) list.push_back(id);
        else list.erase(pos);
    }
    int next(int shelf,int id,int direction) const {
        const auto& list = shelves[shelf];
        if (list.empty()) return id;
        auto pos = std::find(list.begin(),list.end(),id);
        if (pos == list.end()) return direction>0 ? list.front() : list.back();
        const int size = int(list.size());
        return list[(int(pos-list.begin()) + direction + size) % size];
    }

    static std::string path() { return std::string(savePaths::directory)+"jukebox.txt"; }
    static bool validMix(const std::array<int,4>& ids,const Mix& mix) {
        return std::all_of(ids.begin(),ids.end(),remixable) && mix.cut==0 && mix.valid();
    }
    bool validCatalogue() const {
        for (int i=0; i<count; ++i) {
            const auto& mix=mixes[i];
            if (!mix.valid() || mix.cut<0 || mix.cut>=cutCount(i) ||
                (!catalogue[i].remix && mix.variants)) return false;
        }
        return true;
    }
    bool validCustom() const { return validMix(sources,custom); }
    bool validSongs() const {
        if (saved.empty()) return true;
        if (saved.size()>profileLimit/minSongBytes) return false;
        std::set<std::string> names;
        for (const auto& record:catalogue) names.insert(folded(record.title));
        for (const auto& item:saved)
            if (!validName(item.name) || !names.insert(folded(item.name)).second ||
                !validMix(item.sources,item.mix)) return false;
        return true;
    }
    bool validLists() const {
        auto valid=[&](int id){return (id>=0 && id<count) || song(id);};
        if (hangar!=-1 && !valid(hangar)) return false;
        for (int s=Favourites; s<Shelves; ++s) {
            std::set<int> seen;
            for (int id:shelves[s]) if (!valid(id) || !seen.insert(id).second) return false;
        }
        return true;
    }
    bool save() const {
        if (!validCatalogue() || !validCustom() || !validSongs() || !validLists()) return false;
        savePaths::prepare();
        const auto name = path(), pending = name+".tmp";
        std::ofstream out(pending);
        auto writeLists = [&](bool legacy) {
            auto include=[&](int id){return !legacy || id<count;};
            out << (include(hangar)?hangar:-1) << '\n';
            for (int s=Favourites; s<Shelves; ++s) {
                const auto& list=shelves[s];
                out << std::count_if(list.begin(),list.end(),include);
                for (int id:list) if (include(id)) out << ' ' << id;
                out << '\n';
            }
        };
        // Leave older readers a complete profile without dangling saved IDs.
        out << "JUKE1 ";
        writeLists(true);
        auto write = [&](const Channel& channel) {
            for (int setting:channel.value) out << ' ' << setting;
            out << ' ' << channel.mute;
        };
        auto writeMix = [&](const Mix& mix) {
            out << mix.cut << ' ' << mix.variants;
            for (const Channel& part:mix.parts) write(part);
            write(mix.master);
            out << '\n';
        };
        for (const Mix& mix:mixes) writeMix(mix);
        // Older readers stop after the catalogue mixes.
        out << "CUSTOM1 " << hasCustom;
        for (int id:sources) out << ' ' << id;
        out << '\n';
        writeMix(custom);
        if (!saved.empty()) {
            out << "SONGS1 " << saved.size() << '\n';
            for (const auto& item:saved) {
                out << item.name.size() << ' ' << item.name;
                for (int id:item.sources) out << ' ' << id;
                out << '\n';
                writeMix(item.mix);
            }
            writeLists(false);
        }
        const auto bytes=out.tellp();
        out.close();
        return out && bytes>0 && bytes<=profileLimit && savePaths::replace(pending.c_str(),name.c_str());
    }
    void load() {
        const auto name = path();
        if (!savePaths::recover(name.c_str())) return;
        std::ifstream in(name,std::ios::binary|std::ios::ate);
        const std::streamoff bytes=in.tellg();
        if (bytes<=0 || bytes>profileLimit || !in.seekg(0)) return;
        Library next;
        auto readLists = [&]() {
            if (!(in>>next.hangar)) return false;
            for (int s=Favourites; s<Shelves; ++s) {
                int n;
                if (!(in>>n) || n<0 || n>count+int(next.saved.size())) return false;
                next.shelves[s].resize(n);
                for (int& id:next.shelves[s]) if (!(in>>id)) return false;
            }
            return next.validLists();
        };
        std::string tag;
        if (!(in>>std::setw(9)>>tag) || tag!="JUKE1" || !readLists()) return;
        auto read = [&](Channel& channel) {
            auto& v = channel.value;
            return bool(in>>v[0]>>v[1]>>v[2]>>v[3]>>channel.mute);
        };
        auto readMix = [&](Mix& mix) {
            int variants;
            if (!(in>>mix.cut>>variants) || variants<0 || variants>7) return false;
            mix.variants=unsigned(variants);
            for (auto& part:mix.parts) if (!read(part)) return false;
            return read(mix.master);
        };
        for (auto& mix:next.mixes) if (!readMix(mix)) return;
        if (!next.validCatalogue()) return;
        if (!(in>>std::ws).eof()) {
            if (!(in>>std::setw(9)>>tag>>next.hasCustom) || tag!="CUSTOM1") return;
            for (int& id:next.sources) if (!(in>>id)) return;
            if (!readMix(next.custom) || !next.validCustom()) return;
            if (!(in>>std::ws).eof()) {
                int n;
                if (!(in>>std::setw(9)>>tag>>n) || tag!="SONGS1" || n<1 || n>bytes/minSongBytes) return;
                next.saved.reserve(n);
                for (int i=0; i<n; ++i) {
                    int length;
                    if (!(in>>length) || length<1 || length>nameLimit || in.get()!=' ') return;
                    SavedMix item;
                    item.name.resize(length);
                    if (!in.read(item.name.data(),length) || in.get()!=' ') return;
                    for (int& id:item.sources) if (!(in>>id)) return;
                    if (!readMix(item.mix)) return;
                    next.saved.push_back(std::move(item));
                }
                if (!next.validSongs() || !readLists() || !(in>>std::ws).eof()) return;
                auto& albums=next.shelves[Albums];
                albums.insert(albums.begin(),n,0);
                for (int i=0; i<n; ++i) albums[i]=savedBase+n-1-i;
            }
        }
        *this = std::move(next);
    }
};
} // namespace passage::records
