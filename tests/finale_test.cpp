#include "campaignFlight.hpp"
#include "playtest/assaultPilot.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string_view>

using namespace campaign;

namespace {
constexpr float frame = 1.f/60;

Flight launch(bool assault, Faction side = Faction::Relay, Loadout equipment = {}) {
    Operation op{0,9};
    op.round=2; // The sector has an active signal unless this is the finale.
    op.finale = assault;
    op.retrieval = !assault;
    op.difficulty = assault ? mothershipThreat : 2;
    Flight f;
    f.start(assault ? 2 : 0,73,{3,3,2,1,2},side,0,{},op,equipment);
    for (int i=0; i<360 && !f.canReturn(); ++i) f.update(frame,{});
    assert(f.canReturn() && !f.complete() && !f.progress);
    return f;
}

void leave(Flight& f, bool success) {
    f.player.pos = f.rift;
    for (int i=0; i<90 && !f.failed && !f.extracted; ++i) f.update(frame,{});
    assert(f.extracted==success && f.leftEarly()!=success && f.failed!=success);
}

void hit(Flight& f, Vector2 target, int damage = 500) {
    f.bolts.emplace_back(target,Vector2{1,0},200,Vector2{2,4},damage,200);
    f.update(.005f,{});
}

void shields() {
    auto f=launch(true);
    auto& ship=f.mothership;
    assert(f.goal==4 && f.enemies.empty() && f.currents.empty() && !f.relicPosition);
    assert(Vector2Equals(f.waypoint(),ship.nodes[0].pos));
    hit(f,ship.core().pos);
    assert(ship.core().hp==ship.core().maxHp && !f.progress);
    f.rack.active.push_back({ship.nodes[0].pos,bomb::armTime});
    f.rack.active.push_back({ship.core().pos,bomb::armTime});
    f.update(frame,{});
    assert(ship.nodes[0].hp==ship.nodes[0].maxHp-bomb::targetDamage);
    assert(ship.core().hp==ship.core().maxHp);
    for (int i : {1,0,2}) {
        const int old=f.progress;
        hit(f,ship.nodes[i].pos);
        assert(!ship.nodes[i].hp && f.progress==old+1);
        hit(f,ship.nodes[i].pos);
        assert(f.progress==old+1);
    }
    assert(Vector2Equals(f.waypoint(),ship.core().pos) && !f.complete());
    hit(f,ship.core().pos,10);
    assert(ship.core().hp==ship.core().maxHp-10 && !f.complete());
    auto retreat=f;
    leave(retreat,false);
    hit(f,ship.core().pos,ship.core().hp);
    assert(f.complete() && !f.extracted && Vector2Equals(f.waypoint(),f.rift));
    leave(f,true);
}

void pulses() {
    auto shielded=launch(true,Faction::Relay,{Module::None,Module::Shield});
    shielded.mothership.pulse=shielded.mothership.echo=shielded.player.pos;
    shielded.mothership.timer=0;
    shielded.update(frame,{});
    assert(!shielded.player.systems.shield && shielded.player.hp==shielded.player.maxHp-30);
    auto f=launch(true);
    f.player.pos=f.mothership.nodes[0].pos;
    f.update(frame,{});
    assert(f.mothership.pulse && !f.mothership.echo);
    const auto mark=*f.mothership.pulse;
    auto circling=f;
    for (int i=0; i<110; ++i) {
        f.update(frame,{});
        circling.update(frame,{175.f});
        if (f.mothership.pulse) assert(Vector2Equals(mark,*f.mothership.pulse));
    }
    assert(!f.mothership.pulse && f.player.hp==f.player.maxHp-Mothership::pulseDamage);
    assert(circling.player.hp==circling.player.maxHp);
    for (int i=0;i<540 && f.elapsed<9.1f;++i) f.update(frame,{});
    assert(!f.enemies.empty());
    for (const auto& e : f.enemies) assert(e.fighter);
}

void exposedPulse() {
    auto f=launch(true);
    auto& boss=f.mothership;
    for (int i=0;i<Mothership::pylons;++i) hit(f,boss.nodes[i].pos,boss.nodes[i].hp);
    const auto origin=boss.nodes[0].pos;
    f.player.pos=origin;
    f.update(frame,{});
    assert(boss.pulse && boss.echo && Vector2Equals(*boss.echo,origin));
    const auto ahead=*boss.pulse;
    assert(Vector2Distance(ahead,origin)>blastRadius && f.inPulseZone());
    auto cancel=f;
    hit(cancel,boss.core().pos,boss.core().hp);
    assert(cancel.complete() && !cancel.mothership.pulse && !cancel.mothership.echo);
    // Turning in place dodged the shielded attack. The exposed core now
    // covers the old position too. Both targets stay fixed until detonation.
    for (int i=0;i<110 && boss.pulse;++i) {
        assert(boss.echo && Vector2Equals(*boss.echo,origin) && Vector2Equals(*boss.pulse,ahead));
        f.update(frame,{175.f});
    }
    assert(!boss.pulse && !boss.echo && f.player.hp==f.player.maxHp-Mothership::pulseDamage);
    // A hull in both zones still takes only one pulse worth of damage.
    f.player.hit=0;
    boss.pulse=boss.echo=f.player.pos;
    boss.timer=0;
    f.update(frame,{});
    assert(f.player.hp==f.player.maxHp-2*Mothership::pulseDamage);
}

void pods() {
    auto f=launch(false);
    assert(f.goal==cargoGoal && f.cargo.size()==cargoGoal && f.relicPosition);
    const auto pods=f.cargo;
    assert(Vector2Equals(f.waypoint(),pods.front()));
    f.player.pos=pods.back();
    f.update(frame,{});
    assert(f.progress==1 && f.cargo.size()==2 && !f.channel);
    for (int i=0;i<180;++i) f.update(frame,{flight::tightTurnRate});
    assert(f.progress==1 && !f.channel);
    leave(f,false);
}

void flyCargo(Flight f) {
    int pickups=0;
    for (int i=0; i<60*150 && !f.failed && !f.extracted; ++i) {
        const Vector2 toGoal=Vector2Subtract(f.waypoint(),f.player.pos);
        const float nose=std::atan2(toGoal.y,toGoal.x)*RAD2DEG+90;
        const float turn=std::remainder(nose-f.heading,360.f);
        const float rate=flight::normalTurnRate;
        f.update(frame,{std::clamp(turn/frame,-rate,rate)});
        for (const auto& e : f.events) pickups+=e.type==Effect::Cargo;
    }
    assert(f.extracted && f.complete() && !f.failed && pickups==cargoGoal);
}

enum class Tactic { Direct, Evade, MissFourth };

// Enter with all four berths, top-grade pilots and every upgrade fitted.
// Never change flight state once launched. Compare the same seeds and orders.
bool assault(Faction faction, bool second, unsigned layout, Tactic tactic) {
    auto f=playtest::fleetTrial(faction,second,layout,true);
    playtest::AssaultPilot pilot;
    Input input{};
    int pylons=0, cores=0, volleys=0;
    bool marked=false;
    for (int i=0;i<60*150 && !f.failed && !f.extracted;++i) {
        if (!(i%6)) {
            // Model a short reaction delay. The third pilot also misses one
            // warning in four, even when the two circles appear together.
            const auto& boss=f.mothership;
            if (boss.pulse && !marked) ++volleys;
            marked=boss.pulse.has_value();
            const bool noticed=tactic==Tactic::Evade || (tactic==Tactic::MissFourth && volleys%4);
            input=pilot.controls(f,noticed && boss.timer<=Mothership::warningSeconds-.35f);
        }
        f.update(frame,input);
        for (const auto& e : f.events) {
            pylons+=e.type==Effect::PylonDown;
            cores+=e.type==Effect::CoreDown;
        }
    }
    assert(f.failed || f.extracted);
    if (f.extracted) assert(f.complete() && pylons==Mothership::pylons && cores==1);
    return f.extracted;
}
}

int main(int argc, char** argv) {
    const bool compare=argc==2 && std::string_view(argv[1])=="--assault";
    shields();
    pulses();
    exposedPulse();
    pods();
    for (auto side : {Faction::Relay, Faction::Foundry, Faction::Outcasts}) {
        flyCargo(launch(false,side));
        int direct=0, evasive=0, missed=0;
        const unsigned layouts=compare ? 12 : 2;
        for (bool second : {false,true}) {
            for (unsigned layout=0;layout<layouts;++layout) {
                direct+=assault(side,second,layout,Tactic::Direct);
                evasive+=assault(side,second,layout,Tactic::Evade);
                if (compare) missed+=assault(side,second,layout,Tactic::MissFourth);
            }
        }
        if (compare) std::printf("%s   %u assaults per tactic   direct %d   missed every fourth %d   evasive %d\n",
                                roster(side).saveKey,2*layouts,direct,missed,evasive);
        assert(evasive>=int(layouts) && evasive>direct);
    }
}
