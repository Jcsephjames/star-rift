#include "fusions/juggernaut.hpp"
#include "fusions/salvageBay.hpp"
#include "fusions/solarEngine.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace riftGear;
using flight::hull::Pose;

void checkJuggernaut() {
    Rack a{}, b{};
    Owner first{a}, second{b};
    assert(first.mount(Fusion::Juggernaut,1,2) && second.mount(Fusion::Juggernaut));
    a.mods.extraBlades=1;
    a.mods.orbit=18;
    a.mods.bladePercent=20;
    a.mods.seconds[int(Kind::Blades)]=1;
    assert(!juggernaut::impact(first,true));
    assert(first.start(Fusion::Juggernaut) && second.start(Fusion::Juggernaut));
    assert(!juggernaut::impact(first,false) && !first.active(Kind::Blades));
    assert(juggernaut::impact(first,true) && !second.active(Kind::Blades));
    const auto span=duration(Kind::Blades,2,a.mods);
    assert(first.remaining(Kind::Blades)==span);
    const Pose hull{0,{50,50},{0,-1}};
    first.advance(.5f);
    const juggernaut::Orbit orbit(first,hull);
    assert(orbit.count==6 && orbit.damage==bladeDamage(2,a.mods));
    assert(orbit.radius==juggernaut::fieldRadius(hull)+45.f);
    assert(!juggernaut::impact(first,false) && first.remaining(Kind::Blades)==span-.5f);
    assert(juggernaut::impact(first,true) && first.remaining(Kind::Blades)==span);
    const juggernaut::Orbit refreshed(first,hull);
    assert(Vector2Distance(orbit.cutters[0].centre,refreshed.cutters[0].centre)<.001f);

    // Use an arbitrary target with its own window, without an Enemy or a player.
    struct Target { Vector2 position; float nextBladeHit; } target{orbit.cutters[0].centre,0};
    auto overlaps=[&](const auto& box) { return Vector2Distance(box.centre,target.position)<.01f; };
    const auto offset=Vector2Negate(target.position);
    assert(orbit.hit(target,offset,5,0,overlaps));
    assert(!orbit.hit(target,offset,5,.01f,overlaps));
    first.advance(1.5f);
    assert(!juggernaut::impact(first,true) && first.active(Kind::Blades));
    assert(second.active(Kind::Shield) && juggernaut::impact(second,true));
    const juggernaut::Orbit other(second,hull);
    assert(other.count==5 && other.damage==bladeDamage(1,b.mods));
    first.advance(span);
    assert(!first.active(Kind::Blades) && second.active(Kind::Blades));
}

void checkSolarEngine() {
    Rack a{}, b{};
    Owner first{a}, second{b};
    assert(first.mount(Fusion::SolarEngine,1,2));
    assert(second.mount(Fusion::SolarEngine));
    a.mods.flameWidth=8;
    a.mods.flamePower=50;
    a.mods.flameTime=1;
    a.mods.stickyFlames=true;
    solarEngine::Wake wake, other;
    Pose hull{0,{196,50},{0,-1}};
    constexpr Vector2 world{200,200};
    assert(!wake.update(first,hull,true,.01f,world));
    assert(!other.update(second,hull,true,.01f,world));
    assert(wake.patches.size()==1 && wake.patches.front().radius==20 && wake.damage==13.5f);
    assert(other.patches.size()==1 && other.patches.front().radius==16 && other.damage==7.5f);

    // Crossing the seam emits two more samples, not a line across the arena.
    hull.centre.x=16;
    assert(!wake.update(first,hull,true,.01f,world));
    assert(wake.patches.size()==3 && wake.patches[1].position.x==6);
    hull.centre.x=100;
    assert(!wake.update(first,hull,false,.8f,world));
    assert(std::abs(wake.patches.front().radius-56)<.001f);
    hull.centre=wake.patches.front().position;
    assert(!wake.update(first,hull,false,.1f,world));
    assert(other.patches.size()==1 && other.patches.front().age==0);
    float cooldown=0, burn=0;
    assert(wake.burnTick(.01f,true,cooldown,burn) && burn==stickyDuration);
    assert(!wake.burnTick(.1f,false,cooldown,burn));
    assert(wake.burnTick(.15f,false,cooldown,burn));
    assert(!wake.update(first,hull,false,1.2f,world) && wake.patches.empty());
    a.prototype={Kind::Phase,1,1};
    assert(!wake.update(first,hull,true,.01f,world) && wake.patches.empty());
    assert(other.patches.size()==1);

    // Combining during a sticky self-burn immediately extinguishes it.
    Rack plain{true};
    plain.mods.stickyFlames=true;
    plain.slots[plain.count++]={Kind::Flame,1};
    solarEngine::Wake previous;
    assert(!previous.update({plain},hull,true,.01f));
    hull.centre.x+=150;
    assert(!previous.update({plain},hull,false,.01f));
    hull.centre=previous.patches.front().position;
    assert(previous.update({plain},hull,false,.01f) && previous.selfBurn>0);
    plain.slots[0]={Kind::Overdrive,1};
    plain.slots[0].partner={Kind::Flame,1};
    plain.slots[0].fusion=Fusion::SolarEngine;
    assert(!previous.update({plain},hull,false,.3f) && previous.selfBurn==0);
}

void checkSalvageBay() {
    Rack a{}, b{};
    Owner first{a}, second{b};
    float hull=50;
    assert(!salvageBay::collect(second,20,hull,100) && hull==50);
    assert(first.mount(Fusion::SalvageBay,1,3) && second.mount(Fusion::SalvageBay));
    assert(salvageBay::collect(first,1,hull,100)==1 && hull==51);
    assert(salvageBay::collect(first,20,hull,100)==3 && hull==54);
    assert(!salvageBay::collect(first,0,hull,100));
    assert(!salvageBay::collect(first,-5,hull,100));
    assert(second.start(Fusion::SalvageBay));
    float other=99.5f;
    assert(salvageBay::collect(second,10,other,100)==.5f && other==100);
    assert(!salvageBay::collect(second,10,other,100) && hull==54);
    other=0;
    assert(!salvageBay::collect(second,10,other,100) && other==0);

    a.mods.reconstruction=true;
    a.mods.repairBonus=2;
    first.advance(first.cooldown(Kind::Repair)*.5f,true);
    assert(salvageBay::repairPulse(first)==8 && !salvageBay::repairPulse(first));
    assert(!salvageBay::repairPulse(second) && second.active(Kind::Scrap));
}
}

int main() {
    checkJuggernaut();
    checkSolarEngine();
    checkSalvageBay();
    assert(!riftGear::rack.enabled && riftGear::rack.count==0);
    std::puts("Juggernaut, Solar Engine and Salvage Bay independent ship tests passed");
}
