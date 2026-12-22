#pragma once
#include "fleetBay.hpp"

namespace hangarPreview::fleetBay::stairs {
// Measure the route from the first riser. The same deck-space coordinates
// and clock are used while looking out of the hall and during camera travel.
constexpr float aisle=front+width*.5f, landingX=end+width*.5f;
constexpr float atTop=landingX-start, atRear=atTop+turn+width*.5f-aisle;
constexpr float atGate=atRear+landingX-gateX;

// Round each corner over a short distance, leaving the stair flight straight.
inline float corner(float s,float bend,float radius) {
    const float d=s-bend;
    if(d<=-radius)return 0;
    if(d>=radius)return d;
    return (d+radius)*(d+radius)/(4*radius);
}

inline Vector3 route(float s,float direction) {
    const float approach=corner(-s,start-.95f,.42f);
    const float top=corner(s,atTop,.42f);
    const float rear=corner(s,atRear,.44f);
    const float gate=corner(s,atGate,.38f);
    const float z=aisle+approach+top-rear+gate;
    float x=start+s+approach-top-rear+gate;
    // Walk single file on the stairs and through the sill. Keep right on
    // the two long stretches where the shifts pass one another.
    const float passing=ramp(atTop+.48f,atTop+1.6f,s)-ramp(atRear-1.6f,atRear-.48f,s)
                       +ramp(atGate+.92f,atGate+1.92f,s)-ramp(atGate+3.6f,atGate+5.f,s);
    x+=direction*.225f*passing+ramp(atGate+3.f,atGate+6.4f,s);
    return {x,0,z};
}

// Footfall zero is the centre of the bottom tread. Shorter flat strides
// resume on the landing. The return trip visits these same marks in reverse.
inline float mark(int n) {
    if(n<0)return (n+.5f)*.25f;
    if(n<count)return (n+.5f)*run;
    return count*run+(n-count+.5f)*.25f;
}
inline float floorAt(int n) {
    if(n<0)return .002f;
    if(n<count)return (n+1)*rise+.008f;
    const float s=mark(n);
    if(s<atRear-width*.5f)return level+.008f;
    if(s<atGate+width*.5f)return level+.002f;
    return level+.014f;
}

constexpr int first=-19,last=93,workers=3;
constexpr float flatTime=.32f,stepTime=.46f;
constexpr float journey=(last-first-count)*flatTime+count*stepTime,halfTrip=journey+1.7f;
struct Walker {
    Vector3 root,contact;
    float yaw,stride,weight;
    crew::Footing feet;
};

inline Walker pose(float time,int id) {
    // Stagger the three round trips. A new visit to Open Deck catches a
    // shift change, with the first technician just starting to climb.
    constexpr float cycle=2*halfTrip;
    constexpr float startTime=touchdown+12.35f+first*flatTime-.7f*stepTime;
    const float t=fmodf(time+cycle-startTime+id*cycle/workers,cycle);
    const float direction=t<halfTrip?1.f:-1.f;
    const float leg=t<halfTrip?t:t-halfTrip;
    const float elapsed=direction>0?std::min(leg,journey):std::max(0.f,journey-leg);
    const float climb=elapsed+first*flatTime;
    const float steps=climb<0?climb/flatTime:climb<count*stepTime?climb/stepTime:
                      count+(climb-count*stepTime)/flatTime;
    const int n=int(floorf(steps));
    const float f=steps-n;
    const float s=Lerp((mark(n-1)+mark(n))*.5f,(mark(n)+mark(n+1))*.5f,f);
    const auto heading=Vector3Normalize(route(s+.13f,direction)-route(s-.13f,direction))*direction;
    const float yaw=atan2f(heading.x,heading.z)+PI*ramp(journey,halfTrip,leg);
    const Vector3 forward{sinf(yaw),0,cosf(yaw)},right{forward.z,0,-forward.x};
    const float weight=ramp(0,.40f,elapsed)*(1-ramp(journey-.40f,journey,elapsed));
    const float stairs=ramp(-1,0,steps)*(1-ramp(count,count+1,steps));
    const float dip=cosf(PI*f);
    Vector3 root=route(s,direction);
    root.y=Lerp(floorAt(n-1),floorAt(n),ramp(0,.78f,f))-.032f*dip*dip*weight;

    // One sole stays planted for the whole beat. Lift the free boot before
    // moving it across the nosing, then lower it onto the next tread.
    const int planted=n%2==0?1:0;
    const float side=planted?1.f:-1.f;
    const float swing=ramp(.08f+.10f*stairs,.92f+.03f*stairs,f);
    const float lift=.058f*sinf(PI*f);
    auto foot=[&](int index,float sign) {
        const float d=mark(index);
        const auto facing=Vector3Normalize(route(d+.10f,direction)-route(d-.10f,direction))*direction;
        return route(d,direction)+Vector3{facing.z,0,-facing.x}*(sign*.066f)+crew::up*floorAt(index);
    };
    const Vector3 contact=foot(n,side);
    auto moving=Vector3Lerp(foot(n-1,-side),foot(n+1,-side),swing);
    moving.y=Lerp(floorAt(n-1),floorAt(n),ramp(0,.31f,f))
            +(floorAt(n+1)-floorAt(n))*ramp(.30f,.64f,f)+lift;
    auto local=[&](Vector3 sole,float sign) {
        auto d=sole-root;
        return Vector3Lerp({sign*.066f,0,0},{Vector3DotProduct(d,right),d.y,Vector3DotProduct(d,forward)},weight);
    };
    crew::Footing feet{};
    feet.sole[planted]=local(contact,side);
    feet.sole[1-planted]=local(moving,-side);
    // Look towards the service lock when passing the attendant.
    feet.glance=direction*26*(ramp(atGate+1,atGate+2,s)-ramp(atGate+2.8f,atGate+3.6f,s));
    feet.lookDown=stairs*(direction>0?6.f:16.f);
    return {root,contact,yaw,PI*(steps+direction*.5f),weight,feet};
}

inline void drawTraffic(float time) {
    constexpr Color uniforms[workers]={crew::orange,ice,mint};
    const Matrix view=rlGetMatrixModelview(),projection=rlGetMatrixProjection();
    for(int i=0;i<workers;++i) {
        const Walker w=pose(time,i);
        // Most of the walk is behind the deck camera. Skip the detailed rig
        // only when its entire silhouette is outside the current view.
        const auto p=Vector3Transform(w.root+crew::up*.43f,view);
        if(p.z>.6f || (fabsf(p.x)-.6f)*projection.m0>-p.z ||
                      (fabsf(p.y)-.6f)*projection.m5>-p.z)continue;
        DrawCylinder(w.contact+crew::up*.003f,.073f,.073f,.002f,12,Fade(BLACK,.35f));
        crew::engineer(w.root,w.yaw,w.stride,w.weight,uniforms[i],0,{},false,&w.feet);
    }
}
} // namespace hangarPreview::fleetBay::stairs
