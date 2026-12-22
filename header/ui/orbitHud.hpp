#pragma once
#include "orbitRadar.hpp"
#include <raylib.h>
#include <algorithm>
#include <cmath>

namespace campaign {
struct Flight;
class Bridge;

namespace orbit {
constexpr Vector2 hub{1314,121};
constexpr float radius = 77, plotRadius = radius-7;
constexpr float readoutWidth=228;
constexpr int squadronTop=18, rowPitch=48, squadronRight=132;

// World axes stay fixed as the ship turns. Leave room for a marker on the rim.
struct Contact {
    Vector2 point;
    bool inRange;
};
inline Contact project(Vector2 delta, float clearance=0) {
    const float distance=std::hypot(delta.x,delta.y);
    if (distance==0) return {hub,true};
    const float r=std::clamp(distance*plotRadius/range,clearance,plotRadius);
    return {{hub.x+delta.x*r/distance,hub.y+delta.y*r/distance},distance<=range};
}

// Fighters broadcast a live position. Keep their bearing even beyond the
// sweep range, and leave enough room for the player's heading at close range.
inline Contact fighterContact(Vector2 player, Vector2 fighter) {
    return project({fighter.x-player.x,fighter.y-player.y},16);
}

// The camera stops at the perimeter. Keep the upper-right corner flyable by
// shrinking the instrument towards the corner as the ship approaches it.
inline float scaleAt(Vector2 ship) {
    const float approach=std::clamp((ship.x-1100)/100,0.f,1.f);
    const float fit=std::clamp((ship.y-42)/260,.6f,1.f);
    return 1-approach*(1-fit);
}

struct Indicator {
    Vector2 point{};
    bool visible=false;
};
inline Indicator edgeMarker(Vector2 target,float ordersTop=810,float squadronBottom=0) {
    constexpr float scopeLeft=hub.x-readoutWidth/2;
    if (target.x>75 && target.x<1365 && target.y>100 && target.y<710 &&
        !(target.x>scopeLeft && target.y<267) && !(target.x<220 && target.y>ordersTop-26) &&
        !(target.x<squadronRight+15 && target.y<squadronBottom+15)) return {};

    // Leave space for the widest callsign and distance on either side of the arrow.
    const float x=target.x-720, y=target.y-405;
    float t=1/std::max(std::abs(x)/560,std::abs(y)/274);
    if (x>0 && y<0) t=std::min(t,std::max((scopeLeft-80-720)/x,-122/y));
    if (x<0 && y<0) t=std::min(t,std::max((squadronRight+80-720)/x,(squadronBottom+12-405)/y));
    // Keep both the arrow and its distance clear as the orders slide up.
    if (x<0 && y>0) t=std::min(t,std::max(-430/x,(ordersTop-451)/y));
    return {{720+t*x,405+t*y},true};
}

void draw(const Flight& f,const Bridge& bridge,Vector2 playerOnScreen,float ordersTop=810);
}
}
