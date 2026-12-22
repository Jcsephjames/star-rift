#include "arcadeDrones.hpp"
#include "arenaHull.hpp"
#include "repairDrones.hpp"
#include <rlgl.h>
#include <cassert>
#include <cstdio>
#include <vector>

// Capture the actual projected solid geometry without a graphics context.
namespace {
std::vector<Vector3> vertices;
bool drawing=false;
Vector2 beamStart,beamEnd;
float jawSpan(float grip) {
    vertices.clear();
    arcade3d::drawCollectorDrone({},{0,-1},1,grip,false);
    float reach=0;
    for (const auto& v:vertices) if (v.z<-8) reach=std::max(reach,std::abs(v.x));
    return reach;
}
}
void rlBegin(int mode) { assert(mode==RL_TRIANGLES && !drawing); drawing=true; }
void rlEnd() { assert(drawing && vertices.size()%3==0); drawing=false; }
void rlColor4ub(unsigned char,unsigned char,unsigned char,unsigned char a) { assert(a==255); }
void rlVertex3f(float x,float y,float z) {
    assert(drawing && std::isfinite(x) && std::isfinite(y) && std::isfinite(z));
    vertices.push_back({x,y,z});
}
void DrawLineEx(Vector2 a,Vector2 b,float,Color) { beamStart=a; beamEnd=b; }
void DrawCircleV(Vector2,float,Color) {}
void DrawPoly(Vector2,int,float,float,Color) {}
Color Fade(Color c,float) { return c; }

int main() {
    using namespace campaign::drones;
    campaign::ShipSystems gear{};
    const flight::hull::Pose body{0,{3,4},flight::forward(23)};
    forEach(body,gear,1,1,4,[](Unit){assert(false);});
    gear.droneKits=1;
    for (int count=1;count<=6;++count) {
        int units=0;
        auto draw=[&](const auto& pose) {
            std::vector<Unit> idle;
            gear.repairFlash=0;
            forEach(pose,gear,.7f,1,count,[&](Unit drone){idle.push_back(drone);});
            gear.repairFlash=campaign::ShipSystems::repairFlashSeconds*.5f;
            int i=0;
            forEach(pose,gear,.7f,1,count,[&](Unit u) {
                assert(std::abs(idle.at(i++).radius-u.radius-5)<.001f);
                assert(Vector2DotProduct(u.radial,flight::forward(u.angle))<-.999f);
                drawWeld(pose,u,.5f);
                assert(Vector2Equals(beamStart,u.position));
                assert(Vector2Distance(beamEnd,pose.centre)<u.radius-5);
                vertices.clear();
                arcade3d::drawRepairDrone(u,.5f);
                assert(!vertices.empty());
                for (const auto& v:vertices)
                    assert(Vector2Distance({v.x,v.z},u.position)<12);
                ++units;
            });
            assert(i==count);
        };
        draw(body);
        arena::wrappedCopies(body,draw,extent(body,gear));
        assert(units==4*count);
    }
    const float open=jawSpan(0), closed=jawSpan(1);
    assert(closed>8 && open>closed+2);
    const auto grabbed=vertices;
    vertices.clear();
    arcade3d::drawCollectorDrone({},{0,-1},1,1,true);
    assert(grabbed!=vertices);
    vertices.clear();
    arcade3d::drawCollectorDrone({},{1,0},1,0,false,.71f);
    for (const auto& v:vertices) assert(std::hypot(v.x,v.z)<14);
    std::puts("Arcade repair drone orbits, welding, wrapping, salvage jaws and fused model passed");
}
