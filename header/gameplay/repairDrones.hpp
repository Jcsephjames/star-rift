#pragma once
#include "equipment.hpp"
#include "shipCollision.hpp"
#include <cmath>

namespace campaign::drones {
// Stay just beyond the shield, even as the ship rolls underneath the swarm.
inline float orbit(const flight::hull::Pose& body) {
    const auto& art=body.model.sprite;
    return .5f*body.scale*std::hypot(art.width,art.height)+14.f;
}

inline float extent(const flight::hull::Pose& body,const ShipSystems& gear) {
    return gear.droneKits ? orbit(body)+14.f : 0.f;
}

// Local model coordinates face up. Two brass jets flank the ivory repair unit.
inline void drawUnit(Vector2 pos,float angle,float scale,float thrust) {
    constexpr Color casing{13,27,34,255}, mint{103,255,195,255};
    auto part=[&](float x,float y,float w,float h,Color tint) {
        DrawRectanglePro({pos.x,pos.y,w*scale,h*scale},{(.5f*w-x)*scale,(.5f*h-y)*scale},angle,tint);
    };
    part(0,0,9,12,casing);
    part(0,0,15,8,casing);
    for (int sign : {-1,1}) {
        const float x=5.5f*sign;
        part(x,5,3,3+thrust,{57,211,203,135});
        part(x,4,1.5f,2+thrust,mint);
        part(x,0,2.5f,6,{185,108,45,255});
        part(x,-1,2.5f,3,{255,207,116,255});
    }
    part(0,1,7,8,{118,150,159,255});
    part(0,0,7,7,{255,249,215,255});
    part(0,-5,4,1.5f,mint);
    constexpr Color cross{14,161,105,255};
    part(0,0,5,1.7f,cross);
    part(0,0,1.7f,5,cross);
}

struct Unit {
    Vector2 position, radial;
    float radius, angle, thrust;
};

// The sprite and model views share the same approach to the hull during a pulse.
template<class Emit>
inline void forEach(const flight::hull::Pose& body,const ShipSystems& gear,float time,float shrink,
                    int count,Emit emit) {
    if (!gear.droneKits || count<=0) return;
    const float phase=time*(2*PI/ShipSystems::repairSeconds);
    const float flash=gear.repairFlash/ShipSystems::repairFlashSeconds;
    const float radius=orbit(body);
    // Campaign kits share four drones. Arcade adds visible units as the card improves.
    for (int i=0;i<count;++i) {
        const float a=phase+PI/4+i*(2*PI/count);
        const float r=radius+2*std::sin(a+2*phase)-5*std::sin(PI*flash);
        const Vector2 dir{std::cos(a),std::sin(a)};
        const Vector2 drone=Vector2Add(body.centre,Vector2Scale(dir,r*shrink));
        emit(Unit{drone,dir,r,a*RAD2DEG-90,1+std::sin(phase*19+i)});
    }
}

inline void drawWeld(const flight::hull::Pose& body,const Unit& unit,float flash,float shrink=1) {
    // Aim for the first painted edge, including on narrow or rolling ships.
    auto point=[&](float d) { return Vector2Add(body.centre,Vector2Scale(unit.radial,d)); };
    const auto hit=flight::hull::strike(body,{point(unit.radius),unit.radial,0,0},
                                         Vector2Scale(unit.radial,-unit.radius));
    const Vector2 weld=point(unit.radius*(1-hit.value_or(1.f))*shrink);
    constexpr Color beam{87,255,176,255};
    DrawLineEx(unit.position,weld,5*shrink,Fade(beam,.35f*flash));
    DrawLineEx(unit.position,weld,2*shrink,Fade(beam,flash));
    DrawCircleV(weld,4*shrink,Fade(beam,.7f*flash));
    DrawPoly(weld,4,3*shrink,0,Fade(WHITE,flash));
}

inline void draw(const flight::hull::Pose& body,const ShipSystems& gear,float time,float shrink=1,
                 int count=ShipSystems::dronesPerShip) {
    const float flash=gear.repairFlash/ShipSystems::repairFlashSeconds;
    forEach(body,gear,time,shrink,count,[&](const Unit& unit) {
        if (flash>0) drawWeld(body,unit,flash,shrink);
        drawUnit(unit.position,unit.angle,shrink,unit.thrust);
    });
}
}
