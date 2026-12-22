#pragma once
#include "shipCollision.hpp"
#include "globals.hpp"

namespace campaign {
struct Escort;
struct ShipSystems;
}

// Rift Fight and Asteroids share a wrapping arena. Campaign sectors have walls.
namespace arena {
inline Vector2 nearest(Vector2 point, Vector2 reference, bool wraps=true) {
    return Vector2Add(reference,ContactOffset(reference,point,wraps));
}

// All arena modes use the same lead pickup rules. Only a hunt adds escorts.
enum class Pickup { Scrap, Repair, Bomb };
struct Collector {
    const campaign::ShipSystems* systems = nullptr;
    campaign::Escort* wing = nullptr; // Null for the lead.
};
Collector collector(Pickup type, const flight::hull::Pose& lead,
                    Vector2 pos, float radius, float spriteRadius);

template<class Pickup, std::size_t N>
const Pickup* nearestPickup(const Pickup (&drops)[N], Vector2 from, float range, const Pickup* exclude=nullptr) {
    const Pickup* result = nullptr;
    float best = range*range;
    for (const auto& drop : drops) {
        if (!drop.active || drop.lifetime <= 0 || &drop==exclude) continue;
        const float d = Vector2LengthSqr(ContactOffset(from,drop.position,true));
        if (d < best) { best = d; result = &drop; }
    }
    return result;
}

// The broad phase uses only centres and conservative radii. Avoid building
// two rotated poses for every pair in every fleet separation pass.
template<class A, class B>
std::optional<HullContact> contact(const A& a,const B& b,Vector2 offset,Vector2 va,Vector2 vb,bool& touching) {
    if (!flight::hull::mayContact(offset,touching,a.radius+b.radius)) return {};
    auto body = a.pose();
    body.centre = Vector2Add(b.position,offset);
    return flight::hull::contact(body,b.pose(),va,vb,touching);
}

template<class Emit>
void wrappedCopies(const flight::hull::Pose& body, Emit emit, float effectRadius=0) {
    const auto box = flight::hull::bounds(body);
    const float x = std::max(effectRadius,box.reach({1,0})), y = std::max(effectRadius,box.reach({0,1}));
    const float dx = body.centre.x<x ? gameWidth : body.centre.x>gameWidth-x ? -gameWidth : 0;
    const float dy = !yWrapping ? 0 : body.centre.y<y ? gameHeight : body.centre.y>gameHeight-y ? -gameHeight : 0;
    auto copy = body;
    if (dx) {
        copy.centre.x += dx;
        emit(copy);
    }
    if (dy) {
        copy.centre.y += dy;
        if (dx) emit(copy);
        copy.centre.x = body.centre.x;
        emit(copy);
    }
}
}
