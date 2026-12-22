#pragma once
#include "owner.hpp"
#include <utility>

namespace riftGear::railCannon {
// Owner::start begins the charge. Sample the aim when it ends, so the
// shooter can steer throughout the wind-up.
bool charge(Owner owner);

struct Shot {
    using Hit = std::pair<float,int>; // beam entry fraction and target ID
    float damage;
    int limit;
    std::array<Hit,5> hits{};
    int count = 0;

    // Report one intersection per target, in any order, up to the first
    // solid obstacle. Only the nearest four (five with Pierce) take damage.
    void intercept(int target, float entry);
    bool full() const { return count == limit; }
    float end(float obstacle) const;
};
std::optional<Shot> discharge(Owner owner);
void refundKill(Owner owner);
void drawCharge(Owner owner, Vector2 nose, Vector2 forward, Color colour=SKYBLUE);
void drawBeam(Vector2 start, Vector2 end, float alpha, Color weapon=BLANK);
} // namespace riftGear::railCannon
