#pragma once
#include "owner.hpp"
#include "shipHull.hpp"

namespace riftGear::carrierGroup {
// One launcher per escort. The caller supplies a valid hostile lock before
// firing so idle patrols never waste either half of a salvo.
struct Rocket {
    Vector2 position{}, direction{};
    float damage = 0, lockRange = 0, age = 0;
    // The caller resolves swept impacts and arena wrapping using this displacement.
    Vector2 advance(Vector2 targetOffset,float dt);
    void draw() const;
private:
    friend struct Launcher;
    float wing = 1, sampleTime = 0;
    Vector2 initial{};
    // Offsets from the nose keep the entire trail together across arena seams.
    std::array<Vector2,13> trail{};
    int samples = 0;
};

struct Launcher {
    bool ready(Owner owner,float dt);
    std::optional<Rocket> fire(Owner owner,const flight::hull::Pose& body);
    void drawFlash(const flight::hull::Pose& body) const;
private:
    float reload = 0, flash = 0;
    bool second = false;
};
} // namespace riftGear::carrierGroup
