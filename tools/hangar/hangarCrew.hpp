#pragma once
#include "fusion/rig.hpp"
#include "crewArt.hpp"
#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace hangarPreview {
namespace crew {
using fusion::rig::beam;
using fusion::rig::box;
using fusion::rig::ease;
using fusion::rig::pos;
constexpr Color boot{23,34,42,255}, slate{55,77,88,255}, steel{125,153,162,255};
constexpr Color bone{240,226,191,255}, orange{255,126,39,255}, amber{255,198,61,255};
constexpr Color glass{15,43,54,255}, arc{105,229,255,255};
constexpr Vector3 up{0,1,0};

// Particle paths are derived from the preview clock. Seeking the landing
// sequence or changing ship never spends a random number from the next run.
inline float cycle(float t) { return t-std::floor(t); }

// A small additive halo around the torch, clipped by the hull. Its broad
// reflection falls on the landing pad directly below the weld.
inline void glow(Vector3 point,Vector3 right,Vector3 top,Color color) {
    rlBegin(RL_TRIANGLES);
    for (int i=0;i<24;i++) {
        rlColor4ub(color.r,color.g,color.b,color.a);
        rlVertex3f(point.x,point.y,point.z);
        rlColor4ub(color.r,color.g,color.b,0);
        for (int j=i;j<=i+1;j++) {
            const float a=2*PI*j/24;
            const auto edge=point+right*cosf(a)+top*sinf(a);
            rlVertex3f(edge.x,edge.y,edge.z);
        }
    }
    rlEnd();
}

inline void weld(Vector3 point, float t, Camera3D camera) {
    const float flash=.7f+.3f*std::sin(t*91);
    DrawSphereEx(point,.055f*flash,4,7,WHITE);
    DrawSphereEx(point,.115f*flash,4,7,Fade(arc,.36f));
    const Vector3 eye=Vector3Normalize(camera.position-point);
    const Vector3 right=Vector3Normalize(Vector3CrossProduct(up,eye));
    const Vector3 vertical=Vector3CrossProduct(eye,right);
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    glow(point+eye*.12f,right*.34f,vertical*.34f,Fade(arc,.48f*flash));
    glow(point+eye*.14f,right*.47f,vertical*.036f,Fade(WHITE,.71f*flash));
    glow({point.x,.131f,point.z},{.68f,0,0},{0,0,-.68f},Fade(arc,.24f*flash));
    EndBlendMode();
    rlEnableDepthMask();
    for (int i=0;i<15;++i) {
        float a=i*2.4f;
        float life=cycle(t*2.3f+i*.38f);
        const Vector3 fling{.34f*std::cos(a),.34f+.5f*cycle(i*.52f),.34f*std::sin(a)};
        const Vector3 spark=point+fling*life-up*(1.25f*life*life);
        if (spark.y<.125f) continue;
        Vector3 tail=(fling-up*(2.5f*life))*.07f;
        DrawCylinderEx(spark,spark-tail,.012f,.003f,4,life<.17f?WHITE:life<.6f?amber:orange);
    }
}

inline void damage(Vector3 point, float time, float heat) {
    if (heat<=0) return;
    // A few hot seams under the smoke, cooling as each plate is repaired.
    const float flicker=.86f+.14f*std::sin(29*time);
    for (int i=-1;i<=1;++i) {
        Vector3 crack=point+Vector3{.06f*i,.012f,.035f*std::sin(2.f*i)};
        DrawCylinderEx(crack,crack+Vector3{.04f,.024f,.03f}*heat,
                       .023f*heat*flicker,.009f*heat,4,i==0?amber:orange);
    }
    for (int i=0;i<10;++i) {
        float u=cycle(time*.67f+i*.1f);
        Vector3 wind{-.34f*u+.08f*std::sin(2*time+7*u),1.34f*u,.13f*std::cos(9*u)};
        const float size=heat*(.074f+.195f*u);
        DrawSphereEx(point+wind,size,4,7,Fade(slate,.58f*(1-u)*heat));
        const Vector3 ember=point+wind*.66f+Vector3{.10f*std::sin(12.f*i),.04f,.11f*std::cos(float(i))};
        DrawSphereEx(ember,.021f*(1-u)*heat,3,5,orange);
    }
}

// Put the top of a sleeve or trouser leg at a joint, with local -Y aimed at
// the next joint. The same transform carries its cuffs and reflective bands.
inline float limb(Vector3 start,Vector3 end) {
    const auto d=end-start;
    const float xy=std::sqrt(d.x*d.x+d.y*d.y);
    crewArt::at(start.x,start.y,start.z,atan2f(d.x,-d.y)*RAD2DEG,atan2f(-d.z,xy)*RAD2DEG);
    return Vector3Length(d);
}

// Walking crew can plant each boot independently, including on different
// treads. Sole positions are relative to the body in its local frame.
struct Footing {
    Vector3 sole[2];
    float glance,lookDown;
};

// The same helmet, harness and pack as the portrait model. Only the limbs
// need a separate pose on the deck, where the hands follow a moving tool.
inline void engineer(Vector3 feet, float yaw, float stride, float walk, Color suit,
                     float reach, Vector3 work, bool welding,const Footing* footing=nullptr) {
    namespace art=crewArt;
    using art::at;
    using art::block;
    using art::pop;
    const float unit=footing?.0041f:.00356f;
    const float swing=walk*sinf(stride), step=walk*cosf(stride);
    const float bob=footing?0.f:-4.5f*std::abs(swing);
    auto clothes=art::suits[art::Engineer];
    if(!ColorIsEqual(suit,orange)) {
        clothes.shell=ColorLerp(suit,art::ink,.14f);
        clothes.shade=ColorLerp(suit,art::ink,.67f);
        clothes.mark=suit;
    }
    if(welding)clothes.mark=WHITE;

    if(!footing)DrawCylinder(feet+up*.005f,.16f,.16f,.002f,12,Fade(BLACK,.35f));
    at(feet.x,feet.y,feet.z,0,0,yaw*RAD2DEG);
    rlScalef(unit,unit,unit);
    at(0,bob,0);
    art::body(art::Engineer,clothes,false);
    const auto target=work-feet;
    const float lift=reach*Clamp(atan2f(target.y-170*unit,std::hypot(target.x,target.z))*RAD2DEG,-9,15);
    at(0,148,0,0,footing?footing->lookDown:-lift,footing?footing->glance:0);
    art::helmet();
    art::headset(welding?WHITE:art::aqua);
    if(welding)block(0,28,31.5f,32,3,1,WHITE);
    pop();
    pop();

    Vector3 grip{};
    for(float side:{-1.f,1.f}) {
        // Keep the sole level while lifting the trailing foot off the deck.
        const float rise=16*std::max(0.f,side*step);
        const Vector3 hip{side*16,77+bob,0};
        Vector3 ankle{side*16,13+rise,31*side*swing};
        Vector3 knee{ankle.x,40+(rise+bob)*.5f,ankle.z*.5f+rise+3};
        if(footing) {
            ankle=footing->sole[side>0]/unit+up*13;
            // Bend towards the toe while keeping both halves of the leg equal.
            const Vector3 d=ankle-hip;
            const float bend=sqrtf(std::max(0.f,32*32-Vector3LengthSqr(d)*.25f));
            knee=(hip+ankle)*.5f+Vector3Normalize({0,d.z,-d.y})*bend;
        }
        float length=limb(hip,knee);
        block(0,-length*.5f,0,25,length+5,28,art::boot,4,.89f);
        pop();
        length=limb(knee,ankle);
        block(0,-length*.5f,0,21,length+7,23,art::ink,4);
        block(0,0,11,17,16,7,clothes.shell,3,.8f);
        block(0,6,12,16,3,7,art::ivory,1);
        pop();
        at(ankle.x,ankle.y,ankle.z,0,0,footing?0:side*8);
        block(0,-2,4,25,18,37,art::boot,5);
        block(0,-10,5,26,6,38,art::ink,4);
        block(0,-1,17,23,5,13,art::steel,3);
        pop();

        const Vector3 shoulder{side*36,130+bob,0};
        const Vector3 elbow{side*(42-9*reach),99+bob+reach*12,32*reach-14*side*swing};
        const Vector3 rest{side*41,65+bob,8-28*side*swing};
        Vector3 hand=Vector3Lerp(rest,{side*10,127+bob,58},reach);
        hand.z+=48*reach*(1-reach); // Swing the glove clear of the harness.
        length=limb(shoulder,elbow);
        block(0,-length*.5f,0,18,length+3,26,clothes.shell,4,.9f);
        block(0,0,0,22,16,34,clothes.shell,5);
        block(0,5,0,23,6,35,art::ivory,4);
        block(0,-2,0,23,4,35,clothes.mark,4);
        pop();
        length=limb(elbow,hand);
        block(0,0,0,17,14,21,art::ink,4);
        block(0,-length*.46f,0,18,length*.75f,24,clothes.shell,4,.88f);
        block(0,-length*.68f,0,18,5,23,art::ivory,3);
        block(0,-length,0,16,18,18,art::boot,4);
        pop();
        if(side>0)grip=hand;
    }
    pop();
    if(reach<=0)return;
    const Vector3 direction{sinf(yaw),0,cosf(yaw)};
    const Vector3 right{direction.z,0,-direction.x};
    const Vector3 handle=feet+(right*(grip.x-10)+up*grip.y+direction*grip.z)*unit;
    const auto aim=Vector3Normalize(work-handle);
    const Vector3 tip=handle+Vector3Lerp(direction,aim,reach)*.31f;
    beam(handle,Vector3Lerp(handle,tip,.6f),.074f,.066f,boot);
    beam(Vector3Lerp(handle,tip,.58f),tip,.04f,.039f,steel,.58f);
    if(welding)DrawCylinderEx(tip,work,.013f,.005f,5,arc);
}

inline void drone(Vector3 position, Vector3 target, float time, Color accent, bool firing, Camera3D camera) {
    rlPushMatrix();
    rlTranslatef(position.x,position.y,position.z);
    rlRotatef(18*std::sin(1.8f*time),0,1,0);
    rlRotatef(6*std::sin(3*time),0,0,1);
    box({},.29f,.16f,.239f,slate);
    box({0,.077f,0},.26f,.074f,.21f,bone);
    box({0,.118f,0},.068f,.016f,.18f,orange);
    box({0,0,.126f},.207f,.102f,.038f,glass);
    box({.041f*std::sin(4*time),.01f,.15f},.098f,.035f,.01f,firing ? WHITE : accent);
    for (int side : {-1,1}) {
        float x=side*.183f;
        DrawCylinder({x,-.062f,0},.079f,.066f,.131f,8,boot);
        DrawCylinder({x,.042f,0},.063f,.085f,.041f,8,orange);
        float h=.09f+.02f*std::sin(31*time+side);
        DrawCylinder({x,-.063f-h,0},.048f,.004f,h,7,arc);
    }
    rlPopMatrix();
    Vector3 pivot=position-up*.085f;
    const auto joint=pivot+Vector3{.085f,-.095f,0};
    const auto nozzle=joint+Vector3Normalize(target-joint)*.16f;
    beam(pivot,joint,.046f,.047f,steel);
    beam(joint,nozzle,.053f,.05f,boot,.6f);
    if (firing) {
        DrawCylinderEx(nozzle,target,.012f,.006f,5,arc);
        weld(target,time,camera);
    }
}
} // namespace crew

