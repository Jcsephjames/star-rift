#pragma once
#include "hangarCrew.hpp"
#include "stations.hpp"
#include "globals.hpp"
#include "unlocks.hpp"
#include <array>

namespace hangarPreview::fleetBay {
constexpr Color gunmetal{33,51,63,255}, pewter{87,108,121,255}, plate{55,75,88,255};
constexpr Color amber{240,154,56,255}, ice{135,219,243,255};

// The stairs rise outboard, then turn back along the starboard side of the pad.
// The landing and the hall share a floor height. Keep the ship's sightline open.
namespace stairs {
constexpr int count=5;
constexpr float level=.76f, start=1.85f, run=.30f, rise=level/count;
constexpr float front=3.12f, width=1.f, end=start+count*run, outer=end+width;
constexpr float railHeight=.68f, hallOffset=4.f, turn=hallOffset+6.70f-width;
constexpr float gateX=.88f,gateWidth=.78f;
constexpr Vector3 labelAnchor{end-.16f,level+.40f,front+.32f};
constexpr BoundingBox landing{{end,level-.23f,front},{outer,level,turn}};

inline BoundingBox tread(int i) {
    const float x=start+i*run;
    return {{x,0,front},{x+run,(i+1)*rise,front+width}};
}

inline void draw(float time,float focus) {
    using fusion::rig::beam;
    const Color light=ColorLerp(ice,mint,focus);
    const float z=front+width*.5f;
    for(int i=0;i<count;++i) {
        const auto step=tread(i);
        const float x=step.min.x+run*.5f,y=step.max.y;
        // Only the tread plate owns the top face. A full-height riser would
        // fight it for depth as the deck camera moves.
        constexpr float thickness=.054f, lip=.008f;
        const float body=y-thickness;
        DrawCube({x,body*.5f,z},run,body,width,bay::shadow);
        DrawCube({x-lip*.5f,y-thickness*.5f,z},run+lip,thickness,width+.04f,plate);
        for(float d:{-.035f,.075f})
            DrawCube({x+d,y+.004f,z},.036f,.008f,width-.12f,gunmetal);
        const float chase=.5f+.5f*cosf(time*4-i*1.1f);
        DrawCube({step.min.x-.012f,y-.024f,z},.016f,.026f,width-.14f,
                 ColorLerp(pewter,light,.42f+.36f*chase+.22f*focus));
        for(float side:{-1.f,1.f})
            DrawCube({x-.12f,y+.004f,z+side*(width*.5f-.065f)},.065f,.009f,.095f,amber);
        DrawCube({x,y*.5f,front+width+.003f},run-.034f,y-.11f,.012f,gunmetal);
    }
    // A return landing leads behind the deck camera to the centre of the arch.
    DrawCubeV((landing.min+landing.max)*.5f,landing.max-landing.min,gunmetal);
    DrawCube({(outer-width*.5f)*.5f,level-.115f,turn+width*.5f},outer+width*.5f,.23f,width,gunmetal);
    for(int i=0;i<6;++i) {
        const float dz=(turn-front)/6;
        DrawCube({end+width*.5f,level,front+(i+.5f)*dz},width-.05f,.014f,dz-.025f,plate);
        DrawCube({outer-.09f,level+.01f,front+(i+.5f)*dz},.026f,.012f,dz-.18f,light);
        if(i%2==0)DrawCube({end+width*.5f,.27f,front+(i+.5f)*dz},width-.10f,.54f,.13f,gunmetal);
    }
    for(float rail:{front,front+width}) {
        Vector3 low{start,railHeight,rail},high{end,level+railHeight,rail};
        for(Vector3 p:{low,high}) {
            DrawCube(p-Vector3{0,railHeight*.5f,0},.065f,railHeight,.065f,gunmetal);
            DrawCube(p-Vector3{0,.095f,0},.075f,.095f,.075f,amber);
        }
        beam(low,high,.065f,.065f,pewter);
        beam(low+Vector3{0,.034f,0},high+Vector3{0,.034f,0},.035f,.012f,light);
    }
    // Leave the inside corner open for the turn onto the walkway.
    const float y=level+railHeight;
    beam({end,y,front},{outer,y,front},.065f,.065f,pewter);
    beam({outer,y,front},{outer,y,turn},.065f,.065f,pewter);
    for(int i=0;i<=4;++i)
        DrawCube({outer,y-railHeight*.5f,Lerp(front,turn,i*.25f)},.066f,railHeight,.066f,gunmetal);
}
} // namespace stairs

inline void lamp(Vector3 p, Color tint,float width,float height) {
    // Feathered light spill faces down the aisle. Leave depth writes off so
    // the translucent edges don't mask crew, sparks or the ship silhouette.
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    crew::glow(p,{width,0,0},{0,height,0},Fade(tint,.25f));
    crew::glow(p,{width*1.2f,0,0},{0,height*.18f,0},Fade(tint,.34f));
    EndBlendMode();
    rlEnableDepthMask();
}

inline void flightLine(float time,float departure=-1) {
    // The centre lane stays clear for the active ship.
    DrawCube({0,.014f,-5.42f},2.94f,.016f,5.02f,bay::shadow);
    for(int i=0;i<6;i++) {
        const float z=-3.36f-i*.79f;
        DrawCube({0,.036f,z},2.64f,.02f,.75f,gunmetal);
        for(float side:{-1.f,1.f}) {
            rlPushMatrix();
            rlTranslatef(side*.2f,.05f,z);
            rlRotatef(-side*32,0,1,0);
            const float chase=departure<0?0.f:ramp(.05f,.5f,departure)*
                              (.68f+.32f*cosf(departure*14-1.4f*i));
            DrawCube({},.50f,.01f,.07f,ColorLerp(pewter,ice,chase));
            rlPopMatrix();
            const float phase=.5f+.5f*sinf(6*time-.91f*i);
            const Color tint=ColorLerp(plate,ice,phase);
            DrawCube({side*1.385f,.041f,z},.053f,.015f,.46f,tint);
        }
    }
    for(float side:{-1.f,1.f}) {
        // Inset floor lights with a faint reflected pool on the worn deck.
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        for(int n=0;n<4;n++)
            crew::glow({side*4.48f,.073f,-2.3f+n*1.65f},{.55f,0,0},{0,0,-.73f},Fade(ice,.28f));
        crew::glow({side*2.35f,.052f,2.16f},{.88f,0,0},{0,0,-1.4f},Fade(mint,.11f));
        EndBlendMode();
        rlEnableDepthMask();
        for(int i=0;i<3;i++) {
            const float x=side*(1.38f+i*1.72f);
            DrawCube({x,4.36f,-7.05f},1.32f,.4f,.25f,gunmetal);
            for(int j=0;j<6;j++) DrawCube({x-.48f+.19f*j,4.36f,-6.916f},.14f,.29f,.04f,ink);
            lamp({x,4.08f,-6.69f},ice,.98f,.29f);
        }
        for(int i=0;i<2;i++) {
            const float x=side*(.21f+i*.23f);
            DrawCube({x,4.32f,-6.93f},.12f,.066f,.06f,amber);
        }
    }
}

// A distant departure starts after the active ship has cleared the lane.
inline void traffic(const Model* models,float time) {
    if(time<7.f) return;
    const float t=fmodf(time-7.f,15.f);
    const float progress=ramp(0,1.15f,t);
    const float climb=std::max(0.f,t-1.08f);
    const float d=climb*climb*5.8f;
    if (d>34) return;
    const float side=int((time-7)/15)%2 ? 1.f : -1.f;
    const int id=side>0?5:9;
    Model fighter=models[id];
    const float yaw=side*(.12f+.155f*progress);
    const Matrix orientation=MatrixMultiply(MatrixRotateZ(side*.4f*progress),
        MatrixMultiply(MatrixRotateX(.19f*progress),MatrixRotateY(-yaw)));
    const Vector3 pos={side*(.12f+.255f*d),-.58f+progress*1.25f+.19f*d,-5.09f-d};
    fighter.transform=MatrixMultiply(fighter.transform,orientation);
    DrawModel(fighter,pos,.28f,{188,213,233,255});
    for (int engine : {-1,1}) {
        auto nozzle=fusion::mountsFor(id).engineFor(engine);
        const Vector3 base=pos+Vector3Transform(crew::pos(nozzle),fighter.transform)*.28f;
        const auto plume=Vector3Transform({0,0,.22f+std::min(2.6f,climb*3.3f)},orientation);
        DrawCylinderEx(base,base+plume,.076f,.003f,8,{54,157,226,255});
        DrawCylinderEx(base,base+plume*.62f,.08f,.008f,8,{180,248,255,255});
    }
}

// A motorised tow cart and technician share a maintenance lane behind the pad.
inline void towCart(float x,float z,Color accent,float time) {
    rlPushMatrix();
    rlTranslatef(x,.022f,z);
    DrawCylinder({},.66f,.66f,.005f,15,Fade(BLACK,.40f));
    DrawCube({0,.18f,0},1.31f,.25f,.58f,gunmetal);
    DrawCube({0,.30f,0},1.36f,.10f,.62f,amber);
    for(float side:{-1.f,1.f}) {
        for(float z:{-.27f,.27f}) {
            DrawCylinderEx({side*.43f,.12f,z-.08f},{side*.43f,.12f,z+.08f},.12f,.12f,10,ink);
            DrawCylinderEx({side*.43f,.12f,z-.09f},{side*.43f,.12f,z+.09f},.061f,.061f,10,pewter);
        }
        DrawCube({side*.61f,.18f,.297f},.10f,.044f,.025f,accent);
        DrawCube({side*.28f,.516f,.02f},.47f,.32f,.45f,plate);
        DrawCube({side*.28f,.634f,.02f},.48f,.046f,.46f,pewter);
        DrawCube({side*.28f,.526f,.26f},.18f,.039f,.01f,frost);
    }
    DrawCylinder({.60f,.35f,-.22f},.022f,.022f,.44f,6,pewter);
    DrawCylinder({.60f,.79f,-.22f},.05f,.05f,.067f,8,sinf(time*7)>.2f?gold:amber);
    rlPopMatrix();
}

inline void crewShift(float time,float growth,Color accent,float departure=-1) {
    if(growth>.08f) {
        const auto walk=[](float t,float side,Color suit) {
            const float speed=cosf(t);
            const Vector3 pos{side*(4.06f+.66f*sinf(t)),.041f,-3.87f};
            crew::engineer(pos,side*copysignf(PI/2,speed),sinf(t)*8.5f,fabsf(speed),suit,0,{},false);
        };
        walk(time*.73f,-1,ice);
        if(growth>.53f)walk(time*.68f+1.8f,1,crew::orange);
    }
    if(growth>.33f) {
        const float start=5.02f*cosf((time-std::max(0.f,departure))*.22f);
        const float safe=copysignf(std::max(3.4f,fabsf(start)),start);
        towCart(Lerp(start,safe,ramp(0,1.35f,departure)),-5.07f,accent,time);
    }
    if(growth>.75f) {
        for(float s:{-1.f,1.f}){
            const float x=6.03f*s;
            DrawCube({x,.37f,-5.93f},.64f,.74f,.52f,gunmetal);
            DrawCube({x,.72f,-5.93f},.71f,.081f,.59f,pewter);
            DrawCube({x,.92f,-6.12f},.53f,.31f,.085f,ink);
            DrawCube({x,.93f,-6.069f},.44f,.213f,.016f,ColorLerp(plate,accent,.62f));
            crew::engineer({x-.31f*s,.025f,-5.5f},2.46f*s+.10f*sinf(time),0,0,
                           s>0?ice:amber,0,{},false);
        }
    }
}
} // namespace hangarPreview::fleetBay
