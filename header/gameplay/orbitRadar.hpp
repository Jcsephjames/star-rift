#pragma once
#include <raylib.h>
#include <cmath>

namespace campaign::orbit {
inline constexpr float range = 1050;
inline constexpr float starterSweepSeconds = 5;

// The return belongs to the enemy, so removal and respawning can't transfer a
// stale contact to a different ship. The position is fixed in world space.
struct Echo {
    Vector2 position{};
    float seenAt = -1;
};

struct Radar {
    float sweepSeconds = starterSweepSeconds;

    // Clockwise from twelve o'clock, in the same coordinates as DrawRing.
    float angle(float elapsed) const {
        return 360.f*std::fmod(elapsed,sweepSeconds)/sweepSeconds-90.f;
    }

    float strength(const Echo& echo, float now) const {
        const float age=(now-echo.seenAt)/sweepSeconds;
        if (echo.seenAt<0 || age<0 || age>=1) return 0;
        return 1-age*age;
    }
};

// Compare both ends of a flight step so a moving contact can't skip the beam.
// The forward test excludes crossings of the opposite side of the dial.
struct Sweep {
    Vector2 before, after;
    static Vector2 direction(float degrees) {
        return {std::cos(degrees*DEG2RAD),std::sin(degrees*DEG2RAD)};
    }
    Sweep(const Radar& radar, float start, float end)
        : before(direction(radar.angle(start))), after(direction(radar.angle(end))) {}

    bool crosses(Vector2 from, Vector2 to) const {
        if (to.x*to.x+to.y*to.y>range*range || after.x*to.x+after.y*to.y<=0) return false;
        const float a=before.x*from.y-before.y*from.x;
        const float b=after.x*to.y-after.y*to.x;
        return (a>0 && b<=0) || (a<0 && b>=0);
    }
};
}
