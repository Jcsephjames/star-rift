#pragma once

#include <raylib.h>
#include <array>
#include <string>

namespace cosmox {
inline constexpr int shipCount = 14, presetCount = 11, rewardCount = 7;
inline constexpr int slotCount = 5, paletteCount = 8, swatchCount = 16, precision = 7;
inline constexpr int trailCount = 5, exhaustCount = 4, victoryCount = 5;

struct Paint {
    // Hull, panels, trim, canopy, engine and weapons.
    std::array<Color, 6> colors{};
    float metal = 0, wear = 0;
    int preset = 0;
    int reward = -1;
    int trail = 0, exhaust = 0, victory = 0;
    Color trailColor{105,244,253,255}, victoryColor{255,196,103,255};
};

struct Ship {
    const char *name, *asset, *faction;
};

struct Stats {
    int sorties = 0, kills = 0, wins = 0;
};

// The ship keeps its callsign when changing or deleting an appearance.
struct Design {
    Paint paint;
    std::string name;
};

struct Slot {
    Paint paint;
    std::string name;
    bool used = false;
};

struct Reward {
    const char *name, *goal;
};

struct Preset {
    const char *name;
    Paint paint;
};

struct Palette {
    const char* name;
    int price;
    std::array<Color, swatchCount> colors;
};

enum class EffectKind { Exhaust, Trail, Victory };

struct EffectItem {
    const char* name;
    int price;
};

struct Profile {
    std::array<Design, shipCount> designs{};
    std::array<std::array<Slot, slotCount>, shipCount> slots{};
    std::array<int, shipCount> equipped{};
    std::array<Stats, shipCount> stats{};
    std::array<std::array<bool, rewardCount>, shipCount> unlocked{};
    std::array<std::array<bool, presetCount>, shipCount> collectionUnlocked{};
    std::array<bool, paletteCount> owned{};
    // One ownership mask per effect category, shared by the entire fleet.
    std::array<unsigned, 3> purchasedEffects{};
    int selected = 0, credits = 0, wins = 0;
    bool writable = true;

    Profile() { equipped.fill(-1); owned[0]=true; }

    bool store(int id, int slot, const std::string& name, const Paint& paint);
    bool equip(int id, int slot);
    bool erase(int id, int slot);
    bool buy(int palette);
    bool owns(int palette) const;
    bool buy(EffectKind kind, int index);
    bool owns(EffectKind kind, int index) const;
    bool ownsEffects(const Paint& paint) const;
};
}
