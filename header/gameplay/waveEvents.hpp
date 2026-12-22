#pragma once
#include "classicRift.hpp"
#include <array>

enum class WaveEvent { None, AsteroidField, MeteorStorm, SalvageRush, AcePatrol, Graveyard };

WaveEvent GetWaveEvent();

namespace waveEvents {
inline constexpr int chancePercent = 15;

// Only draw from the pool after the single occurrence roll succeeds.
// The final slot opens after the admiral in each survival cycle.
template<class Random>
WaveEvent roll(int wave, Random random) {
    const int stage = GetRiftCycleWave(wave);
    if (stage <= 0 || HasRiftCommander(stage) || stage == RIFT_FINALE_WAVE ||
        random(0,99) >= chancePercent) return WaveEvent::None;
    if (classicRiftFight) return WaveEvent::AsteroidField;
    constexpr std::array pool{WaveEvent::AsteroidField, WaveEvent::MeteorStorm,
                              WaveEvent::SalvageRush, WaveEvent::Graveyard, WaveEvent::AcePatrol};
    const int count = int(pool.size()) - (stage <= RIFT_ADMIRAL_WAVE ? 1 : 0);
    return pool[random(0,count-1)];
}

constexpr bool hazardousField(WaveEvent event) {
    return event == WaveEvent::AsteroidField || event == WaveEvent::MeteorStorm ||
           event == WaveEvent::Graveyard;
}

constexpr const char* logName(WaveEvent event) {
    switch (event) {
        case WaveEvent::AsteroidField: return "asteroid_field";
        case WaveEvent::MeteorStorm: return "meteor_storm";
        case WaveEvent::SalvageRush: return "salvage_rush";
        case WaveEvent::AcePatrol: return "ace_patrol";
        case WaveEvent::Graveyard: return "graveyard";
        default: return "patrol";
    }
}
}
