#pragma once
#include "owner.hpp"
#include <deque>

namespace riftGear::solarEngine {
struct Patch {
    Vector2 position;
    float age, radius;
    bool crest, clearedOwner=false;
};

// One wake per ship. A zero world dimension disables wrapping on that axis.
struct Wake {
    std::deque<Patch> patches;
    float damage=0, lifetime=0, selfBurn=0;
    bool solar=false, sticky=false;

    void clear();
    // True when the hull doubles back through its own ordinary exhaust.
    bool update(Owner owner, const flight::hull::Pose& body, bool boosting, float dt, Vector2 world={});
    bool burnTick(float dt, bool contact, float& cooldown, float& remaining) const;

private:
    bool emitting=false;
    int sinceCrest=0;
    float selfCooldown=0;
    void emit(Vector2 nozzle, float radius, Vector2 world);
};
} // namespace riftGear::solarEngine
