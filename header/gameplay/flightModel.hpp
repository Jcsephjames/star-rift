#pragma once
#include <raylib.h>
#include <cmath>
#include <algorithm>

// All modes use the same world-space flight and bolt geometry.
inline constexpr float WORLD_TRAVEL_SPEED_SCALE = .90f;
inline constexpr float COMBAT_SIZE_SCALE = 1.20f;

namespace flight {
inline constexpr float normalTurnRate = 175.f, tightTurnRate = 400.f;
inline constexpr float boostStallSeconds = 2.5f;

inline constexpr float fireRateScale(bool braking, bool brakeBarrage = false) {
    return braking ? (brakeBarrage ? .75f : .5f) : 1.f;
}

enum class RollSpace { Ship, Screen };

struct Controls {
    float turnRate = 0; // clockwise degrees per second
    bool boost = false, brake = false;
    int roll = 0; // one press, -1 left or +1 right
    bool bomb = false, flip = false; // one press, even when a frame is subdivided
    RollSpace rollSpace = RollSpace::Ship; // AI dodges are relative to the wings.
    Vector2 dodge{}; // One right-stick flick in screen coordinates.
};

inline float turn(float heading, float degrees) {
    const float angle = std::fmod(heading + degrees, 360.f);
    return angle < 0 ? angle + 360.f : angle;
}

inline Vector2 forward(float heading) {
    float angle = (heading-90.f)*DEG2RAD;
    return {std::cos(angle),std::sin(angle)};
}

// Keyboard and AI wing rolls add to cruise. A stick dodge takes over motion
// for the same half second, with a pull-up in the 90 degrees behind the ship.
struct Roll {
    static constexpr float duration = .5f, recovery = .5f, cost = 100, distance = 90;
    static constexpr float apex = .17f;
    enum class Kind { Wing, Dodge, Reverse, Slide };
    static constexpr float slideDistance = 135.f;
    Vector2 velocity{};
    float remaining = 0, cooldown = 0;
    float recoveryTime = recovery;
    Kind kind = Kind::Wing;
    float entry = 0, exitHeading = 0, entrySpeed = 0;

    bool dodging() const { return remaining>0 && (kind==Kind::Dodge || kind==Kind::Reverse); }
    bool sliding() const { return remaining>0 && kind==Kind::Slide; }
    bool reversing() const { return remaining>0 && kind==Kind::Reverse; }

    static bool behind(Vector2 unit, float heading) {
        const auto nose = forward(heading);
        // Include both 45 degree edges, allowing for float error around north.
        return unit.x*nose.x + unit.y*nose.y <= -std::sqrt(.5f)+1e-6f;
    }

    bool start(Kind type, float reserve, bool locked) {
        if (locked || cooldown>0 || reserve<cost) return false;
        kind = type;
        remaining = duration;
        cooldown = duration + recoveryTime;
        return true;
    }

    bool begin(int side, float heading, float reserve, bool locked, bool slide = false, float reach = distance) {
        if (!side || !start(slide ? Kind::Slide : Kind::Wing,reserve,locked)) return false;
        const float speed = side*(slide ? slideDistance : reach)/duration;
        velocity = {std::cos(heading*DEG2RAD)*speed,std::sin(heading*DEG2RAD)*speed};
        return true;
    }

    bool beginDodge(Vector2 unit, float heading, float speed, float reserve, bool locked, float reach = distance) {
        const bool rear = behind(unit,heading);
        if (!start(rear ? Kind::Reverse : Kind::Dodge,reserve,locked)) return false;
        velocity = {unit.x*reach/duration,unit.y*reach/duration};
        if (rear) {
            entry = heading;
            exitHeading = turn(0,std::atan2(unit.x,-unit.y)*RAD2DEG);
            entrySpeed = speed;
        }
        return true;
    }

    // Integral of the two speed curves. Evaluating differences keeps a step
    // across the apex accurate without anchoring the ship to a pre-wrap point.
    Vector2 reverseOffset(float elapsed) const {
        const float a = std::clamp(elapsed/apex,0.f,1.f);
        const float b = std::clamp((elapsed-apex)/(duration-apex),0.f,1.f);
        const float in = entrySpeed*apex*(a-a*a+a*a*a/3.f);
        const float out = entrySpeed*(duration-apex)*(b*b-b*b*b/3.f);
        const auto initial = forward(entry), final = forward(exitHeading);
        return {initial.x*in+final.x*out,initial.y*in+final.y*out};
    }

