#pragma once
#include "flightModel.hpp"
#include "shipLayout.hpp"

namespace flight::hull {
// The same transform as DrawFlightShip, including the narrow and mirrored
// phases of a roll. The aim of a shot can vary independently of the hull.
struct Pose {
    const Layout& model;
    Vector2 centre, forward, right;
    float scale, across, along; // Equipment keeps its base size as the hull banks or pitches.
    bool converge;

    Pose(const Layout& model,float size,Vector2 pos,Vector2 dir,const Roll& roll={},bool converge=true)
        : model(model), centre(pos), forward(dir), right{-dir.y,dir.x},
          scale(size), across(size*roll.widthFactor()), along(size*roll.lengthFactor()), converge(converge) {}

    Pose(const Layout& model,Vector2 pos,Vector2 dir,const Roll& roll={})
        : Pose(model,model.combatScale,pos,dir,roll) {}

    Pose(int type,Vector2 pos,Vector2 dir,const Roll& roll={},ShipStyle style=ShipStyle::Modern)
        : Pose(layout(type,style),pos,dir,roll) {}

    Vector2 world(float x,float y) const {
        const float side=(x-model.sprite.width*.5f)*across;
        const float nose=(model.sprite.height*.5f-y)*along;
        return {centre.x+right.x*side+forward.x*nose,centre.y+right.y*side+forward.y*nose};
    }
    int guns() const { return model.guns(); }
    Vector2 muzzle(int i) const { return world(model.mounts[i].x,model.mounts[i].y); }
    Vector2 shot(int i,Vector2 aim) const {
        // Widely spaced barrels converge downrange so both shots cannot
        // straddle a small target for the entire length of a firing pass.
        if (!converge || guns()<2 || (model.mounts[1].x-model.mounts[0].x)*scale<=27.f) return aim;
        const float offset=model.mounts[i].x-model.sprite.width*.5f;
        const float slope=offset*across/250.f;
        const float unit=1.f/std::sqrt(1+slope*slope);
        return {(aim.x+slope*aim.y)*unit,(aim.y-slope*aim.x)*unit};
    }
    float radius() const {
        return .5f*std::max(model.sprite.width*std::abs(across),model.sprite.height*along);
    }
};
}
