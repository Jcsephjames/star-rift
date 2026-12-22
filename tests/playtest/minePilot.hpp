#pragma once
#include "campaignFlight.hpp"
#include <cmath>
#include <iterator>

namespace playtest {
inline campaign::Input mineInput(const campaign::Flight& f) {
    using namespace campaign;
    const auto& player=f.player;
    const auto& gun=f.leadCraft().stats;
    const auto objective=Vector2Subtract(f.waypoint(),player.pos);
    auto aim=objective;
    const bool holding=std::count(std::begin(f.mine.owner),std::end(f.mine.owner),Control::Friendly)>=2;
    float best=gun.range;
    for (const auto& e : f.enemies) {
        const auto toShip=Vector2Subtract(e.pos,player.pos);
        const float dist=Vector2Length(toShip);
        if (dist>best) continue;
        const auto lead=Vector2Add(toShip,Vector2Scale(e.pilot.velocity,dist/gun.shotSpeed));
        if (!holding && dist>255 && Vector2DotProduct(Vector2Normalize(lead),Vector2Normalize(objective))<.7f) continue;
        best=dist;
        aim=lead;
    }
    // Break off when a visible charge is in the approach lane.
    for (const auto& charge:f.hostileBombs.active) {
        const auto away=Vector2Subtract(player.pos,charge.position);
        const float d=Vector2Length(away);
        if (d<205 && Vector2DotProduct(away,Vector2Normalize(aim))<125) {
            aim=away;
            break;
        }
    }
    const float angle=std::remainder(std::atan2(aim.y,aim.x)*RAD2DEG+90-f.heading,360.f);
    const bool boost=best>350 && Vector2Length(aim)>225 && std::abs(angle)<22 && f.boost>(f.boosting ? .15f : .65f);
    // The campaign controller caps a tight turn at 175 degrees per second.
    return {std::clamp(angle*10.f,-175.f,175.f),boost};
}
}
