#pragma once
#include "riftWaves.hpp"

// A flight assignment, separate from the saved draft preference and sprite style.
// It stays active across restarts and subsequent survival cycles of the same run.
inline bool classicRiftFight = false;

inline bool HasRiftCommander(int wave) {
    return classicRiftFight ? GetRiftCycleWave(wave) == RIFT_BOSS_WAVE : IsRiftFormationWave(wave);
}
