#pragma once
#include "enemies.hpp"
#include "waveEvents.hpp"
#include <limits>

namespace acePatrol {
inline constexpr int count = 3;
inline constexpr float leadSeconds = 7.f, volleySpacing = .35f;

inline void update(Enemy& ace, rift::FighterAI& ai, float dt, const rift::Target& target, float elapsed) {
    int rank = 0, survivors = 1;
    bool holdFire = false;
    for (const auto& mate : enemies) {
        if (&mate == &ace || !mate.active || mate.aceSlot < 0) continue;
        ++survivors;
        if (mate.aceSlot < ace.aceSlot) ++rank;
        if (mate.telegraphTimer > 0 || mate.timeSinceLastShot < volleySpacing) holdFire = true;
    }

    // Rotate the lead among survivors. Let each pilot finish its current
    // pass and recovery before changing tactics, even if the leader dies.
    if (!ace.committed()) {
        const int lead = int(elapsed / leadSeconds) % survivors;
        const int role = (rank + survivors - lead) % survivors;
        ace.playstyle = role == 0 ? EnemyPlaystyle::FIRING_RUN : EnemyPlaystyle::PURSUE;
        if (role != 0) ace.breakDirection = role == 1 ? 1.f : -1.f;
    }

    // A close pass can force a bank during a firing run. Continue on the
    // new heading instead of snapping back to the original attack line.
    if (ace.playstyle == EnemyPlaystyle::FIRING_RUN && ace.commitTimer > 0)
        ace.runHeading = ace.direction;

    // Stagger new attacks without cancelling a shot already lined up.
    // Normal pilots still handle steering, target reaction and avoidance.
    const float cooldown = ai.shotCooldown;
    if (holdFire) ai.shotCooldown = std::numeric_limits<float>::infinity();
    ai.update(dt,target,{},ace.radius);
    ai.shotCooldown = cooldown;
}
}
