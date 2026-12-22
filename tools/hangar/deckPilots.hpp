#pragma once
#include "flightCrew.hpp"
#include "shipSelection.hpp"
#include "platform.hpp"

namespace hangarPreview::pilots {
using Id=flightCrew::Id;
struct Berth {
    Id lead, visitor;
    int leadSide=-1;
    constexpr Id on(int side) const {return side==leadSide ? lead : visitor;}
};

// A refit keeps its pilot even when the player repaints or renames the hull.
// The three unassigned fighters host a pair from their own fleet. The rival
// on the mission receiver belongs to a different fleet and stays on the radio.
inline constexpr Berth berths[]={
    {Id::Ward,  Id::Ian},       // Cinder Kestrel
    {Id::Keel,  Id::Nell},      // Boiler Lance / Daybreak
    {Id::Rusk,  Id::Krail},     // Soot Moth
    {Id::Harker,Id::Holt},      // Cinder Hauler / Furnace Door and Iron Edict
    {Id::Nell,  Id::Pip},       // Star Fighter
    {Id::Ian,   Id::Ward},      // Dispatch
    {Id::Krail, Id::Voss},      // Black Draft / Black Warrant
    {Id::Rusk,  Id::Harker},    // Rivet Sickle
    {Id::Ward,  Id::Nell},      // Iron Caravan
    {Id::Dace,  Id::Vex},       // Shrike / Short Count
    {Id::Mox,   Id::Dace},      // Magpie / Loose Change
    {Id::Vex,   Id::Mox,1},     // Jackdaw
    {Id::Ash,   Id::Vex,1},     // Rook / Gilt Talon
    {Id::Nell,  Id::Ian}        // Lifeline
};
static_assert(std::size(berths)==MAX_SHIPS);

constexpr float scale=.38f; // The deck crew's hard hats come up to a pilot's brow.
struct Pose {
    Vector3 feet;
    float yaw,glance,lean;
    crewArt::Gait gait;
};

// Accelerate over the first and last part of a stride, with an even pace
// between them. The foot phase below uses distance, independent of frame rate.
inline float distanceAt(float elapsed,float duration) {
    const float u=std::clamp(elapsed/duration,0.f,1.f);
    constexpr float ease=.13f;
    if(u<ease)return .5f*u*u/(ease*(1-ease));
    if(u>1-ease)return 1-.5f*(1-u)*(1-u)/(ease*(1-ease));
    return (u-.5f*ease)/(1-ease);
}

inline Pose pose(int hull,int side,float service,float transfer=0,bool portrait=false) {
    const auto berth=berths[hull];
    const auto& pilot=flightCrew::member(berth.on(side));
    const bool lead=side==berth.leadSide;
    // Separate the two rounds. Let the welders take their stations first.
    const float time=portrait?0.f:std::max(0.f,service-(lead?2.75f:4.65f));
    const float t=fmodf(time,lead?14.7f:12.9f);
    const float duration=side<0?3.35f:3.0f;
    const float back=duration+2.05f;
    const float away=distanceAt(t-.38f,duration-.38f);
    const float returning=distanceAt(t-back-.38f,duration-.38f);
    const float along=away-returning;
    // Follow the front apron, never the lettering, stairs or service rails.
    const Vector3 inner={side*1.29f,.006f,2.92f};
    const Vector3 outer={side*(side<0?3.32f:2.96f),.006f,side<0?2.77f:2.43f};
    const float distance=Vector3Distance(inner,outer);
    const auto walk=[](float u) {return ramp(0,.085f,u)*(1-ramp(.915f,1,u));};
    float weight=walk(along);
    float travelled=(away+returning)*distance;
    Vector3 feet=Vector3Lerp(inner,outer,along);
    const float heading=atan2f(outer.x-inner.x,outer.z-inner.z)*RAD2DEG;
    const float turnOut=ramp(0,.57f,t)*(1-ramp(duration-.2f,duration+.55f,t));
    const float turnIn=ramp(back-.32f,back+.47f,t)*(1-ramp(back+duration-.14f,back+duration+.52f,t));
    const float inspect=ramp(duration+.24f,duration+1.08f,t)*(1-ramp(back-.5f,back+.15f,t));
    const float idle=-side*(27+inspect*81);
    float yaw=idle+(heading-idle)*turnOut+(heading-side*180-idle)*turnIn;
    // CosmoX moves the entire pad down the aisle. Step away from both
    // edges before it passes, then retrace the motion on the return trip.
    if(transfer>0) {
        const Vector3 clear={side*3.43f,.006f,2.57f};
        travelled+=Vector3Distance(feet,clear)*transfer;
        feet=Vector3Lerp(feet,clear,transfer);
        const float crossing=walk(transfer);
        yaw=Lerp(yaw,side*90.f,crossing);
        weight=std::max(weight*(1-transfer),crossing);
    }
    const float beat=service+(lead?0.f:2.73f);
    const float glance=(1-weight)*(-side*16*inspect+side*10+7*sinf(beat*1.23f));
    const float tilt=pilot.lean*(1-weight)+1.6f*sinf(beat*1.61f);
    const float lookUp=(portrait?0.f:4+6*(1-weight))+2.4f*sinf(beat*1.47f);
    return {feet,yaw,glance,tilt,{travelled/(scale*.01f*crewArt::Gait::stepLength),weight,lookUp}};
}

inline Camera3D closeUp(int side,float halfHeight,float aspect) {
    const float extra=ramp(.48f,.88f,halfHeight);
    const float fov=2*atanf(tanf(16.f*DEG2RAD)*std::max(1.f,16.f/(9*aspect)))*RAD2DEG;
    return {{side*1.26f,.49f,5.50f+.52f*extra},{-side*.33f,.64f+.19f*extra,0},
            {0,1,0},fov,CAMERA_PERSPECTIVE};
}

inline void draw(int hull,float service,float transfer=0,int portraitSide=0) {
    for(int side:{-1,1}) {
        if(portraitSide && portraitSide!=side)continue;
        const auto& pilot=flightCrew::member(berths[hull].on(side));
        const auto p=pose(hull,side,service,transfer,side==portraitSide);
        crewArt::at(p.feet.x,p.feet.y,p.feet.z,0,0,p.yaw);
        rlScalef(scale,scale,scale);
        for(int i=0;i<5;++i) {
            const float r=.64f-i*.077f;
            DrawCylinder({0,.002f+i*.001f,0},r,r,.001f,20,Fade(BLACK,.14f));
        }
        pilot.model(pilot.variant,p.glance,p.lean,p.gait);
        crewArt::pop();
    }
}
} // namespace hangarPreview::pilots
