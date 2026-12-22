#pragma once
#include "shipHull.hpp"
#include "fusionMounts.hpp"
#include <array>
#include <raymath.h>

namespace arcade3d {
// The Rook has two outlets per pod. The workshop mounts describe the inner pair.
inline int outletCount(int id) { return id==12 ? 4 : fusion::mountsFor(id).singleEngine() ? 1 : 2; }
inline Vector3 outlet(int id,int index) {
    const int side=index%2 ? -1 : 1;
    const auto p=fusion::mountsFor(id).engineFor(side);
    return {index>=2 ? side*2.29f : p.x,p.y,p.z+.22f};
}

void drawJet(Vector2 start,Vector2 tip,float radius,Color tint,float opacity);

// Fixed-rate world-space samples. The live endpoint follows each update even
// between samples, so the ribbons stay attached at arbitrary frame rates.
struct EngineTrail {
    static constexpr float period=1.f/60.f;
    struct Frame {
        std::array<Vector2,4> bell{};
        float power=0;
        bool detached=false;
    };
    struct Curl {
        Vector2 origin{},axis{};
        float radius=0,age=2,spin=1;
        bool alive() const { return age<.96f; }
    } curl;
    std::array<Frame,26> history{};
    Frame tip;
    Vector2 centre{},rear{};
    float fraction=0;
    int count=0,head=0,bells=0;
    bool reversing=false;

    const Frame& past(int index) const {
        return history[(head+int(history.size())-1-index)%history.size()];
    }
    void update(float dt,int id,const flight::hull::Pose& body,Matrix placement,
                float power,const flight::Roll& roll,bool flip,bool wraps);
    float extent() const;
    // style -1 is the short stock wake, 0 is the workshop's Clean burn.
    void draw(Vector2 copy,Color tint,int style,float opacity,float time,bool pilot) const;
};
}
