#pragma once
#include "flightModel.hpp"
#include <raymath.h>
#include <string>
#include <vector>

// Arcade and each campaign sortie own distinct racks. Neither needs to know
// how the other mode represents its targets, upgrades or damage events.
namespace bomb {
inline constexpr int standardCapacity = 2;
inline constexpr float fuse = 2.0f, armTime = 0.25f;
inline constexpr float triggerRadius = 10.0f * COMBAT_SIZE_SCALE;
inline constexpr float blastRadius = 115.0f * COMBAT_SIZE_SCALE;
inline constexpr float targetDamage = 40.0f, selfDamage = 20.0f;

struct Charge {
    Vector2 position;
    double age = 0;
    unsigned sourceSpawnId = 0;
    std::string sourceName;
};

// Active charges can outlive a ship, including when an enemy slot is reused.
struct Field {
    std::vector<Charge> active;
    template<class Contact, class Detonate>
    void update(float dt, Contact contact, Detonate detonate) {
        updateCharges(dt,contact,[&](const Charge& charge) { return detonate(charge.position); });
    }
    template<class Contact, class Detonate>
    void updateCharges(float dt, Contact contact, Detonate detonate) {
        for (auto it = active.begin(); it != active.end();) {
            it->age += dt;
            if (it->age + 1e-7 >= fuse || (it->age + 1e-7 >= armTime && contact(it->position))) {
                const Charge charge = *it;
                it = active.erase(it);
                if (!detonate(charge)) return; // The blast ended the run.
            } else ++it;
        }
    }
};

inline bool Within(Vector2 a, Vector2 b, float radius) {
    const float dx = a.x - b.x, dy = a.y - b.y;
    return dx * dx + dy * dy <= radius * radius;
}

// Save head-on passes for the guns. For tail chases and crossing traffic,
// test the closest approach to a stationary charge during its armed window,
// then the target's predicted position when the fuse runs out.
inline bool OnBlastCourse(Vector2 position, Vector2 direction, Vector2 target,
                          Vector2 velocity, float radius) {
    const Vector2 gap = Vector2Subtract(position,target);
    // Reject distant or receding targets before computing an exact range.
    constexpr float range = 2.5f*blastRadius;
    if (std::abs(gap.x)>range || std::abs(gap.y)>range) return false;
    const float closing = Vector2DotProduct(velocity,gap);
    if (closing <= 0) return false;
    const float distance = Vector2Length(gap);
    if (distance > range || Vector2DotProduct(direction,gap) < -.5f*distance) return false;
    const float time = std::clamp(closing/Vector2LengthSqr(velocity),armTime,fuse);
    return Within(Vector2Scale(velocity,time),gap,triggerRadius+radius) ||
           Within(Vector2Scale(velocity,fuse),gap,blastRadius-radius);
}

struct Bay {
    int ammo = standardCapacity;
    float cooldown = 0;

    bool ready() const { return ammo>0 && cooldown<=0; }
    void tick(float dt) { cooldown = std::max(0.f,cooldown-dt); }

    bool deploy(Field& field, Vector2 position) {
        if (ammo <= 0) return false;
        field.active.push_back({position});
        --ammo;
        return true;
    }

    bool tryDrop(Field& field, Vector2 position, Vector2 direction,
                 Vector2 target, Vector2 velocity, float radius) {
        if (!ready() || !OnBlastCourse(position,direction,target,velocity,radius)) return false;
        for (const auto& charge : field.active)
            if (Within(charge.position,position,blastRadius)) return false;
        cooldown = fuse;
        return deploy(field,position);
    }
};

// A persistent ship can keep its own charges. Short-lived enemies share a field.
struct Rack : Bay, Field {
    int capacity = standardCapacity;
    bool drop(Vector2 position) { return deploy(*this,position); }
    bool tryDrop(Vector2 position, Vector2 direction, Vector2 target, Vector2 velocity, float radius) {
        return Bay::tryDrop(*this,position,direction,target,velocity,radius);
    }
};

// Fraction of the circular hitbox covered by the blast.
inline float BlastCoverage(Vector2 origin, Vector2 centre, float radius) {
    if (radius <= 0.0f) return Within(origin, centre, blastRadius) ? 1.0f : 0.0f;
    const double r = radius, R = blastRadius;
    const double dx = double(origin.x) - centre.x, dy = double(origin.y) - centre.y;
    if (std::abs(dx) >= R + r || std::abs(dy) >= R + r) return 0.0f;
    const double d = std::hypot(dx,dy);
    if (d >= R + r) return 0.0f;
    if (d <= std::abs(R - r)) return float(std::min(1.0, R * R / (r * r)));
    const double a = std::clamp((d*d + r*r - R*R) / (2*d*r), -1.0, 1.0);
    const double b = std::clamp((d*d + R*R - r*r) / (2*d*R), -1.0, 1.0);
    const double area = r*r * (std::acos(a) - a * std::sqrt(1 - a*a))
                      + R*R * (std::acos(b) - b * std::sqrt(1 - b*b));
    return float(std::clamp(area / (std::acos(-1.0) * r*r), 0.0, 1.0));
}
}