    void pullUp(float& heading, float dt) {
        const float elapsed = duration-remaining;
        const auto from = reverseOffset(elapsed), to = reverseOffset(elapsed+dt);
        velocity = {(to.x-from.x)/dt,(to.y-from.y)/dt};
        const float t = std::clamp((elapsed+dt-.035f)/.34f,0.f,1.f);
        const float delta = std::remainder(exitHeading-entry,360.f);
        heading = t>=1 ? exitHeading : turn(entry,delta*t*t*(3-2*t));
    }

    float tick(float dt) {
        const float active = std::min(dt, remaining);
        // Round off tiny remainders so a press at exactly one second isn't lost.
        auto countdown = [dt](float time) { return time-dt > .00001f ? time-dt : 0.f; };
        remaining = countdown(remaining);
        cooldown = countdown(cooldown);
        return active;
    }

    float widthFactor() const {
        if (remaining<=0 || reversing() || sliding()) return 1.f;
        const float factor=std::cos(2*PI*(1-remaining/duration));
        return std::copysign(std::max(.12f,std::abs(factor)),factor);
    }

    float lengthFactor() const {
        if (!reversing()) return 1.f;
        const float pitch = std::min((duration-remaining)/apex,remaining/(duration-apex));
        return std::max(.18f,std::cos(.5f*PI*pitch));
    }
};

// Cruise continuously, integrating the turn over the frame so the radius is independent of frame rate.
inline Vector2 velocity(float finalHeading, float degrees, float baseSpeed, float boostFactor,
                        bool boosting, bool braking) {
    float speed = baseSpeed * WORLD_TRAVEL_SPEED_SCALE * (braking ? .5f : 1.f) * (boosting ? boostFactor : 1.f);
    const float half = .5f * degrees * DEG2RAD;
    if (std::abs(half) > .00001f) speed *= std::sin(half)/half;
    auto axis = forward(finalHeading - .5f*degrees);
    return {axis.x*speed,axis.y*speed};
}

inline void advance(Vector2& position, Vector2 travel, float dt, Vector2 impulse = {}) {
    position.x += (travel.x + impulse.x)*dt;
    position.y += (travel.y + impulse.y)*dt;
}

struct Engine {
    float speed, boost, capacity;
    float regenMultiplier = 1, stallDuration = boostStallSeconds;
    bool disabled = false, canFlip = false, canSlide = false;
    float dodgeDistance = Roll::distance;
};

// Views onto each pilot's persistent controls. Reserve is in engine units.
struct Pilot {
    float& heading;
    Roll& roll;
    float& reserve;
    bool& stalled;
    float& stallTime;
    Vector2 previousTravel{}; // Excludes recoil so collisions cannot amplify a reversal.
};
struct Motion {
    Vector2 travel;
    bool boosting;
};

// Propulsion reserves also govern the Arcade aces' special moves.
inline bool updateReserve(Pilot pilot, Engine engine, Controls input, float dt,
                          float rolling, float cruising) {
    if (engine.disabled) {
        pilot.reserve = pilot.stallTime = 0;
        pilot.stalled = false;
    } else {
        if (pilot.reserve < 1) pilot.stalled = true;
        if (pilot.stalled) {
            pilot.stallTime = std::min(engine.stallDuration,pilot.stallTime + dt);
            if (pilot.stallTime >= engine.stallDuration && !input.boost && !input.brake) {
                pilot.stalled = false;
                pilot.stallTime = 0;
                pilot.reserve = 1;
            }
        }
        if (!pilot.stalled && !input.boost && !input.brake)
            pilot.reserve += 300.f * engine.regenMultiplier * (dt-rolling);
        pilot.reserve = std::min(pilot.reserve,engine.capacity);
    }
    const bool powered = !engine.disabled && !pilot.stalled && pilot.reserve > 0;
    const bool boosting = powered && input.boost;
    if (powered && input.brake) pilot.reserve -= 60.f*cruising;
    if (boosting) pilot.reserve -= 120.f*cruising;
    pilot.reserve = std::max(0.f,pilot.reserve);

    return boosting;
}

// Integrate propulsion identically for human and AI controls. Collision impulses
// affect position but stay out of the propulsion velocity used for aiming.
inline Motion flyStep(Vector2& position, Pilot pilot, Engine engine, Controls input,
                      float dt, Vector2 impulse) {
    const float degrees = input.turnRate*dt;
    if (input.flip && engine.canFlip) pilot.heading = turn(pilot.heading,180.f);
    pilot.heading = turn(pilot.heading,degrees);
    // Facing down swaps the wings on screen. Exactly sideways, keep the usual vertical roll.
    if (input.rollSpace == RollSpace::Screen && pilot.heading > 90.f && pilot.heading < 270.f)
        input.roll = -input.roll;
    if (pilot.roll.begin(input.roll,pilot.heading,pilot.reserve,pilot.stalled || engine.disabled,
                         engine.canSlide,engine.dodgeDistance))
        pilot.reserve -= Roll::cost;
    const bool sliding = pilot.roll.sliding();
    const float rolling = pilot.roll.tick(dt);
    const float cruising = sliding ? dt-rolling : dt;
    const bool boosting = updateReserve(pilot,engine,input,dt,rolling,cruising);

    Vector2 travel = velocity(pilot.heading,degrees,engine.speed,engine.boost,boosting,input.brake);
    if (rolling > 0) {
        const float fraction = rolling/dt;
        if (sliding) {
            travel.x *= 1.f-fraction;
            travel.y *= 1.f-fraction;
        }
        travel.x += pilot.roll.velocity.x*fraction;
        travel.y += pilot.roll.velocity.y*fraction;
    }
    advance(position,travel,dt,impulse);
    return {travel,boosting && cruising>0};
}

inline Motion fly(Vector2& position, Pilot pilot, Engine engine, Controls input,
                  float dt, Vector2 impulse = {}) {
    auto& roll = pilot.roll;
    if (engine.canSlide && !input.roll) {
        const float angle = pilot.heading*DEG2RAD;
        const float across = input.dodge.x*std::cos(angle)+input.dodge.y*std::sin(angle);
        if (std::abs(across) >= .7f) {
            input.roll = across > 0 ? 1 : -1;
            input.rollSpace = RollSpace::Ship;
            input.dodge = {};
        }
    }
    if (input.dodge.x || input.dodge.y) {
        const float prior = std::hypot(pilot.previousTravel.x,pilot.previousTravel.y);
        const float speed = prior>0 ? prior : engine.speed*WORLD_TRAVEL_SPEED_SCALE;
        if (roll.beginDodge(input.dodge,pilot.heading,speed,pilot.reserve,pilot.stalled || engine.disabled,
                            engine.dodgeDistance))
            pilot.reserve -= Roll::cost;
    }
    if (!roll.dodging()) return flyStep(position,pilot,engine,input,dt,impulse);
    if (dt<=0) return {};

    // Lock the dodge vector at the flick. Ordinary dodges still allow steering.
    // Match tick's tolerance so accumulated rounding cannot switch boost back
    // on for a fraction of a microsecond at the end of a half-second roll.
    const float active = dt-roll.remaining > .00001f ? roll.remaining : dt;
    Controls during{};
    if (roll.reversing()) roll.pullUp(pilot.heading,active);
    else {
        during.turnRate = input.turnRate;
        during.flip = input.flip;
    }
    Engine coasting = engine;
    coasting.speed = 0;
    const Motion dodge = flyStep(position,pilot,coasting,during,active,impulse);
    if (active>=dt) return dodge;

    // Resume propulsion for exactly the part of this frame after the dodge.
    input.flip = false;
    input.roll = 0;
    const Motion after = flyStep(position,pilot,engine,input,dt-active,impulse);
    const float part = active/dt;
    return {{dodge.travel.x*part+after.travel.x*(1-part),
             dodge.travel.y*part+after.travel.y*(1-part)},after.boosting};
}

// Base stats shared by the Arcade roster and both campaign squadrons.
struct Fighter {
    float speed, boost;
    int power;
    float shotSpeed, cooldown, range;
    Vector2 size;
    float capacity;
};
inline constexpr Fighter kestrel{200,1.65f,10,600,.4f,640,{4,10},325};
inline constexpr Fighter courier{215,1.5f,7,720,.12f,500,{3,9},325};
inline constexpr Fighter boilerLance{180,1.2f,12,500,.5f,820,{3,12},300};
inline constexpr Fighter blackDraft{250,1.8f,8,800,.30f,600,{3,12},500};
inline constexpr Fighter sootMoth{230,1.6f,8,750,.25f,550,{3,15},375};
inline constexpr Fighter cinderHauler{175,1.3f,14,550,.45f,760,{5,14},350};
}
