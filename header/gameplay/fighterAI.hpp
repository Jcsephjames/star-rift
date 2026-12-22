#pragma once
#include "flightModel.hpp"
#include <deque>
#include <functional>
#include <optional>

enum class EnemyTier {
    GRUNT,
    RARE,
    ELITE,
    WING_LEADER,
    FALCON,
    ADMIRAL,
    DEATH_STAR
};

enum class EnemyPlaystyle {
    STALKER,
    FIRING_RUN,
    PURSUE,
    BOSS_GUNNER,
    BOSS_BLADE,
    BOSS_STATION
};

namespace rift {
enum class Kill { None, Laser, Bomb, Ram, Blades, Equipment };
inline constexpr float telegraphDuration = .25f;
inline constexpr float fighterRadius = 28.f * COMBAT_SIZE_SCALE;
inline constexpr float engagementRange = 520.f;
inline float NormalizeAngle(float angle) {
    while (angle >= 360.0f) angle -= 360.0f;
    while (angle < 0.0f) angle += 360.0f;
    return angle;
}

inline float AngleDifference(float from, float to) {
    float diff = to - from;
    while (diff > 180.0f) diff -= 360.0f;
    while (diff < -180.0f) diff += 360.0f;
    return diff;
}

float collisionMultiplier(EnemyTier tier);
EnemyPlaystyle pickPlaystyle(EnemyTier tier, int roll);

// Keep the newest observation old enough for the pilot to act on, plus all
// newer ones. Use simulation time so pausing and frame subdivision are safe.
template<class T>
class ReactionDelay {
    struct Sample { double time; T value; };
    std::deque<Sample> history;
    double elapsed = 0;
public:
    T observe(float dt, const T& now, float delay = .5f) {
        if (dt > 0 || history.empty()) {
            elapsed += dt;
            history.push_back({elapsed,now});
        }
        while (history.size() > 1 && elapsed - history[1].time >= delay)
            history.pop_front();
        return history.front().value;
    }

    float age() const { return history.empty() ? 0.f : float(elapsed - history.front().time); }
    void reset() { history.clear(); elapsed = 0; }
};

struct Target {
    Vector2 position, travelVelocity;
    float radius;
};

// Only the pilot persists between steps. Missions supply a target, a source
// of randomness and a destination for bolts, without borrowing Arcade globals.
struct Pilot {
    EnemyPlaystyle playstyle = EnemyPlaystyle::STALKER;
    float direction = 0, breakDirection = 1;
    float timeSinceLastShot = 0, telegraphTimer = 0, pendingFireDirection = 0;
    float repositionTimer = 0, commitTimer = 0, runHeading = 0;
    float hitFlashTimer = 0, rotationRate = 0;
    float thrustIntensity = .7f, thrustBoost = 1;
    Vector2 velocity{}, contactRecoil{};
    float collisionDamageCooldown = 0;
    ReactionDelay<Target> sightings{};
    Target track(float dt, const Target& sighting);
    void beginStep(float dt);
    void finishStep(float dt, Vector2& position, Vector2 previous, float previousHeading);

    bool committed() const { return commitTimer>0 || telegraphTimer>0 || repositionTimer>0; }
};

struct FighterAI {
    Pilot& pilot;
    Vector2& position;
    float speed, shotCooldown;
    std::function<int(int,int)> random;
    std::function<void(float)> emit;
    // Arcade's asteroid field can adjust the heading and maximum turn rate.
    // On a locked run the pilot checks its line of fire after banking.
    using ThreatCheck = std::function<void()>;
    std::function<ThreatCheck(float&,float&,bool)> avoid{};
    float breakOffRange = 0; // Space needed to line up a fresh pass.

    void update(float dt, const Target& sighting, std::optional<Vector2> waypoint = {},
                float radius = fighterRadius);
    void move(float desiredAngle, float dt, float thrustScale = 1.f);
    void straight(float dt, float thrustScale = 1.f, bool lockHeading = false);
    void reposition(float dt, float angleToPlayer);
    void fire(float direction, bool peelAfter);
    bool peelAway(float dt, const Target& target, float distance, float angleToPlayer, float radius);
private:
    void turnToward(float angle, float turnSpeed, float dt);
    void startTelegraph(float fireDirection);
    void endCommit();
    void stalk(float dt, float distance, float angleToPlayer, const Target& target);
    void firingRun(float dt, float distance, float angleToPlayer, const Target& target, Vector2 livePosition);
    void pursue(float dt, float distance, float angleToPlayer, const Target& target);
};
}
