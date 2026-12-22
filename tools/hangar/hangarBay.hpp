#pragma once

#include "fusionMounts.hpp"
#include "hangarCrew.hpp"
#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace hangarPreview {
namespace bay {
constexpr Color shadow{14, 23, 32, 255}, steel{41, 58, 70, 255}, edge{73, 91, 102, 255};
constexpr Color amber{255, 168, 76, 255}, lamp{173, 227, 237, 255};

// Quads run anticlockwise from the upper left as seen from inside the hangar.
inline void panel(Texture2D texture, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color tint, bool flipY=false) {
    if (!texture.id) return;
    const float top=flipY?1.f:0.f, bottom=1-top;
    rlSetTexture(texture.id);
    rlBegin(RL_QUADS);
    rlColor4ub(tint.r, tint.g, tint.b, tint.a);
    rlTexCoord2f(0,top); rlVertex3f(a.x,a.y,a.z);
    rlTexCoord2f(0,bottom); rlVertex3f(b.x,b.y,b.z);
    rlTexCoord2f(1,bottom); rlVertex3f(c.x,c.y,c.z);
    rlTexCoord2f(1,top); rlVertex3f(d.x,d.y,d.z);
    rlEnd();
    rlSetTexture(0);
}

inline void vertex(float x, float y, float z, Color color) {
    rlColor4ub(color.r,color.g,color.b,color.a);
    rlVertex3f(x,y,z);
}

// A distant curved limb gives the departure lane a horizon even when the camera
// orbits the landing pad. The stars have a local seed so browsing cannot alter a run.
inline void orbit(float time) {
    constexpr float sky = -49;
    constexpr Color night{5, 10, 26, 255}, haze{24, 48, 76, 255};
    rlBegin(RL_QUADS);
    vertex(-75,18,sky,night);
    vertex(-75,-18,sky,haze);
    vertex(75,-18,sky,haze);
    vertex(75,18,sky,night);
    std::uint32_t seed = 73817;
    auto random = [&seed]() {
        seed = seed*1664525u + 1013904223u;
        return (seed>>8)/16777216.f;
    };
    for (int i=0; i<440; ++i) {
        const float x = random()*90-45, y = random()*26-14;
        const float radius = .024f+.048f*random();
        const auto color = ColorLerp(edge, lamp, .42f+.33f*sinf(time*1.7f+x*7.1f));
        vertex(x-radius,y+radius,sky+1,color);
        vertex(x-radius,y-radius,sky+1,color);
        vertex(x+radius,y-radius,sky+1,color);
        vertex(x+radius,y+radius,sky+1,color);
    }
    struct Band { float height; Color color; };
    constexpr Band bands[] = {{2.4f,{47,126,175,0}}, {.36f,{69,166,211,190}},
                              {0,{177,230,239,255}}, {-.18f,{96,180,208,255}},
                              {-2.0f,{30,77,114,255}}, {-8,{14,37,66,255}}, {-24,night}};
    auto horizon = [](float x) { return .8f - .009f*(x+8)*(x+8); };
    for (int x=-50; x<50; ++x) {
        const float left = horizon(x), right = horizon(x+1);
        for (std::size_t i=1; i<std::size(bands); ++i) {
            const auto top=bands[i-1], bottom=bands[i];
            vertex(x,left+top.height,sky+2,top.color);
            vertex(x,left+bottom.height,sky+2,bottom.color);
            vertex(x+1,right+bottom.height,sky+2,bottom.color);
            vertex(x+1,right+top.height,sky+2,top.color);
        }
    }
    rlEnd();
}

inline void airlock(float time, Color accent, Texture2D wall, float light=0,
                    Texture2D best={},Texture2D music={},float progress=-1) {
    // Recess the blast door frame behind the two taxiways. The inside of each
    // rib carries a light strip, with heavier service structures at the edges.
    const Color frame=ColorLerp(steel,accent,.32f*light);
    const Color strip=ColorLerp(lamp,accent,light);
    DrawCube({0,6,-7.84f},34,3.8f,.5f,shadow);
    DrawCube({0,4.12f,-7.3f},14,.25f,.75f,frame);
    DrawCube({0,3.97f,-7.03f},13.6f,.06f,.19f,ColorLerp(edge,accent,.85f*light));
    for (int i=-4; i<=4; ++i) {
        DrawCube({i*1.38f,4.1f,-6.87f},1.18f,.21f,.18f,shadow);
        DrawCube({i*1.38f,4.08f,-6.77f},.97f,.054f,.06f,strip);
    }
    for (float side : {-1.f,1.f}) {
        const float x=side*6.5f;
        DrawCube({side*11.5f,3,-7.8f},10,6,.5f,steel);
        const float cx=side*7.65f;
        // Both inset monitors use render textures with inverted vertical UVs.
        const auto screen=side>0 ? best : music;
        panel(screen.id?screen:wall,{cx-1.14f,2.65f,-7.53f},{cx-1.14f,1.31f,-7.53f},
              {cx+1.14f,1.31f,-7.53f},{cx+1.14f,2.65f,-7.53f},WHITE,screen.id!=0);
        if (side<0 && screen.id && progress>=0) {
            // Move only the playhead and fill. The lettering stays cached.
            const float start=cx-.94f,filled=1.35f*progress;
            DrawCube({start+.675f,1.565f,-7.52f},1.35f,.036f,.003f,{49,100,107,255});
            if(filled>0) DrawCube({start+filled*.5f,1.565f,-7.51f},filled,.036f,.003f,accent);
            DrawCube({start+filled,1.565f,-7.50f},.060f,.082f,.003f,amber);
        }
        for (float y : {.33f,.55f,1.27f,2.69f})
            DrawCube({cx,y,-7.46f},2.18f,.08f,.13f,edge);
        for (float y : {3.12f,3.53f,3.94f}) {
            DrawCube({cx,y,-7.39f},2.06f,.35f,.18f,shadow);
            DrawCube({cx,y+.08f,-7.26f},1.95f,.055f,.08f,edge);
        }
        DrawCube({x,2,-7.23f},.55f,4,.86f,shadow);
        DrawCube({x,2,-6.78f},.35f,4,.09f,ColorLerp(edge,accent,.46f*light));
        DrawCube({x-side*.27f,2,-6.76f},.05f,3.88f,.09f,ColorLerp(accent,WHITE,.65f*light));
        rlPushMatrix();
        rlTranslatef(x-side*.80f,3.40f,-7.16f);
        rlRotatef(side*45,0,0,1);
        DrawCube({},.42f,2.06f,.56f,frame);
        DrawCube({-side*.2f,0,.29f},.046f,1.32f,.07f,strip);
        rlPopMatrix();
        for (int i=0; i<5; ++i) {
            DrawCube({x,.45f+i*.57f,-6.68f},.42f,.19f,.14f,steel);
            DrawCube({x,.44f+i*.57f,-6.60f},.22f,.05f,.04f,
                     sinf(time*4-i)>.15f ? amber : shadow);
        }
        // The maintenance galleries continue around both sides of the camera.
        DrawCube({side*8.5f,2.88f,-1.8f},2.8f,.22f,10,shadow);
        for (float y : {3.15f,3.44f}) DrawCube({side*7.14f,y,-1.8f},.04f,.04f,10,edge);
        for (int i=0; i<6; ++i) {
            const float z=-6.4f+i*1.8f;
            DrawCube({side*7.14f,3.17f,z},.055f,.55f,.055f,steel);
            DrawCube({side*7.15f,2.81f,z},.15f,.06f,1.3f,lamp);
            DrawCube({side*8.8f,2.7f,z},.32f,5.4f,.44f,steel);
            DrawCube({side*8.59f,1.38f,z},.12f,2.76f,.14f,edge);
        }
        DrawCube({side*9.2f,2.8f,-1.5f},.4f,5.6f,12,shadow);
        for (float y : {1.55f,1.86f,2.17f})
            DrawCylinderEx({side*8.89f,y,-6.9f},{side*8.89f,y,2.8f},.082f,.082f,8,
                           y>2 ? Color{143,94,57,255} : edge);
    }
    if(light>0) {
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        for(int i=-4;i<=4;i++)
            crew::glow({i*1.38f,4.04f,-6.67f},{1.15f,0,0},{0,.55f,0},Fade(accent,.39f*light));
        for(float side:{-1.f,1.f}) {
            crew::glow({side*6.23f,2,-6.62f},{.48f,0,0},{0,2.8f,0},Fade(accent,.44f*light));
            crew::glow({side*6.12f,.045f,-6.65f},{1.4f,0,0},{0,0,-1.7f},Fade(accent,.32f*light));
        }
        EndBlendMode();
        rlEnableDepthMask();
    }
}

inline void floor(float time, Color accent, Texture2D floorTile) {
    DrawCube({0,-.2f,0},22,.38f,16,steel);
    for (int i=-3; i<=3; ++i) {
        for (int j=-2; j<=1; ++j) {
            const float x=i*4.f-2, z=j*4.f;
            panel(floorTile,{x,0,z},{x,0,z+4},{x+4,0,z+4},{x+4,0,z},{171,195,221,255});
        }
    }
    for (float side : {-1.f,1.f}) {
        const float x=side*3.73f;
        DrawCube({x,.009f,-5.45f},3.12f,.016f,4.8f,shadow);
        for (int i=0; i<4; ++i) {
            const float z=-3.5f-i*1.18f;
            DrawCube({x,.019f,z},2.65f,.004f,1.13f,{24,36,47,255});
            for (float dir : {-1.f,1.f}) {
                rlPushMatrix();
                rlTranslatef(x+dir*.24f,.024f,z);
                rlRotatef(-dir*32,0,1,0);
                DrawCube({},.59f,.008f,.085f,edge);
                rlPopMatrix();
            }
        }
        for (float stripe : {-1.f,1.f}) {
            const float rail=x+stripe*1.42f;
            DrawCube({rail,.024f,-5.45f},.095f,.016f,4.8f,edge);
            for (int i=0; i<9; ++i) {
                const float pulse = std::max(0.f, sinf(6*time-.82f*i));
                DrawCube({rail,.04f,-3.3f-i*.52f},.065f,.025f,.23f,ColorLerp(steel,accent,pulse));
            }
        }
        // The forward work line stays outside the return pad and crew route.
        DrawCube({side*3.17f,.012f,.52f},.042f,.018f,6.9f,edge);
        for (int i=0; i<12; ++i) {
            DrawCube({side*3.32f,.012f,-2.83f+i*.62f},.052f,.018f,.32f,{166,123,68,255});
        }
        for (int i=0; i<4; ++i) {
            const float z=-2.3f+i*1.65f;
            DrawCube({side*4.48f,.027f,z},.26f,.052f,.85f,shadow);
            DrawCube({side*4.48f,.059f,z},.093f,.018f,.64f,lamp);
        }
    }
}

// GLBs use -Z for the nose. Rotate the path from a sideways taxi to a
// climbing departure, and transform the exhaust with the same orientation.
inline void departure(Model fighter, const fusion::Mounts& mounts, float side, float clock) {
    if (!fighter.meshCount || clock>6.6f) return;
    const float approach=std::clamp(clock/3.f,0.f,1.f);
    const float climb=std::max(0.f,clock-3.4f);
    const float distance=climb*climb*3.9f;
    const float turn=std::clamp((clock-1.45f)/1.75f,0.f,1.f);
    const float yaw=side*(PI/2-1.23f*turn*turn*(3-2*turn));
    const float x=side*(3.73f+4.5f*(1-approach)*(1-approach)-.35f*distance);
    const float y=.22f+.12f*turn+.22f*distance+.066f*sinf(clock*2.4f);
    const float z=-4.45f-.85f*turn-distance;
    const float pitch=.22f*std::clamp((clock-2.95f)/.85f,0.f,1.f);
    const float roll=side*(.21f*sinf(turn*PI)-.35f*std::min(1.f,climb));
    const Matrix orient=MatrixMultiply(MatrixRotateZ(roll),MatrixMultiply(MatrixRotateX(pitch),MatrixRotateY(yaw)));
    const Vector3 location{x,y,z};
    const float scale=.32f;
    fighter.transform=MatrixMultiply(fighter.transform,orient);
    DrawModel(fighter,location,scale,{182,206,220,255});
    const float flare=.25f+std::clamp((clock-2.85f)*1.8f,0.f,1.f)*(.65f+std::min(2.f,climb*2));
    const auto aft=Vector3Transform({0,0,flare},orient);
    for (int engine : {-1,1}) {
        const auto nozzle=mounts.engineFor(engine);
        const auto offset=Vector3Transform({nozzle.x,nozzle.y,nozzle.z},fighter.transform);
        const auto origin=Vector3Add(location,Vector3Scale(offset,scale));
        DrawCylinderEx(origin,Vector3Add(origin,aft),.07f,.005f,8,{64,174,233,255});
        DrawCylinderEx(origin,Vector3Add(origin,Vector3Scale(aft,.68f)),.08f,.007f,8,{183,244,255,255});
        if (mounts.singleEngine()) break;
    }
}
} // namespace bay

inline void drawBay(float time, Color accent, Model kestrel, Model dispatch, Texture2D wall, Texture2D floorTile) {
    bay::orbit(time);
    bay::floor(time,accent,floorTile);
    bay::airlock(time,accent,wall);
    bay::departure(kestrel,fusion::mountsFor(0),-1,std::fmod(time,10.f));
    bay::departure(dispatch,fusion::mountsFor(5),1,std::fmod(time+5,10.f));
}
} // namespace hangarPreview
