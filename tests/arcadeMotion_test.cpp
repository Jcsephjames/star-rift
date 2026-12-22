#include "arcadeMotion.hpp"
#include "arenaHull.hpp"
#include <cassert>
#include <cstdio>

ShipStyle shipStyle = ShipStyle::Modern;

namespace {
void near(float actual,float expected) {
    assert(std::abs(actual-expected)<.001f);
}

void checkFit(const flight::hull::Layout& layout) {
    // Asymmetric GLB and sprite padding must not shift the roll axis or guns.
    const BoundingBox box{{-3.45f,-.035f,-2.625f},{3.45f,1.675f,2.52f}};
    const auto& art=layout.sprite;
    const arcade3d::Fit fit(box,art);
    for (float heading : {0.f,39.f,90.f,180.f,268.f,359.f}) {
        const flight::hull::Pose pose{layout,{1915,4},flight::forward(heading)};
        auto check=[&](const auto& copy) {
            const Matrix m=fit.placement(copy,0,0);
            auto point=[&](Vector3 local,Vector2 target) {
                const auto p=Vector3Transform(local,m);
                near(p.x,target.x); near(p.z,target.y);
            };
            point(fit.pivot,copy.centre);
            const auto r=fit.face;
            point(box.min,copy.world(r.x,r.y));
            point(box.max,copy.world(r.x+r.width,r.y+r.height));
            for (int i=0;i<copy.guns();++i) {
                auto v=layout.mounts[i];
                const Vector3 local{box.min.x+(v.x-r.x)/fit.units.x,1,box.min.z+(v.y-r.y)/fit.units.z};
                point(local,copy.muzzle(i));
            }
        };
        check(pose);
        int copies=0;
        arena::wrappedCopies(pose,[&](const auto& copy){check(copy); ++copies;},pose.radius()*1.65f);
        assert(copies==3);
    }
}

void checkRoll(int side,int hz) {
    using flight::Roll;
    Roll roll;
    arcade3d::Attitude a;
    assert(roll.begin(side,0,200,false));
    float last=0;
    for (int i=0; i<hz/2; ++i) {
        const float dt=1.f/hz;
        roll.tick(dt);
        a.update(dt,0,.55f,false,roll,0);
        const float angle=a.rollAngle(roll);
        if (roll.remaining>0) {
            assert(side*(angle-last)<0);
            // Edge-on sprites clamp to 12% width. The actual GLB has thickness.
            if (std::abs(roll.widthFactor())>.12f) near(std::cos(angle),roll.widthFactor());
            last=angle;
        } else near(angle,0);
    }
    assert(side*last<-5.8f);
    assert(!roll.remaining && a.rollSide==0);
}

void checkReverse(float entry,float exit) {
    using flight::Roll;
    const auto& layout=flight::hull::modern[0];
    const arcade3d::Fit fit({{-3,-.1f,-2.6f},{3,1.5f,2.5f}},layout.sprite);
    arcade3d::Attitude a;
    a.bank=.14f;
    a.pitch=-.11f; // The ordinary trim must resume without a snap.
    Roll start;
    assert(start.beginDodge(flight::forward(exit),entry,180,200,false) && start.reversing());

    std::array<Vector3,3> previous{};
    for (int ms=0;ms<=500;++ms) {
        const float elapsed=ms/1000.f;
        auto roll=start;
        float heading=entry;
        if (ms) {
            roll.pullUp(heading,elapsed);
            roll.tick(elapsed);
        }
        const flight::hull::Pose body{layout,{1918,3},flight::forward(heading),roll};
        const auto m=fit.placement(body,a,roll);
        const auto axes=[](Matrix v) {
            return std::array<Vector3,3>{
                Vector3Normalize({v.m0,v.m1,v.m2}),Vector3Normalize({v.m4,v.m5,v.m6}),
                Vector3Normalize({-v.m8,-v.m9,-v.m10})};
        };
        const auto frame=axes(m);
        if (ms==0 || ms==500) assert(frame==axes(fit.placement(body,a.bank,a.pitch)));
        if (ms) for (int i=0;i<3;++i) assert(Vector3Distance(frame[i],previous[i])<.035f);
        previous=frame;
        const auto nose=frame[2];
        if (elapsed==Roll::apex) {
            near(nose.y,1);
            near(nose.x,0);
            near(nose.z,0);
            arena::wrappedCopies(body,[&](const auto& copy) {
                const auto wrapped=fit.placement(copy,a,roll);
                const auto pivot=Vector3Transform(fit.pivot,wrapped);
                near(pivot.x,copy.centre.x);
                near(pivot.z,copy.centre.y);
                assert(axes(wrapped)==frame);
            });
        } else {
            const auto course=flight::forward(elapsed<Roll::apex ? entry : exit);
            assert(nose.x*course.x+nose.z*course.y>0);
        }
    }
}
}

int main() {
#ifdef STAR_RIFT_VITA
    assert(!ArcadeModelsEnabled());
    arcadeModels=true;
#else
    assert(ArcadeModelsEnabled());
#endif
    assert(ArcadeModelsEnabled());
    for (auto style:{ShipStyle::Retro,ShipStyle::Steampunk,ShipStyle::Classic}) {
        shipStyle=style;
        assert(!ArcadeModelsEnabled());
    }
    for (const auto& layout:flight::hull::modern) checkFit(layout);
    checkFit(flight::hull::openFurnace);
    for (int hz:{30,60,120}) for (int side:{-1,1}) checkRoll(side,hz);
    for (float entry:{0.f,115.f,180.f,359.f})
        for (float turn:{-180.f,-135.f,145.f,179.f})
            checkReverse(entry,flight::turn(entry,turn));
    arcade3d::Attitude a;
    a.update(.2f,flight::tightTurnRate,1,true);
    assert(a.bank<-.35f && a.pitch<0 && a.thrust>.9f && a.recoil==1);
    const auto moving=a;
    a.update(0,-300,.15f,false);
    near(a.bank,moving.bank); near(a.pitch,moving.pitch); near(a.recoil,1);
    a.update(.4f,-flight::normalTurnRate,.15f,false);
    assert(a.bank>0 && a.pitch>0 && a.thrust<.2f && a.recoil==0);
    flight::Roll pull;
    assert(pull.beginDodge({0,1},0,180,200,false));
    pull.tick(flight::Roll::apex);
    a.update(.1f,0,.55f,false,pull,0);
    near(pull.lengthFactor(),.18f); // Physics retains the original minimum length.
    assert(a.rollSide==0);
    flight::Roll slide;
    assert(slide.begin(1,0,200,false,true));
    a.update(.1f,0,.55f,false,slide,0);
    assert(a.rollSide==0);
    puts("Arcade model alignment, rolls, reversals, banking, thrust, recoil and wrap copies passed");
}
