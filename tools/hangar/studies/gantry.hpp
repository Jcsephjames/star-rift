#pragma once
#include "../fleetBay.hpp"

namespace hangarPreview::studies {
namespace foundry {
using fusion::rig::beam;
using fusion::rig::box;
constexpr Color voidSteel{17,23,30,255}, iron{39,47,54,255}, edge{69,78,83,255};
constexpr Color copper{142,76,44,255}, enamel{223,122,36,255}, sun{255,190,90,255};
constexpr Color whiteHot{255,226,166,255}, cable{24,26,29,255};

inline void pool(Vector3 p,float wide,float deep,float power) {
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    crew::glow(p,{wide,0,0},{0,0,-deep},Fade(sun,power));
    rlEnableDepthMask();
    EndBlendMode();
}

// Bulkheads form a deep, chamfered launch tunnel. The centre of the opening
// stays clear of both overhead carriages along the entire approach.
inline void tunnel(float time) {
    DrawCube({0,5.48f,-12.5f},9,2,12,voidSteel);
    DrawCube({0,-.15f,-12.5f},7,.28f,12,iron);
    for(float side:{-1.f,1.f}) {
        DrawCube({side*3.63f,2,-12.5f},.7f,5,12,voidSteel);
        DrawCube({side*2.21f,.015f,-10.63f},.045f,.025f,14.9f,copper);
    }
    for(int i=0;i<5;i++) {
        float z=-6.95f-i*2.64f;
        const float wave=.5f+.5f*std::cos(time*2.f-.96f*i);
        const auto heat=ColorLerp({201,86,31,255},whiteHot,.32f+.34f*wave);
        for(float side:{-1.f,1.f}) {
            const Vector3 path[]={{0,4.53f,z},{side*2.38f,4.53f,z},{side*3.28f,3.57f,z},
                                  {side*3.28f,.97f,z},{side*2.29f,-.03f,z}};
            for(int j=0;j<4;j++) {
                Vector3 a=path[j],b=path[j+1];
                beam(a,b,.35f,.28f,i?iron:edge);
                const Vector3 face{0,0,.193f};
                beam(Vector3Lerp(a,b,.045f)+face,Vector3Lerp(a,b,.955f)+face,.038f,.057f,heat);
            }
            DrawCube({side*2.21f,.046f,z},.086f,.032f,.74f,heat);
            pool({side*2.21f,.069f,z},.87f,1.58f,.20f);
            fleetBay::lamp({side*3.26f,2.22f,z+.24f},sun,.46f,1.96f);
        }
    }
}

inline void axle(Vector3 p,float radius) {
    const Vector3 out{0,0,.28f};
    DrawCylinderEx(p-out,p+out,radius,radius,12,cable);
    DrawCylinderEx(p+out,p+out*1.12f,radius*.78f,radius*.78f,12,edge);
    DrawCylinderEx(p+out*1.12f,p+out*1.19f,radius*.50f,radius*.50f,10,voidSteel);
    DrawCylinderEx(p+out*1.19f,p+out*1.22f,radius*.24f,radius*.24f,8,sun);
}

// A suspended manipulator with fixed link lengths, a sliding hydraulic ram
// and a self-levelling tool. Each shunt operates on its own short rail.
inline void arm(float time,float s) {
    const float t=time*.46f+s*2.f;
    const float x=s*(4.60f+.44f*std::sin(t*.63f));
    const float z=-3.93f;
    const Vector3 root{x,4.06f,z};
    const float a=.78f+.18f*std::sin(t),b=.34f+.21f*std::cos(t*1.39f);
    const Vector3 elbow=root+Vector3{s*1.37f*sinf(a),-1.37f*cosf(a),0};
    const Vector3 wrist=elbow+Vector3{-s*2.01f*cosf(b),-2.01f*sinf(b),0};
    box({x,4.48f,z},1.25f,.33f,.75f,iron);
    box({x,4.33f,z},1.04f,.19f,.69f,enamel);
    beam(root,elbow,.43f,.52f,enamel,.82f);
    beam(elbow,wrist,.42f,.39f,enamel,.83f);
    const Vector3 front{0,0,.224f};
    beam(elbow+front,Vector3Lerp(elbow,wrist,.72f)+front,.055f,.12f,copper);
    const Vector3 upper=Vector3Lerp(root,elbow,.35f)+front;
    const Vector3 lower=Vector3Lerp(elbow,wrist,.72f)+front;
    DrawCylinderEx(upper,lower,.042f,.042f,8,{179,181,168,255});
    DrawCylinderEx(upper,Vector3Lerp(upper,lower,.51f),.093f,.093f,10,iron);
    axle(root,.34f); axle(elbow,.32f); axle(wrist,.235f);
    const Vector3 tool=wrist+Vector3{-.18f*s,-.44f,0};
    beam(wrist,tool,.26f,.22f,edge);
    box(tool,.36f,.20f,.31f,cable);
    box(tool+Vector3{0,-.102f,0},.26f,.036f,.21f,whiteHot);
    fleetBay::lamp(tool+Vector3{0,-.137f,.16f},sun,.5f,.38f);
    for(float jaw:{-1.f,1.f}) {
        auto tip=tool+Vector3{jaw*(.22f+.045f*std::cos(t*2)),-.27f,0};
        beam(tool+Vector3{jaw*.14f,0,0},tip,.11f,.068f,edge);
        beam(tip,tip+Vector3{-.083f*jaw,-.096f,0},.105f,.064f,edge);
    }
    pool({tool.x,.083f,z},1.24f,1.25f,.22f);
}

inline void gallery(float time,float s,float growth,Color accent,Texture wall) {
    const float mid=s*6.33f;
    DrawCube({s*7.70f,3,-7.54f},8.85f,6.35f,1.03f,voidSteel);
    DrawCube({s*8.36f,3,-.36f},.48f,6.4f,13.8f,iron);
    for(int j=0;j<6;++j) {
        float z=-6.2f+j*2.1f;
        DrawCube({s*8.02f,2.38f,z},.33f,5.10f,.38f,voidSteel);
        DrawCube({s*7.84f,2.53f,z},.065f,1.53f,.14f,copper);
    }
    for(int i=0;i<4;++i) {
        const float x=s*(3.76f+1.43f*i);
        DrawCube({x,2.12f,-6.88f},.21f,4.65f,.60f,iron);
        DrawCube({x,2.16f,-6.56f},.05f,3.87f,.055f,edge);
        DrawCube({x,2.04f,-6.5f},.11f,1.66f,.084f,copper);
    }
    for (int i=0;i<3;++i) {
        const float y=3.04f+i*.24f;
        DrawCylinderEx({3.58f*s,y,-6.31f},{8.13f*s,y,-6.31f},.078f,.078f,8,i==1?copper:iron);
    }
    bay::panel(wall,{mid-1.21f,2.88f,-6.11f},{mid-1.21f,1.55f,-6.11f},
               {mid+1.21f,1.55f,-6.11f},{mid+1.21f,2.88f,-6.11f},{210,176,151,255});
    for(float x:{s*4.20f,s*7.58f}) {
        box({x,3.84f,-6.08f},1.07f,.20f,.33f,iron);
        DrawCube({x,3.8f,-5.9f},.84f,.082f,.05f,whiteHot);
        fleetBay::lamp({x,3.78f,-5.8f},sun,1.39f,.76f);
    }
    DrawCube({mid,1.27f,-5.99f},4.78f,.25f,1.59f,iron);
    DrawCube({mid,1.27f,-5.16f},4.78f,.07f,.10f,copper);
    for(int j=0;j<7;j++) DrawCube({s*(4.02f+.70f*j),1.68f,-5.24f},.045f,.63f,.053f,edge);
    DrawCube({mid,1.98f,-5.24f},4.76f,.051f,.053f,enamel);
    DrawCube({mid,1.64f,-5.24f},4.76f,.039f,.041f,edge);
    if(growth>.25f) {
        const float phase=.46f*time+s;
        const float walk=cosf(phase);
        crew::engineer({mid+1.34f*sinf(phase),1.404f,-5.61f},copysignf(PI*.5f,walk),
                       16*sinf(phase),fabsf(walk),s>0?accent:crew::orange,0,{},false);
    }
    if(s<0 || growth>.60f)arm(time,s);
}
} // namespace foundry

inline void gantry(float time,float growth,Color accent,Texture wall,Texture floor) {
    bay::orbit(time);
    bay::floor(time,accent,floor);
    foundry::tunnel(time);
    for(float s:{-1.f,1.f}) {
        foundry::gallery(time,s,growth,accent,wall);
        DrawCube({s*5.76f,4.62f,-3.93f},5.34f,.32f,.57f,foundry::iron);
        DrawCube({s*5.76f,4.66f,-3.625f},5.34f,.075f,.06f,foundry::edge);
        for(int j=0;j<5;++j)
            foundry::pool({s*4.49f,.067f,-2.3f+1.65f*j},.95f,1.41f,.20f);
    }
}
} // namespace hangarPreview::studies
