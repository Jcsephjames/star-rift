#pragma once
#include "fusions/juggernaut.hpp"

namespace riftGear {
using juggernaut::fieldRadius;

inline float meleeExtent(const flight::hull::Pose& body) {
    if (active(Kind::Blades)) return juggernaut::bladeRadius({rack},body)+15.f;
    return active(Kind::Shield) ? fieldRadius(body)+5.f : 0.f;
}

struct BladeOrbit : juggernaut::Orbit {
    explicit BladeOrbit(const flight::hull::Pose& body) : Orbit({rack},body) {}
};

inline void drawMelee(const flight::hull::Pose& body,bool crimson=false) {
    const auto p=body.centre;
    if (active(Kind::Shield)) {
        const float radius=fieldRadius(body);
        const float t=elapsed(Kind::Shield);
        const float pulse=remaining(Kind::Shield)<.5f ? .65f+.3f*std::cos(t*34) : 1.f;
        constexpr Color blue{81,203,255,255};
        DrawRing(p,radius-8,radius+4,0,360,48,Fade(blue,.17f*pulse));
        for (int i=0;i<8;++i) {
            const float angle=i*45.f-30.f*t;
            DrawRing(p,radius-3,radius,angle,angle+41,6,Fade(blue,.9f*pulse));
            DrawRing(p,radius,radius+2,angle+3,angle+18,4,Fade(WHITE,pulse));
        }
    }

    const BladeOrbit orbit(body);
    if (!orbit.count) return;
    // A brief expanding shock ring connects shield contact to blade release.
    if (fused(Fusion::Juggernaut)) {
        const float burst=elapsed(Kind::Blades)/.32f;
        if (burst<1.f) {
            const float r=fieldRadius(body)+(orbit.radius-fieldRadius(body))*burst;
            DrawRing(p,r-3,r+3,0,360,48,Fade({255,218,107,255},1.f-burst));
        }
    }
    const float trail=3.f/orbit.count;
    for (int i=0;i<orbit.count;++i) {
        const auto& blade=orbit.cutters[i];
        const float a=std::atan2(blade.centre.y,blade.centre.x)*RAD2DEG;
        const float r=orbit.radius;
        const Vector2 centre=Vector2Add(p,blade.centre);
        auto point=[&](float along,float out) {
            return Vector2Add(centre,Vector2Add(Vector2Scale(blade.forward,along),
                                                Vector2Scale(blade.right(),-out)));
        };
        const auto bladeColour=crimson ? Color{227,42,75,255} : Color{255,161,57,255};
        constexpr Color ivory{255,252,213,255};
        DrawRing(p,r-4,r+5,a-79*trail,a,12,Fade(bladeColour,.16f));
        DrawRing(p,r+1,r+4,a-54*trail,a,8,Fade(bladeColour,.6f));
        const auto nose=point(23,0), heel=point(-21,-5), edge=point(-7,6);
        DrawLineEx(heel,nose,12,{34,22,31,255});
        DrawTriangle(heel,nose,edge,bladeColour);
        DrawLineEx(heel,edge,4,bladeColour);
        DrawLineEx(edge,nose,4,ivory);
        DrawLineEx(point(-12,-4),point(7,-2),3,{209,88,45,255});
        DrawCircleV(point(-9,-1),2.5f,ivory);
    }
}
}
