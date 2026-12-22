#include "arcadePickups.hpp"
#include "arcadeSolids.hpp"
#include "arenaHull.hpp"
#include "bombs.hpp"
#include "pickups.hpp"
#include "scrap.hpp"

namespace arcade3d {
namespace {
constexpr Color graphite{33,38,47,255}, steel{121,139,144,255}, silver{210,218,210,255};
constexpr Color brass{216,138,54,255}, gold{255,205,54,255};

// Kill rewards can share both an origin and velocity. Separate their
// silhouettes locally, always within the existing pickup radius.
float separation(Vector2 p,Vector2 other,bool horizontal,float tie) {
    const auto d=ContactOffset(other,p);
    const float gap=horizontal ? d.x : d.y;
    // Push apart in the order the drops are drifting. Use a fixed order
    // only while their centres coincide on this axis.
    return std::copysign(std::max(0.f,1.f-Vector2Length(d)/28.f),gap==0 ? tie : gap);
}

Matrix floating(Vector2 p,float scale,float t) {
    auto m=MatrixScale(scale,scale,scale);
    m=MatrixMultiply(m,MatrixRotateZ(.32f*std::sin(2.35f*t)));
    m=MatrixMultiply(m,MatrixRotateX(.29f+.17f*std::cos(1.8f*t)));
    m=MatrixMultiply(m,MatrixRotateY(.18f*std::sin(t*1.54f)));
    return MatrixMultiply(m,MatrixTranslate(p.x,0,p.y+1.2f*std::sin(3*t)));
}
}

Vector2 dropCentre(Vector2 p,arena::Pickup type) {
    using arena::Pickup;
    const bool bomb=type==Pickup::Bomb;
    float scrap=0,repair=0;
    if (type!=Pickup::Scrap) {
        if (const auto* drop=NearestScrapPickup(p,28))
            scrap=separation(p,drop->position,!bomb,bomb ? -1.f : 1.f);
    }
    if (type!=Pickup::Repair && !asteroidsMode) {
        if (const auto* drop=NearestRepairPickup(p,28))
            repair=separation(p,drop->position,!bomb,-1.f);
    }
    if (bomb) return {p.x,p.y+15*(std::abs(scrap)>std::abs(repair) ? scrap : repair)};
    const auto* refill=NearestBombDrop(p);
    return {p.x+13*(scrap+repair),p.y+(refill ? 11*separation(p,*refill,false,1) : 0)};
}

void drawRepairCanister(Vector2 centre,float extent,Color tier,float remaining) {
    const float t=rift::arcadeRepairLifetime-remaining;
    const Solid pod{floating(centre,extent/24,t),std::min(1.f,remaining*.5f)};
    // The glass reservoir carries the repair tier. A raised white cross is
    // legible even when the gold tier is alongside a bomb refill.
    pod.plate({0,0,0},16,7,22,3,graphite);
    pod.plate({0,2,0},13,5,15,2,ColorLerp(graphite,tier,.54f));
    pod.plate({0,4.35f,0},12,1,13,1.6f,ColorLerp(graphite,tier,.78f));
    for (int side:{-1,1}) {
        const float z=side*8.8f;
        pod.plate({0,1,z},17,7.5f,4.7f,1.15f,steel);
        pod.plate({0,4.75f,z},9,1,2.5f,.6f,graphite);
        pod.light({0,5.27f,z},6,.38f,1.3f,tier);
        pod.plate({side*7.35f,2.2f,0},2,4,14,.45f,brass);
        pod.light({side*5.6f,4.6f,0},1.65f,.75f,11,tier);
    }
    pod.plate({0,1,-11.2f},8,4.5f,2.7f,.75f,silver);
    pod.light({0,5,0},9,.72f,3,WHITE);
    pod.light({0,5,0},3,.72f,9,WHITE);
}

void drawBombRefill(Vector2 centre,float remaining) {
    const float t=bomb::pickupLifetime-remaining;
    const Solid crate{floating(centre,COMBAT_SIZE_SCALE,t+.85f),std::min(1.f,remaining*.5f)};
    // The gold transport frame distinguishes a pickup from a live charge.
    crate.plate({0,0,0},24,5,24,4,brass);
    crate.plate({0,2.4f,0},23.6f,1.8f,23.6f,4,gold);
    crate.plate({0,3.2f,0},19.8f,1,19.8f,3,graphite);
    for (int i=0;i<3;++i) {
        const auto m=MatrixMultiply(MatrixRotateY(i*2*PI/3),crate.transform);
        const Solid clip{m,crate.opacity};
        clip.plate({0,4.5f,-6.65f},6,2.7f,4.3f,1.3f,silver);
        clip.plate({0,5.9f,-7.15f},3.5f,.6f,1.4f,.35f,steel);
    }
    crate.disc({0,5,0},6.5f,3.5f,12,steel);
    crate.disc({0,6.5f,0},5.7f,2.8f,12,graphite);
    crate.disc({0,7.6f,0},4.6f,2.5f,12,brass);
    crate.disc({0,8.8f,0},3.9f,1.4f,12,BOMB_GOLD);
    crate.light({-.7f,9.56f,-.6f},3.7f,.3f,3.7f,{255,255,195,255});
}
}
