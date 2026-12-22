#pragma once

#include "types.hpp"

namespace cosmox {
namespace profileData {
constexpr Color opaque(unsigned rgb) {
    return {static_cast<unsigned char>(rgb >> 16), static_cast<unsigned char>(rgb >> 8),
            static_cast<unsigned char>(rgb), 255};
}

constexpr Palette swatches(const char* name, int price, std::array<unsigned, swatchCount> rgb) {
    Palette result{name,price,{}};
    for (int i=0;i<swatchCount;++i) result.colors[i]=opaque(rgb[i]);
    return result;
}
}

// Stable save IDs. Each paid swatch set is arranged light to dark down four
// shade families, so a vertical D-pad press keeps a similar hue.
inline constexpr std::array<Palette, paletteCount> palettes{{
    profileData::swatches("Standard Issue",0,{
        0xffffff,0xc1ccd7,0x566574,0x161a21,
        0xe44141,0xf58935,0xffcf36,0x7abb41,
        0x27995a,0x24bab7,0x338ada,0x244c9c,
        0x8753c8,0xe25a9f,0x9e6849,0xe5d6b6}),
    profileData::swatches("Crimson",800,{
        0xffc2ca,0xffb2a3,0xfba9b8,0xe9a0ae,
        0xff5465,0xff4a30,0xf42b66,0xc54a69,
        0xe20c2c,0xc32513,0xbb0039,0x942341,
        0x850e1e,0x711707,0x690824,0x400e21}),
    profileData::swatches("Oceanic",800,{
        0xc9f6dd,0x8ff8ed,0x9be6ff,0xa0c3ff,
        0x42d4a1,0x12cec8,0x31b8ff,0x417ffa,
        0x127856,0x007e87,0x006fb2,0x214fba,
        0x093c31,0x063c4e,0x003c70,0x101f50}),
    profileData::swatches("Imperial",1500,{
        0xfff7da,0xffe9b2,0xfcd4ae,0xffccb9,
        0xfadd95,0xffc13a,0xeaa455,0xe88965,
        0xbe9854,0xbe8212,0xa0642e,0xa34d31,
        0x74532c,0x6f470d,0x623917,0x50271a}),
    profileData::swatches("Pastel",1500,{
        0xffe6ef,0xffefd6,0xe1ffe8,0xe7e5ff,
        0xffbad6,0xffddaa,0xa9f2df,0xcbbdff,
        0xf394b2,0xf9b98c,0x83d1c6,0xb899ef,
        0xcc759d,0xe58f73,0x6eafc1,0x9173bf}),
    profileData::swatches("Neon",2000,{
        0xe1ff73,0x60ffff,0xf886ff,0xff7473,
        0xcdff00,0x00f3ff,0xfb12d9,0xff2d50,
        0x50ff00,0x00aaff,0xb500ff,0xff4c00,
        0x00ff88,0x3044ff,0x6900ff,0xff9900}),
    profileData::swatches("Void",3000,{
        0xca8fff,0x948bff,0x627aff,0x976daa,
        0x9141ed,0x5948d2,0x3340a3,0x683e83,
        0x55188d,0x30206b,0x152153,0x351943,
        0x210936,0x100929,0x070e23,0x070408}),
    {"Precision Paint Kit",20000,{}}
}};

// IDs are stored in designs and as bit positions in the fleet's purchases.
inline constexpr std::array<EffectItem,exhaustCount> exhaustItems{{
    {"Standard",0},{"Afterburner",800},{"Plasma rings",1800},{"Twin jets",1300}}};
inline constexpr std::array<EffectItem,trailCount> trailItems{{
    {"Clean burn",0},{"Ion ribbons",800},{"Embers",1200},{"Stardust",1800},{"Void wake",2500}}};
inline constexpr std::array<EffectItem,victoryCount> victoryItems{{
    {"Salute",0},{"Fireworks",1000},{"Solar crown",1700},{"Rift burst",2500},{"None",0}}};

inline constexpr int effectCount(EffectKind kind) {
    switch (kind) {
        case EffectKind::Exhaust: return exhaustCount;
        case EffectKind::Trail: return trailCount;
        case EffectKind::Victory: return victoryCount;
    }
    return 0;
}

inline constexpr EffectItem unavailableEffect{"Unavailable",-1};
inline constexpr const EffectItem& effectItem(EffectKind kind,int index) {
    if (index<0 || index>=effectCount(kind)) return unavailableEffect;
    switch (kind) {
        case EffectKind::Exhaust: return exhaustItems[index];
        case EffectKind::Trail: return trailItems[index];
        case EffectKind::Victory: return victoryItems[index];
    }
    return unavailableEffect;
}

inline constexpr std::array<const char*,presetCount> collectionGoals{
    "","Defeat your first flagship","","","","","","Reach wave 40",
    "Fly 25 sorties with this ship","","Get 100 melee kills"};

inline bool Profile::owns(int palette) const {
    return palette>=0 && palette<paletteCount &&
           (owned[palette] || (palette==precision && wins>=10));
}

inline bool Profile::buy(int palette) {
    if (palette<0 || palette>=paletteCount || owns(palette) || credits<palettes[palette].price)
        return false;
    credits-=palettes[palette].price;
    owned[palette]=true;
    return true;
}

inline bool Profile::owns(EffectKind kind,int index) const {
    const int price=effectItem(kind,index).price;
    return price==0 || (price>0 && (purchasedEffects[int(kind)] & (1u<<index)));
}

inline bool Profile::buy(EffectKind kind,int index) {
    const int price=effectItem(kind,index).price;
    if (price<=0 || credits<price || owns(kind,index)) return false;
    credits-=price;
    purchasedEffects[int(kind)]|=1u<<index;
    return true;
}

inline bool Profile::ownsEffects(const Paint& paint) const {
    return owns(EffectKind::Exhaust,paint.exhaust) && owns(EffectKind::Trail,paint.trail) &&
           owns(EffectKind::Victory,paint.victory);
}
}
