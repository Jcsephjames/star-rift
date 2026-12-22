#pragma once
#include "flagshipCinematic.hpp"
#include <raylib.h>

namespace riftVictory {
inline constexpr float reportAt = flagshipCinematic::duration;
inline constexpr float recoveryDuration = 3.f;
inline constexpr float returnDuration = .35f;
enum Choice { Survival, Hangar, ChoiceCount };

struct Sequence {
    float elapsed = -1;
    int selected = Survival;
    // The report has no timeout. Start a separate clock only on confirmation.
    float transition = -1;
    bool active() const {
        return elapsed >= 0 && transition < (selected == Hangar ? returnDuration : recoveryDuration);
    }
    bool choosing() const { return elapsed >= reportAt && transition < 0; }
};

Rectangle choiceBounds(int index, int count);
bool advancePressed(Sequence& sequence);
void draw(const Sequence& sequence, float hullBeforeRepair);
}
