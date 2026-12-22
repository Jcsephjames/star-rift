#pragma once

#include "../../tools/cosmox/designs.hpp"
#include "fusionMounts.hpp"
#include "arcadeTrail.hpp"
#include <raymath.h>
#include <cmath>

namespace arcade3d {
// Limited render targets retain the stock artwork on untouched regions.
inline Color fallbackTint(int id,const cosmox::Paint& look,Color tint) {
    if (look.reward==0) return ColorTint(tint,GOLD);
    if (look.preset<=0 && ColorIsEqual(look.colors[0],cosmox::factoryPaint(id).colors[0])) return tint;
    return ColorTint(tint,look.colors[0]);
}

// Small-screen projections of the workshop effects. All points are measured
// from the live, banked engine bell. No world-space copies survive a wrap,
// pause or respawn, and drawing adds no calls to the simulation's RNG.
struct FlightWake {
    Vector2 origin, rear, across;
    float power, scale, time, opacity;

    static float fract(float x) { return x-std::floor(x); }
    Vector2 at(float offset,float lateral=0) const {
        return origin + (rear*offset+across*lateral)*scale;
    }
    void line(Vector2 a,Vector2 b,float width,Color c,float alpha) const {
        DrawLineEx(a,b,std::max(.75f,width*scale),Fade(c,alpha*opacity));
    }

    void plume(const cosmox::Paint& look,bool feathered=false) const {
        const auto colour=look.colors[4], hot=ColorLerp(colour,WHITE,.76f);
        const bool afterburner=look.exhaust==1, twin=look.exhaust==3;
        const bool ghost=look.reward==3;
        const float length=(.64f+power*1.34f+.065f*std::sin(time*37))*
                           (afterburner?1.78f:twin?1.20f:1.f)*(ghost?1.45f:1.f);
        const float r=(.21f+.11f*power)*(afterburner?1.45f:twin?.64f:1.f);
        for (int i=0;i<(twin?2:1);++i) {
            const float spread=twin?(i?-.14f:.14f):0;
            const auto start=at(0,spread);
            if (feathered) {
                drawJet(start,at(length,spread*3.5f),scale*r,colour,opacity);
                continue;
            }
            const auto cone=[&](float extent,float radius,Color c,float opacity) {
                const auto side=across*(scale*r*radius);
                const auto tip=at(extent*length,spread*(1+2.5f*extent));
                DrawTriangle(start-side,tip,start+side,Fade(c,this->opacity*opacity));
            };
            cone(1.24f,1.45f,colour,.24f);
            cone(1.f,1,colour,.94f);
            cone(.71f,.52f,hot,.94f);
        }
        if (look.exhaust==2) {
            // Give the rings some apparent depth even when viewed edge-on.
            for (int i=0;i<4;++i) {
                const float f=fract(time*1.44f+i*.25f);
                const auto middle=at(length*(.35f+1.4f*f));
                const auto ring=[&](float a) {
                    return middle+(across*std::cos(a)+rear*(.38f*std::sin(a)))*(scale*(.21f+f*.37f));
                };
                auto prev=ring(0);
                for (int j=1;j<=12;++j) {
                    const auto p=ring(2*PI*j/12);
                    line(prev,p,.12f,j<7?colour:hot,1-f*f);
                    prev=p;
                }
            }
        }
        if (ghost) for (int s:{-1,1}) {
            auto prev=origin;
            for (int i=1;i<=12;++i) {
                const float f=i/12.f;
                const auto p=at(length*1.6f*f,s*.32f*std::sin(8*f-5*time));
                line(prev,p,.15f,hot,.85f*(1-f));
                prev=p;
            }
        }
    }

    void trail(const cosmox::Paint& look) const {
        if (!look.trail) return;
        const auto c=look.trailColor, hot=ColorLerp(c,WHITE,.56f);
        const float length=3.6f+4.25f*power;
        const auto flow=[&](float f,float x) {
            return at(.38f+length*f,x+.36f*f*std::sin(f*7-time*3));
        };
        if (look.trail==1 || look.trail==4) {
            const bool vortex=look.trail==4;
            const int strands=vortex?4:2;
            for (int n=0;n<strands;++n) {
                auto prev=origin;
                for (int i=1;i<=26;++i) {
                    const float f=i/26.f;
                    const float a=2*PI*n/strands+f*(vortex?20:7)-time*(vortex?7:4);
                    const auto p=flow(f,(vortex?.11f+.50f*f:.06f+.27f*f)*std::cos(a));
                    const float alpha=(1-f*f)*(.67f+.25f*std::sin(a));
                    line(prev,p,.28f,c,.28f*alpha);
                    line(prev,p,.115f,c,alpha);
                    prev=p;
                }
            }
            if (!vortex) return;
        }
        const bool stars=look.trail==3;
        for (int i=0;i<26;++i) {
            const float speed=.72f+.51f*fract(i*.618034f);
            const float age=fract(i*.381966f+time*speed);
            const auto p=flow(age,(fract(i*.75488f)*2-1)*(.11f+age*(stars?.95f:.65f)));
            const float alpha=std::min(1.f,age*8)*(1-age*age);
            if (look.trail==2) {
                line(p,p+rear*(.34f*scale),.17f,i%3?c:hot,alpha);
            } else {
                const float radius=(.07f+.10f*fract(i*.318f))*scale;
                DrawCircleV(p,radius,Fade(c,opacity*alpha));
                if (stars && i%4==0) {
                    const float extent=radius*(1.6f+.72f*std::sin(i+time*10));
                    for (auto axis:{Vector2{extent,0},Vector2{0,extent*1.6f}})
                        line(p-axis,p+axis,.095f,hot,alpha);
                }
            }
        }
    }
};

inline void drawFlightWake(int id, Matrix placement, const cosmox::Paint& look,
                           float thrust,float opacity,float time,bool preview) {
    const auto z=Vector2{placement.m8,placement.m10};
    const auto rear=Vector2Normalize(z);
    const float scale=Vector2Length(z);
    if (scale<.01f) return;
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i=0;i<outletCount(id);++i) {
        const auto point=Vector3Transform(outlet(id,i),placement);
        FlightWake wake{{point.x,point.z},rear,{rear.y,-rear.x},thrust,scale,time+i*.37f,opacity};
        if (preview) wake.trail(look);
        wake.plume(look,true);
    }
    EndBlendMode();
}
} // namespace arcade3d
