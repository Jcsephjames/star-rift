#include "vexDrones.hpp"
#include "enemies.hpp"
#include "scrap.hpp"
#include "shipCollision.hpp"
#include <cmath>

namespace campaign::vex {
namespace {
constexpr Color iron{28,18,32,255}, brass{226,135,47,255}, gold{255,213,93,255};
constexpr Color enamel{153,32,49,255}, red{255,90,97,255};

void drawClaw(const Drone& drone,Vector2 p,float phase) {
    const float angle=std::atan2(drone.direction.x,-drone.direction.y)*RAD2DEG;
    auto part=[&](float x,float y,float w,float h,Color color) {
        DrawRectanglePro({p.x,p.y,w,h},{w*.5f-x,h*.5f-y},angle,color);
    };
    const float flicker=std::sin(phase*32);
    // The jaws close around a real scrap icon. Keep the lens exposed below it.
    if (drone.cargo) {
        const auto load=Vector2Add(p,Vector2Scale(drone.direction,10.f));
        DrawPoly(load,6,8,angle,Color{255,160,33,95});
        DrawScrapIcon(load,6.5f,angle,1.f,drone.cargo);
    }
    part(0,3,22,10,iron);
    part(0,3,14,16,iron);
    part(0,3,12,14,drone.flash>0 ? WHITE : enamel);
    for (int side : {-1,1}) {
        const float x=side*(drone.cargo ? 8.f : 10.f);
        part(side*7,10,4,5+2*flicker,{255,77,26,175});
        part(side*7,9,2,4+flicker,gold);
        part(x,-4,6,16,iron);
        part(x,-4,4,13,brass);
        part(x-side*2,-11,7,3,gold);
        part(side*9,3,6,9,enamel);
        part(side*9,1,5,3,red);
    }
    // A single jeweller's loupe echoes the captain's portrait.
    DrawPoly(p,8,7,angle,iron);
    DrawPoly(p,8,5.5f,angle,brass);
    DrawPoly(p,8,4,angle,{255,103,14,255});
    DrawPoly(p,8,2.8f+.4f*flicker,angle,{255,246,173,255});
    DrawTriangle({p.x-5,p.y-25},{p.x,p.y-19},{p.x+5,p.y-25},red);
}

void drawWeld(Vector2 from,Vector2 to,float phase) {
    DrawLineEx(from,to,7,{255,114,16,100});
    DrawLineEx(from,to,2.5f,gold);
    DrawPoly(to,4,5+std::sin(phase*40),45,WHITE);
    for (int i=0;i<5;++i) {
        const float t=std::fmod(phase*5+.2f*i,1.f);
        const float angle=2.4f*i+phase*3;
        const Vector2 spark{std::cos(angle),std::sin(angle)};
        const auto tip=Vector2Add(to,Vector2Scale(spark,6+12*t));
        DrawLineEx(tip,Vector2Add(tip,Vector2Scale(spark,4)),2,Fade(gold,1-t));
    }
}
}

void draw(flight::View view) {
    const auto& fleet=status();
    if (!fleet.deployed) return;
    const auto* captain=GetRiftEncounterStatus().boss;
    if (!captain) return;
    for (int i=0;i<droneCount;++i) {
        const auto& drone=fleet.drones[i];
        if (drone.hp<=0) continue;
        const float phase=fleet.elapsed+i*.53f;
        Vector2 weld{};
        if (drone.weld>0) {
            // End the beam at the first visible hull pixel, even across a seam.
            auto body=captain->pose();
            const auto gap=ContactOffset(drone.position,body.centre);
            body.centre=Vector2Add(drone.position,gap);
            const auto hit=flight::hull::strike(body,{drone.position,drone.direction,0,0},gap);
            weld=Vector2Scale(gap,hit.value_or(1.f));
        }
        const float margin=26+Vector2Length(weld);
        for (int y=-int(yWrapping);y<=int(yWrapping);++y) for (int x=-1;x<=1;++x) {
            const Vector2 p{drone.position.x+x*gameWidth,drone.position.y+y*gameHeight};
            if (!view.visible(p,margin)) continue;
            if (drone.weld>0) drawWeld(p,Vector2Add(p,weld),phase);
            drawClaw(drone,p,phase);
        }
    }
}
}
