#pragma once
#include "riftCombat.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <raymath.h>

namespace arcade {
struct CombatScore {
    enum Event { ShipKill, Tailshot, CloseCall, Reversal, Demolition, Untouchable, Execution, Multikill, Count };
    struct Rule {
        const char* label;
        int base;
        const char* condition;
    };
    static constexpr std::array<Rule, Count> rules{{
        {"SHIP KILL",    100, "Destroy an enemy ship."},
        {"TAILSHOT",     100, "Fire the killing shot into an enemy's tail."},
        {"CLOSE CALL",   150, "Skim a ship or asteroid without touching it."},
        {"REVERSAL",     250, "Turn 120° in 1s, then kill your pursuer within 1.25s."},
        {"DEMOLITION",   400, "Destroy at least three ships in one explosion."},
        {"UNTOUCHABLE",  300, "Finish a wave without taking hull damage."},
        {"EXECUTION",   1000, "Ram a boss for the killing blow."},
        {"MULTIKILL",    100, "Kill again within 2s of your last kill."},
    }};
    struct Tally { int count = 0, points = 0; };
    static constexpr float chainWindow = 2.f;
    static constexpr int maxMultiplier = 5;
    bool enabled = false;
    int multiplier = 1, peak = 1;
    std::array<Tally, Count> totals{};

    void hullHit() {
        if (!enabled) return;
        waveDamaged = true;
        if (multiplier > 1) --multiplier;
    }

    // Base points use the incoming multiplier. Each feat then raises it
    // before paying its own bonus, even when several apply to one kill.
    int kill(int& score, float now, bool tailshot, bool reversal, bool execution) {
        if (!enabled) return 0;
        const int base = award(score, ShipKill);
        if (now <= chainUntil) award(score, Multikill);
        chainUntil = now + chainWindow;
        if (tailshot) award(score, Tailshot);
        if (reversal) award(score, Reversal);
        if (execution) award(score, Execution);
        return base;
    }

    void closeCall(int& score) { award(score, CloseCall); }
    void demolition(int& score) { award(score, Demolition); }
    void clearWave(int& score) {
        if (!waveDamaged) award(score, Untouchable);
        waveDamaged = false;
    }

private:
    bool waveDamaged = false;
    float chainUntil = -1.f;

    int award(int& score, Event event) {
        if (!enabled) return 0;
        if (event != ShipKill) multiplier = std::min(maxMultiplier, multiplier + 1);
        peak = std::max(peak, multiplier);
        const int points = rules[event].base * multiplier;
        score += points;
        ++totals[event].count;
        totals[event].points += points;
        return points;
    }
};

// Stored on each obstacle. A pass has to enter the expanded hull while
// closing and leave it safely. Even a shielded collision spoils the pass.
struct ClosePass {
    static constexpr float margin = 12.f;
    enum class State { Ready, Near, Blocked } state = State::Ready;

    template<class NearHull>
    bool update(Vector2 offset, Vector2 relativeVelocity, float outerRadius,
                bool blocked, NearHull nearHull) {
        const float clear = outerRadius + 1.415f * margin;
        if (Vector2LengthSqr(offset) > clear * clear) {
            const bool earned = !blocked && state == State::Near;
            state = State::Ready;
            return earned;
        }
        if (blocked) state = State::Blocked;
        else if (state == State::Ready && Vector2DotProduct(offset, relativeVelocity) < 0 &&
                 Vector2LengthSqr(relativeVelocity) >= 60.f * 60.f && nearHull(margin))
            state = State::Near;
        return false;
    }
};

// A reversal belongs to the ship that was chasing us before the turn.
// Capture a heading while it is on our six and keep it through the turn.
struct Pursuit {
    float heading = 0, turnBy = -1, killBy = -1;

    bool reversed(float now, float pilotHeading) {
        if (now <= turnBy && std::abs(rift::AngleDifference(heading, pilotHeading)) >= 120.f) {
            killBy = now + 1.25f;
            turnBy = -1;
        }
        return now <= killBy;
    }

    void observe(float now, float pilotHeading, Vector2 toPlayer, Vector2 velocity) {
        if (reversed(now, pilotHeading)) return;
        const float distance = Vector2Length(toPlayer);
        if (distance <= 0 || distance > rift::engagementRange) return;
        if (Vector2DotProduct(toPlayer, flight::forward(pilotHeading)) < .7f * distance ||
            Vector2DotProduct(toPlayer, velocity) < .7f * distance * std::max(60.f, Vector2Length(velocity)))
            return;
        if (now > turnBy) heading = pilotHeading;
        if (std::abs(rift::AngleDifference(heading, pilotHeading)) < 15.f) turnBy = now + 1.f;
    }
};
}
