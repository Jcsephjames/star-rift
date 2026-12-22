#pragma once
#include "owner.hpp"
#include "shipCollision.hpp"

namespace riftGear::juggernaut {
// Contact and ram damage have independent cooldowns.
bool impact(Owner owner, bool fresh);

// Fields follow the unbanked silhouette, even through a barrel roll.
float fieldRadius(const flight::hull::Pose& body);
float bladeRadius(Owner owner, const flight::hull::Pose& body);

// Both ordinary blades and Juggernaut use this same orbit for hits and art.
struct Orbit {
    static constexpr float turnsPerSecond=1.25f;
    float radius=0, damage=0;
    int count=0;
    std::array<flight::hull::Box,8> cutters{};

    Orbit(Owner owner, const flight::hull::Pose& body);

    // Use the owner's nearest wrapped copy, leaving each target in its own
    // coordinates. Repeated frames on one hull must not consume its ram cooldown.
    template<class Target,class Test>
    std::optional<flight::hull::Box> hit(Target& target,Vector2 offset,float extent,float now,Test test) const {
        if (!radius || now<target.nextBladeHit) return {};
        const float reach=radius+11.f+extent;
        if (Vector2LengthSqr(offset)>reach*reach) return {};
        const Vector2 origin=Vector2Add(target.position,offset);
        for (int i=0;i<count;++i) {
            auto cutter=cutters[i];
            cutter.centre=Vector2Add(origin,cutter.centre);
            if (!test(cutter)) continue;
            // Leave a small timing margin for the next blade on a new frame.
            target.nextBladeHit=now+.9f/(turnsPerSecond*count);
            return cutter;
        }
        return {};
    }
};
} // namespace riftGear::juggernaut