inline void drawCrew(float time, float serviceTime, Vector3 shipCentre, Vector3 halfSize,
                     Color accent, bool victory, int shipId, Matrix placement, Camera3D camera,
                     float release=0,float departure=-1) {
    const auto& mounts=fusion::mountsFor(shipId);
    // Use the same sockets as the fusion viewer, even on asymmetric hulls.
    auto world=[&](fusion::Point p) { return Vector3Transform(crew::pos(p),placement); };
    // Victorious ships get a clean fly-in and a visual inspection by the crew.
    if (!victory) {
        const float heat=(1-release)*(1-crew::ease(1.f,12.f,serviceTime));
        crew::damage(world(mounts.wing),time,heat);
        crew::damage(world(mounts.deck),time+1.1f,heat*.75f);
    }

    for (int side : {-1,1}) {
        const float elapsed=serviceTime-(side>0 ? .65f : 0.f);
        const Vector3 plate=world(mounts.wingFor(-side));
        const Vector3 seam=side<0 ? plate : world(mounts.nose);
        // The two front corners of the apron leave room for wide and
        // asymmetric wings. Approach from in front of the records terminal.
        const Vector3 station{side*1.94f,0,1.65f};
        const float progress=crew::ease(0,2.65f,elapsed)*(1-release*.42f);
        // The starboard engineer walks between the console and the hall stairs.
        Vector3 feet=Vector3Lerp({side*4.03f,0,side>0?2.29f:2.94f},station,progress);
        const float radius=std::hypot(feet.x,feet.z);
        feet.y=.11f*(1-crew::ease(2.57f,2.82f,radius));
        const Vector3 facing=Vector3Lerp(Vector3{-.86f*side,0,-.53f},seam-station,progress);
        const float reach=crew::ease(2.38f,2.99f,elapsed)*(1-release);
        const bool welding=!victory && reach>=1 && crew::cycle((elapsed-3)*.39f)<.67f;
        const float gait=std::sin(progress*PI);
        const Vector3 arcPoint=seam+Vector3{.04f*std::sin(5*time),.018f,0};
        crew::engineer(feet,std::atan2(facing.x,facing.z),progress*9*PI,gait,
                       side<0 ? crew::orange : accent,reach,arcPoint,welding);
        if (welding) crew::weld(arcPoint,elapsed,camera);

        // Approach from beyond the pad, then alternate between two service
        // points. Stay above the tallest part of the hull during transit.
        const float phase=crew::cycle((elapsed-1)*.112f);
        const float cross=crew::ease(.31f,.52f,phase)-crew::ease(.81f,1.f,phase);
        const Vector3 socket=world(side<0 ? mounts.deck : mounts.portWing);
        const Vector3 target=Vector3Lerp(socket,seam,cross);
        const float transit=std::sin(cross*PI);
        const float approach=crew::ease(-.28f,1.84f,elapsed)*(1-release);
        const float hover=shipCentre.y+halfSize.y+.45f+.10f*std::sin(3*elapsed)+.33f*transit;
        const Vector3 approachPoint{side*3.45f,1.58f+.18f*std::sin(time*3+side),-.68f};
        const Vector3 overHull{target.x+side*(.36f+.19f*std::sin(1.7f*elapsed)),hover,
                               target.z+.21f*std::cos(elapsed*1.9f)};
        const bool firing=!victory && approach>=1 && transit<.01f && crew::cycle(elapsed*.77f)<.52f;
        crew::drone(Vector3Lerp(approachPoint,overHull,approach),target,time+side,accent,firing,camera);
    }

    // A technician makes rounds past the rear of the pad, clear of the apron.
    const float patrol=(time-std::max(0.f,departure))*.32f;
    const float start=1.65f+1.15f*std::sin(patrol);
    const float clear=crew::ease(0,1.35f,departure);
    const float angle=Lerp(start,start<PI/2?.43f:PI-.43f,clear);
    const float speed=departure<0?std::cos(patrol):std::copysign(1.f-clear,start-PI/2);
    const Vector3 route{3.17f*std::cos(angle),.01f,-3.17f*std::sin(angle)};
    crew::engineer(route,angle+PI+(speed<0 ? PI : 0.f),angle*31,std::abs(speed),
                   crew::orange,0,{},false);
}
} // namespace hangarPreview
