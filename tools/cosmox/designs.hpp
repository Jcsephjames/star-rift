#pragma once

#include "catalogue.hpp"
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <string_view>

namespace cosmox {
// Order matches the ship IDs in the Arcade save. Dispatch keeps its original model filename.
inline constexpr std::array<Ship, shipCount> ships{{
    {"Cinder Kestrel", "assets/flight-deck/cinder-kestrel.glb", "Relay"},
    {"Boiler Lance",   "assets/flight-deck/boiler-lance.glb",   "Relay"},
    {"Soot Moth",      "assets/flight-deck/soot-moth.glb",      "Foundry"},
    {"Cinder Hauler",  "assets/flight-deck/cinder-hauler.glb",  "Foundry"},
    {"Star Fighter",   "assets/flight-deck/star-fighter.glb",   "Relay"},
    {"Dispatch",       "assets/flight-deck/quick-draft.glb",    "Relay"},
    {"Black Draft",    "assets/flight-deck/black-draft.glb",    "Foundry"},
    {"Rivet Sickle",   "assets/flight-deck/rivet-sickle.glb",   "Foundry"},
    {"Iron Caravan",   "assets/flight-deck/iron-caravan.glb",   "Relay"},
    {"Shrike",         "assets/flight-deck/shrike.glb",         "Outcasts"},
    {"Magpie",         "assets/flight-deck/magpie.glb",        "Outcasts"},
    {"Jackdaw",        "assets/flight-deck/jackdaw.glb",        "Outcasts"},
    {"Rook",           "assets/flight-deck/rook.glb",           "Outcasts"},
    {"Lifeline",       "assets/flight-deck/lifeline.glb",       "Relay"}
}};

namespace profileData {
constexpr Paint finish(int preset, unsigned hull, unsigned panel, unsigned trim, unsigned glass,
                       unsigned engine, unsigned weapon, float metal, float wear) {
    return {{opaque(hull), opaque(panel), opaque(trim), opaque(glass), opaque(engine), opaque(weapon)},
            metal, wear, preset, -1, 0, 0, 0, opaque(engine)};
}
}

inline constexpr std::array<Preset, presetCount> presets{{
    {"Factory",       profileData::finish(0,  0x256377, 0xe2d4b0, 0xf08a34, 0x73ddec, 0x69f4fd, 0xffb347, .35f, .10f)},
    {"Royal Guard",   profileData::finish(1,  0xf4f0e4, 0xb37b32, 0xffcb5e, 0x225070, 0x7af0ff, 0xffe3a4, .82f, .03f)},
    {"Blackout",      profileData::finish(2,  0x1b1f27, 0x323843, 0xf52541, 0x60151f, 0xff2c40, 0xff7252, .08f, .04f)},
    {"Industrial",    profileData::finish(3,  0xedac26, 0x272c34, 0xffda54, 0x195d68, 0xf58c2b, 0xffdb72, .52f, .36f)},
    {"Arctic",        profileData::finish(4,  0xecf7ff, 0x8babc5, 0x446589, 0x1f5179, 0x87e5ff, 0xe0fcff, .34f, .15f)},
    {"Salvager",      profileData::finish(5,  0xb65d35, 0x4a8781, 0xeebc76, 0x2c474e, 0xffb854, 0xff8351, .44f, .87f)},
    {"Prototype",     profileData::finish(6,  0x2a313b, 0x505e70, 0x4deadc, 0x2b819e, 0x26fff1, 0xaeffef, .75f, .02f)},
    {"Voidborn",      profileData::finish(7,  0x191529, 0x45266e, 0xb763ff, 0x854acb, 0xc37cff, 0xecabff, .53f, .00f)},
    {"Veteran",       profileData::finish(8,  0x707756, 0xb1a07c, 0xc64f31, 0x344649, 0xf6ae57, 0xffcf80, .22f, .68f)},
    {"Celestial",     profileData::finish(9,  0x153874, 0x355daa, 0xffda94, 0x6da5ea, 0x9ddaff, 0xffefcc, .62f, .00f)},
    {"Crimson Fleet", profileData::finish(10, 0x9f2035, 0x431b26, 0xf57839, 0x322e37, 0xff932d, 0xffcd5f, .72f, .08f)}
}};

inline constexpr Paint factoryPaint(int id) {
    const std::string_view faction = ships[id].faction;
    if (faction == "Foundry")
        return profileData::finish(0, 0x46474a, 0x9e6a42, 0xc5985d, 0xff8f30, 0xff8f30, 0xff6540, .35f, .10f);
    if (faction == "Outcasts")
        return profileData::finish(0, 0xf44b59, 0xfadeb6, 0xa22f36, 0x20e2f1, 0xff9926, 0xd5fffb, .35f, .10f);
    return presets[0].paint;
}

inline constexpr std::array<Reward, rewardCount> rewards{{
    {"Golden Hull",      "Defeat your first flagship"},
    {"Veteran Markings", "Get 1,000 kills with this ship"},
    {"Crimson Blades",   "Get 100 melee kills"},
    {"Ghost Engine",     "Clear 5 waves without hull damage"},
    {"Void Reactor",     "Reach wave 40"},
    {"Singularity Hull", "Reach wave 60"},
    {"Admiral's Crest",  "Defeat all 3 faction admirals"}
}};

namespace profileData {
inline bool validSlot(int ship,int slot) {
    return ship>=0 && ship<shipCount && slot>=0 && slot<slotCount;
}

inline bool validName(const std::string& name) {
    return name.size()<=24 && std::all_of(name.begin(),name.end(),[](unsigned char c) {
        return c>=32 && c<=126;
    });
}

inline bool validPaint(const Paint& paint) {
    return paint.preset>=-1 && paint.preset<presetCount && paint.reward>=-1 && paint.reward<rewardCount &&
           paint.trail>=0 && paint.trail<trailCount && paint.exhaust>=0 && paint.exhaust<exhaustCount &&
           paint.victory>=0 && paint.victory<victoryCount && paint.metal>=0 && paint.metal<=1 &&
           paint.wear>=0 && paint.wear<=1;
}

inline unsigned rgb(Color c) {
    return (unsigned(c.r)<<16) | (unsigned(c.g)<<8) | c.b;
}

inline bool readColor(std::istream& row,Color& color) {
    unsigned value;
    if (!(row>>std::hex>>value>>std::dec) || value>0xffffff) return false;
    color=opaque(value);
    return true;
}

inline bool readPaint(std::istream& row,Paint& paint,bool legacy=false) {
    if (!(row>>paint.preset>>paint.reward>>paint.metal>>paint.wear)) return false;
    for (auto& color:paint.colors) if (!readColor(row,color)) return false;
    if (legacy) paint.trailColor=paint.colors[4];
    else if (!(row>>paint.trail>>paint.exhaust>>paint.victory) ||
             !readColor(row,paint.trailColor) || !readColor(row,paint.victoryColor)) return false;
    return validPaint(paint);
}

inline void writePaint(std::ostream& file,const Paint& paint) {
    file << paint.preset << ' ' << paint.reward << ' ' << paint.metal << ' ' << paint.wear;
    for (auto color:paint.colors) file << ' ' << std::hex << rgb(color);
    file << std::dec << ' ' << paint.trail << ' ' << paint.exhaust << ' ' << paint.victory
         << ' ' << std::hex << rgb(paint.trailColor) << ' ' << rgb(paint.victoryColor) << std::dec;
}
} // namespace profileData

inline bool Profile::equip(int id,int slot) {
    if (!profileData::validSlot(id,slot) || !slots[id][slot].used ||
        !ownsEffects(slots[id][slot].paint)) return false;
    designs[id].paint=slots[id][slot].paint;
    equipped[id]=slot;
    return true;
}

inline bool Profile::store(int id,int slot,const std::string& name,const Paint& paint) {
    if (!profileData::validSlot(id,slot) || !profileData::validName(name) ||
        !profileData::validPaint(paint) || !ownsEffects(paint)) return false;
    slots[id][slot]={paint,name.empty()?"Design "+std::to_string(slot+1):name,true};
    return equip(id,slot);
}

inline bool Profile::erase(int id,int slot) {
    if (!profileData::validSlot(id,slot) || !slots[id][slot].used) return false;
    slots[id][slot]={};
    if (equipped[id]!=slot) return true;
    for (int n=1;n<slotCount;++n)
        if (equip(id,(slot+n)%slotCount)) return true;
    equipped[id]=-1;
    designs[id].paint=factoryPaint(id);
    return true;
}

namespace profileData {
// In v2 effects were free. Keep the styles used by existing saved designs,
// including inactive slots. In v3 only the purchases in the header count.
inline void importEffects(Profile& profile,const Paint& paint) {
    const auto grant=[&](EffectKind kind,int index) {
        if (effectItem(kind,index).price>0) profile.purchasedEffects[int(kind)]|=1u<<index;
    };
    grant(EffectKind::Exhaust,paint.exhaust);
    grant(EffectKind::Trail,paint.trail);
    grant(EffectKind::Victory,paint.victory);
}

inline bool validPurchases(const Profile& profile) {
    for (std::size_t k=0;k<profile.purchasedEffects.size();++k)
        if (profile.purchasedEffects[k]>>effectCount(EffectKind(k))) return false;
    return true;
}

inline bool readInventory(Profile& profile,std::istream& file,bool fromV2=false) {
    unsigned owned;
    if (!(file>>owned) || owned>=(1u<<paletteCount)) return false;
    for (int i=1;i<paletteCount;++i) profile.owned[i]=(owned & (1u<<i))!=0;
    if (!fromV2) {
        for (auto& mask:profile.purchasedEffects) if (!(file>>mask)) return false;
        if (!validPurchases(profile)) return false;
    }
    for (int i=0;i<shipCount;++i) {
        int id,equipped,count;
        auto& name=profile.designs[i].name;
        if (!(file>>id>>std::quoted(name)>>equipped>>count) || id!=i || !validName(name) ||
            count<0 || count>slotCount || (!count && equipped!=-1)) return false;
        for (int j=0;j<count;++j) {
            int index;
            Slot slot;
            if (!(file>>index>>std::quoted(slot.name)) || !validSlot(i,index) || !validName(slot.name) ||
                profile.slots[i][index].used || !readPaint(file,slot.paint)) return false;
            if (fromV2) importEffects(profile,slot.paint);
            if (!profile.ownsEffects(slot.paint)) return false;
            slot.used=true;
            profile.slots[i][index]=slot;
        }
        if (count && !profile.equip(i,equipped)) return false;
    }
    file>>std::ws;
    return file.eof();
}

// Arcade stores ownership and designs inside the same save as the wallet.
// The preview wraps this inventory with its own selected hull and test balance.
inline bool writeInventory(const Profile& profile,std::ostream& file) {
    if (!profile.writable || !validPurchases(profile)) return false;
    unsigned owned=0;
    for (int i=0;i<paletteCount;++i) if (profile.owns(i)) owned|=1u<<i;
    file << owned;
    for (auto mask:profile.purchasedEffects) file << ' ' << mask;
    file << '\n' << std::setprecision(9);
    for (int i=0;i<shipCount;++i) {
        const auto& name=profile.designs[i].name;
        const int eq=profile.equipped[i];
        const auto& slots=profile.slots[i];
        const int count=int(std::count_if(slots.begin(),slots.end(),[](const Slot& slot){return slot.used;}));
        if (!validName(name) || (count ? !validSlot(i,eq) || !slots[eq].used : eq!=-1)) {
            file.setstate(std::ios::failbit);
            break;
        }
        file << i << ' ' << std::quoted(name) << ' ' << eq << ' ' << count << '\n';
        for (int s=0;s<slotCount;++s) {
            if (!slots[s].used) continue;
            if (!validName(slots[s].name) || !validPaint(slots[s].paint) || !profile.ownsEffects(slots[s].paint)) {
                file.setstate(std::ios::failbit);
                break;
            }
            file << s << ' ' << std::quoted(slots[s].name) << ' ';
            writePaint(file,slots[s].paint);
            file << '\n';
        }
    }
    return bool(file);
}
} // namespace profileData
} // namespace cosmox
