#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <raymath.h>
#include <optional>

inline constexpr float impactGraceSeconds = .16f;

// Normal points from the other body towards the player. Respect arena wrapping.
Vector2 ContactOffset(Vector2 from, Vector2 to, bool wrap = true);
inline float ContactClosingSpeed(Vector2 playerVelocity, Vector2 otherVelocity, Vector2 normal) {
    return fmaxf(0.0f, -Vector2DotProduct(Vector2Subtract(playerVelocity, otherVelocity), normal));
}
// Speed unlocks damage, but stops increasing it at 300 pixels/second.
inline float ContactSpeedFactor(float closing) {
    return Clamp((closing - 20.0f) / 280.0f, 0.0f, 1.0f);
}
inline float ContactBounceSpeed(float closing) {
    return fminf(closing * 0.15f, 45.0f);
}

inline float HullDamage(float closing, int power, float tier=1.f) {
    return (8.f + 300.f*.09f + power*.38f) * ContactSpeedFactor(closing) * tier;
}

// Normal points towards the friendly hull. Both arenas use the same entry
// threshold, closing speed, separation and single impulse on first contact.
struct HullContact {
    Vector2 normal;
    float closing, correction;
    bool fresh;

    void separate(Vector2& friendly, Vector2& other, Vector2& recoil, Vector2& otherRecoil,
                  float share=.5f) const {
        friendly = Vector2Add(friendly,Vector2Scale(normal,correction*share));
        other = Vector2Subtract(other,Vector2Scale(normal,correction*(1-share)));
        if (!fresh) return;
        const float impulse = closing + ContactBounceSpeed(closing);
        recoil = Vector2Add(recoil,Vector2Scale(normal,impulse*share));
        otherRecoil = Vector2Subtract(otherRecoil,Vector2Scale(normal,impulse*(1-share)));
    }
};

// The largest fleet is Arcade's 24 ships. Keep the previous slot with each
// hull so removing a raider or reusing an Arcade slot cannot transfer contact.
struct FleetContacts {
    std::uint32_t slot = 0, touching = 0, next = 0;
    static std::uint32_t bit(std::size_t i) { return i<32 ? 1u<<i : 0; }
};

// A separation can push a hull into its neighbour or against the sector wall.
// Recheck crowded groups, applying recoil only on the first pass.
template<class ShipAt, class ResolvePair>
void SeparateFleet(std::size_t count, ShipAt ship, ResolvePair resolve) {
    for (int pass=0; pass<8; ++pass) {
        bool moved = false;
        for (std::size_t i=0; i<count; ++i) {
            auto& a = ship(i);
            for (std::size_t j=i+1; j<count; ++j) {
                auto& b = ship(j);
                bool touching = pass>0 || (a.contacts.touching & b.contacts.slot);
                const bool hit = resolve(a,b,touching);
                if (hit || (pass==0 && touching)) {
                    a.contacts.next |= FleetContacts::bit(j);
                    b.contacts.next |= FleetContacts::bit(i);
                }
                moved |= hit;
            }
        }
        if (!moved) break;
    }
    for (std::size_t i=0; i<count; ++i) {
        auto& state = ship(i).contacts;
        state = {FleetContacts::bit(i),state.next};
    }
}
