#pragma once
#include "fighterAI.hpp"

// Shared combat and drop rules. Each mode owns its clock, ships and pickups.
namespace rift {
inline constexpr float spawnWarning = 1.5f;
inline constexpr float openingWaveSeconds = 15.f;
inline constexpr float baseSpawnInterval = 7.f;
inline constexpr float spawnRateBoost = 1.3f;
inline constexpr int tailshotMultiplier = 3;
inline constexpr float repairLifetime = 24.f;
inline constexpr float arcadeRepairLifetime = 30.f;
inline constexpr float repairRadius(float health) { return 28.f + health*.08f; }
inline constexpr float scrapLifetime = 28.f;

// Arcade applies run modifiers on top. Campaign crews bank the base amount.
inline constexpr int scrapDrop(EnemyTier tier) {
    switch (tier) {
        case EnemyTier::RARE: return 44;
        case EnemyTier::ELITE: return 76;
        case EnemyTier::WING_LEADER: return 84;
        case EnemyTier::FALCON: return 92;
        case EnemyTier::ADMIRAL: return 140;
        case EnemyTier::DEATH_STAR: return 200;
        case EnemyTier::GRUNT:
        default: return 20;
    }
}

struct FighterStats { int hull, repair; };
inline constexpr FighterStats fighterStats(EnemyTier tier) {
    return tier==EnemyTier::ELITE ? FighterStats{25,15} :
           tier==EnemyTier::RARE ? FighterStats{20,10} : FighterStats{10,5};
}

inline bool tailshot(float heading, Vector2 bolt) {
    const auto nose = flight::forward(heading);
    return nose.x*bolt.x+nose.y*bolt.y > .55f;
}

inline constexpr int gruntPercent(int wave) {
    return std::max(75,95-(wave-1)*5);
}

inline constexpr int fighterCap(float seconds, int wave, int bonus) {
    const int base = seconds<18 ? 2 : seconds<36 ? 5 : seconds<55 ? 8 : 10;
    return std::min(10,base+std::min(4,(wave-1)/3)+bonus);
}

// Time until the next portal starts opening. Its warning runs separately.
inline float spawnDelay(float seconds, int wave, float interval=baseSpawnInterval, bool asteroidField=false) {
    const float ramp = std::min(seconds/90.f,1.f);
    const float delay = std::max(1.5f,(interval-ramp*3.f)/(2.f*spawnRateBoost)-(wave-1)*.3f);
    return asteroidField ? delay : std::max(.05f,(delay+spawnWarning)/1.15f-spawnWarning);
}
}
