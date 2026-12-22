#pragma once

constexpr int RIFT_WING_WAVE = 5;
constexpr int WING_LEADER_CHALLENGE_SQUAD_WAVE = 19;
constexpr int RIFT_BOSS_WAVE = 10;
constexpr int RIFT_ADMIRAL_WAVE = 15;
constexpr int RIFT_FINALE_WAVE = 20;
constexpr int GetRiftCycleWave(int wave) {
    return wave > 0 ? 1 + (wave - 1) % RIFT_FINALE_WAVE : wave;
}
constexpr bool IsRiftFormationWave(int wave) {
    wave = GetRiftCycleWave(wave);
    return wave == RIFT_WING_WAVE || wave == RIFT_BOSS_WAVE || wave == RIFT_ADMIRAL_WAVE;
}
