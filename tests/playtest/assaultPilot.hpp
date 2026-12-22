#pragma once
#include "campaignFlight.hpp"
#include <algorithm>
#include <cmath>
#include <optional>

namespace playtest {
// Compare the same fully upgraded crews and hulls under different equipment
// choices. Patrols use the same seed and guard count as the matched assault.
inline campaign::Flight fleetTrial(campaign::Faction faction, bool second, unsigned layout,
                                   bool finale, campaign::Loadout equipment = {}) {
    using namespace campaign;
    Operation op{0,9};
    op.finale=finale;
    op.outcasts=second;
    op.difficulty=finale ? mothershipThreat : 5;
    op.defenders=layout%2 ? 4 : 2;
    ShipUpgrades fit{};
    for (int i=0;i<int(System::Count);++i)
        while (fit.improve(faction,System(i))) {}
    std::vector<Escort> escorts;
    for (int i=0;i<3;++i) {
        escorts.push_back({{},i+1,i ? 2 : 1,i,3});
        escorts.back().upgrades=fit;
        escorts.back().loadout=equipment;
        if (!i) escorts.back().role=Role::Wing;
    }
    Flight f;
    f.start(2,73u+layout*2654435761u,fit,faction,0,escorts,op,equipment);
    return f;
}

// Fly on normal controls. The comparison pilot follows exactly the same
// waypoints and throttle rules but ignores the visible pulse warnings.
struct AssaultPilot {
    std::optional<Vector2> escape;

    campaign::Input controls(const campaign::Flight& f, bool dodge = true) {
        const auto& boss = f.mothership;
        const auto pos = f.player.pos;
        auto target = f.waypoint();
        bool evade = false;
        if (!boss.pulse) escape.reset();
        else if (dodge) {
            // Pick the bank towards our objective at the start of this volley.
            // Keep that heading while the warning stays on screen.
            const auto mark = *boss.pulse;
            if (!escape) {
                const auto gap = Vector2Subtract(mark,pos);
                const auto goal = Vector2Subtract(target,pos);
                const float side = gap.x*goal.y-gap.y*goal.x>0 ? 1.f : -1.f;
                const auto course = Vector2Rotate(Vector2Normalize(gap),side*1.34f);
                escape = Vector2Add(pos,Vector2Scale(course,900));
            }
            const auto next = Vector2Add(pos,Vector2Scale(f.player.velocity,boss.timer));
            evade = boss.echo || Vector2Distance(mark,next)<220 || Vector2Distance(mark,pos)<220;
            if (evade) target = *escape;
        }
        const auto axis = Vector2Subtract(target,pos);
        const float error = std::remainder(std::atan2(axis.y,axis.x)*RAD2DEG+90-f.heading,360.f);
        const bool boost = (evade || f.complete()) && std::abs(error)<15 &&
                           Vector2Length(axis)>320 && f.boost>(f.boosting ? .2f : .65f);
        return {std::clamp(error*10,-flight::normalTurnRate,flight::normalTurnRate),boost,!evade && std::abs(error)>55};
    }
};
}
