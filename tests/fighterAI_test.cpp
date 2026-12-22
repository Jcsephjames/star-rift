#include "fighterAI.hpp"
#include <cassert>
#include <cmath>

using namespace rift;

static void delayedTurn(EnemyPlaystyle style, int hz) {
    Pilot pilot;
    pilot.playstyle = style;
    pilot.direction = 90;
    if (style==EnemyPlaystyle::PURSUE) pilot.commitTimer = 3;
    Vector2 position{};
    FighterAI ai{pilot,position,150,1,[](int low,int){ return low; },[](float){ assert(false); }};
    const float dt = 1.f/hz;
    Target target{{900,0},{120,0},24};
    for (int i=0; i<hz; ++i) {
        target.position.x += target.travelVelocity.x*dt;
        ai.update(dt,target);
    }
    // Turn the target 90 degrees. Its new position and velocity must both
    // remain invisible to steering for at least half a second.
    target.travelVelocity = {0,120};
    for (int i=0; i<hz/2; ++i) {
        target.position.y += target.travelVelocity.y*dt;
        ai.update(dt,target);
        assert(std::abs(pilot.direction-90)<.001f);
    }
    for (int i=0; i<2; ++i) {
        target.position.y += target.travelVelocity.y*dt;
        ai.update(dt,target);
    }
    assert(pilot.direction>90);
}

static void raidApproach() {
    Pilot pilot;
    pilot.direction = 90;
    Vector2 position{};
    FighterAI ai{pilot,position,150,1,[](int low,int){ return low; },[](float){ assert(false); }};
    const Vector2 rig{1200,0};
    ai.update(.01f,{{900,0},{},24},rig);
    // A new close target cannot divert a raider from the rig immediately.
    for (int i=0; i<4; ++i) {
        ai.update(.125f,{{0,400},{},24},rig);
        assert(std::abs(pilot.direction-90)<.001f);
    }
    ai.update(.125f,{{0,400},{},24},rig);
    assert(pilot.direction>90);
}

static void sharedFlightArc() {
    Pilot aiPilot;
    aiPilot.direction = 350.f;
    Vector2 aiPosition{};
    constexpr float speed = 200.f, step = .2f, turnRate = 125.f;
    FighterAI ai{aiPilot,aiPosition,speed,1,{},{}};
    ai.move(15.f,step);

    Vector2 playerPosition{};
    float heading = 350.f, reserve = 100.f, stallTime = 0.f;
    bool stalled = false;
    flight::Roll roll{};
    flight::fly(playerPosition,{heading,roll,reserve,stalled,stallTime},
                {speed*.72f,1.f,100.f},{turnRate},step);
    assert(std::abs(aiPilot.direction-heading)<.001f);
    assert(std::hypot(aiPosition.x-playerPosition.x,aiPosition.y-playerPosition.y)<.001f);
}

int main() {
    sharedFlightArc();
    for (int hz : {30,60,90,120,144}) {
        delayedTurn(EnemyPlaystyle::STALKER,hz);
        delayedTurn(EnemyPlaystyle::FIRING_RUN,hz);
        delayedTurn(EnemyPlaystyle::PURSUE,hz);
    }
    raidApproach();

    // Variable timesteps, staggered delays and resetting at a sector crossing.
    ReactionDelay<int> history;
    assert(history.observe(0,1,.625f)==1);
    assert(history.observe(.1f,2,.625f)==1);
    assert(history.observe(.25f,3,.625f)==1);
    assert(history.observe(.25f,4,.625f)==1);
    assert(history.observe(.125f,5,.625f)==2);
    assert(history.age()==.625f);
    history.reset();
    assert(history.observe(0,6)==6 && history.age()==0);
}
