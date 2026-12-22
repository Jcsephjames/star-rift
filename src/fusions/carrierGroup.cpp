#include "fusions/carrierGroup.hpp"
#include "fusionCombat.hpp"
#include <raymath.h>

namespace riftGear::carrierGroup {
namespace {
constexpr float stagger = .14f, ignition = .13f;
Vector2 port(const flight::hull::Pose& body,float side) {
    return Vector2Add(body.centre,Vector2Scale(body.right,side*body.model.sprite.width*body.across*.41f));
}
bool deployed(Owner owner) {
    return owner.has(Fusion::CarrierGroup) && owner.active(Kind::Interceptors);
}
}

bool Launcher::ready(Owner owner,float dt) {
    if (dt<=0 || !deployed(owner)) return false;
    reload = std::max(0.f,reload-dt);
    flash = std::max(0.f,flash-dt);
    return reload<=0;
}

std::optional<Rocket> Launcher::fire(Owner owner,const flight::hull::Pose& body) {
    if (!deployed(owner) || reload>0) return {};
    const auto& mods=owner.gear.mods;
    Rocket shot;
    shot.wing = second ? 1.f : -1.f;
    shot.position = port(body,shot.wing);
    shot.initial = shot.direction = Vector2Rotate(body.forward,shot.wing*1.15f);
    shot.damage = missileDamage(owner.rank(Kind::Missiles),mods);
    shot.lockRange = missileRange(mods);
    // Keep the sustained fire rate of the original single-round launcher.
    reload = second ? carrierSalvoDelay(mods,owner.gear)-stagger : stagger;
    second = !second;
    flash = ignition;
    return shot;
}

Vector2 Rocket::advance(Vector2 targetOffset,float dt) {
    if (dt<=0) return {};
    // Leave the wing outwards, then ease the motor onto the shortest turn
    // to the live target. The final approach tracks even a fast moving hull.
    const float turn = std::min(1.f,age/.29f);
    const float steer = turn*turn*(3.f-2.f*turn);
    const float angle = Vector2Angle(initial,targetOffset);
    direction = Vector2Rotate(initial,angle*steer);
    const float speed = 290.f+390.f*turn;
    const auto travel = Vector2Scale(direction,std::min(Vector2Length(targetOffset),speed*dt));
    sampleTime -= dt;
    if (sampleTime<=0) {
        samples=std::min(int(trail.size()),samples+1);
        for (int i=samples-1;i>0;--i) trail[i]=trail[i-1];
        trail[0]={};
        sampleTime=std::max(0.f,sampleTime+1.f/60.f);
    }
    for (int i=0;i<samples;++i) trail[i]=Vector2Subtract(trail[i],travel);
    position=Vector2Add(position,travel);
    age+=dt;
    return travel;
}

void Launcher::drawFlash(const flight::hull::Pose& body) const {
    if (flash<=0) return;
    const auto at=port(body,second?-1.f:1.f);
    const float t=flash/ignition;
    DrawCircleV(at,18.f-7.f*t,Fade(ORANGE,.35f*t));
    DrawCircleV(at,8.f*t,Fade({255,245,197,255},t));
}

void Rocket::draw() const {
    auto prev=position;
    for (int i=0;i<samples;++i) {
        const float t=1.f-float(i)/trail.size();
        const auto next=Vector2Add(position,trail[i]);
        DrawLineEx(next,prev,10.f*t,Fade({36,151,255,255},.42f*t));
        DrawLineEx(next,prev,5.f*t,Fade({88,229,255,255},.95f*t));
        DrawLineEx(next,prev,2.5f*t,Fade(WHITE,t*t));
        prev=next;
    }
    const auto point=[&](float along,float across=0.f) {
        return Vector2{position.x+direction.x*along-direction.y*across,
                       position.y+direction.y*along+direction.x*across};
    };
    DrawCircleV(point(-10),10,{255,155,45,70});
    DrawLineEx(point(-23),point(-5),5,{255,153,36,255});
    DrawLineEx(point(-16),point(-5),3,{255,251,198,255});
    for (int side : {-1,1}) DrawLineEx(point(-1),point(-8,side*5),3,{255,107,38,255});
    DrawLineEx(point(-6),point(6),7,{33,55,76,255});
    DrawLineEx(point(-6),point(6),5,{215,226,236,255});
    DrawLineEx(point(-5,-1),point(5,-1),2,WHITE);
    DrawTriangle(point(12),point(5,-4),point(5,4),{255,95,31,255});
}
} // namespace riftGear::carrierGroup
