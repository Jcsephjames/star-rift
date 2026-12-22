#include "campaignFlight.hpp"
#include "shipHull.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace campaign;
namespace hull = flight::hull;

// Start the sector checks at the far side of a real, straight-through crossing.
static void enterSector(Flight& f) {
    assert(f.approaching() && f.riftTarget() && !f.crossing());
    assert(f.waypoint().x == f.rift.x && f.waypoint().y == f.rift.y);
    bool crossed = false;
    for (int frame=0; frame<60*6 && f.approaching(); ++frame) {
        assert(f.enemies.empty() && f.currents.empty() && f.stones.empty());
        assert(f.bolts.empty() && !f.extracted && !f.complete());
        crossed |= f.crossing();
        f.update(1.f/60, {});
    }
    assert(crossed && !f.approaching() && !f.riftTarget() && !f.crossing());
    assert(f.elapsed == 0 && f.transit == 0 && !f.canReturn() && !f.leftEarly());
    assert(f.player.pos.x == f.rift.x && f.player.pos.y == f.rift.y);
    assert(!f.extracted && !f.failed && !f.enemies.empty());
}

static void regionalFlights(Faction faction) {
    for (int mission=0; mission<=mineContract; ++mission) {
        const bool mine = mission==mineContract;
        float previousSpawn = 100;
        for (int level=1; level<=5; ++level) {
            Operation offer{};
            offer.difficulty = level;
            offer.defenders = level-1;
            offer.credits = 250+level*100;
            Flight f;
            f.start(mission,73,{},faction,0,{},offer);
            assert(f.operation.mission==mission && f.operation.credits==offer.credits);
            enterSector(f);
            const int regular = mine ? 4 + (level-1)/4 : mission==2 ? 2 : 4;
            assert(int(f.enemies.size())==regular+offer.defenders);
            for (int i=0; i<regular; ++i) {
                const auto& e = f.enemies[i];
                assert(e.fighter==(mine || i<2));
                if (!mine && i<2) {
                    assert(e.tier==EnemyTier::GRUNT && e.hp==10 && e.maxHp==10);
                    assert(e.model==(f.opponent()==Faction::Relay ? 0 : 1));
                    assert(Vector2Distance(e.pos,f.player.pos)>rift::engagementRange);
                }
            }
            for (int i=regular; i<int(f.enemies.size()); ++i) {
                const auto& e = f.enemies[i];
                assert(e.fighter && e.objective==-1 && e.hp>0);
                const int bombs = (!mine && e.tier==EnemyTier::GRUNT) ? 0 : craftFor(f.opponent(),e.model).bombs;
                assert(e.bombs.ammo==bombs);
                assert(std::hypot(e.pos.x-f.player.pos.x,e.pos.y-f.player.pos.y)>rift::engagementRange);
            }
            // Clear the opening group and circle away from every objective.
            // Each level brings forward the next ordinary encounter.
            f.enemies.clear();
            f.player.pos = {600,300};
            while (f.elapsed<14 && f.enemies.empty() && !f.failed) f.update(.05f,{400});
            assert(!f.enemies.empty() && f.elapsed<previousSpawn);
            assert(f.enemies.front().fighter);
            previousSpawn = f.elapsed;
        }
    }

    // Interceptors count exactly like other hostiles when the lead is in the ring.
    Operation offer{};
    offer.defenders = 1;
    Flight f;
    f.start(2,73,{},faction,0,{{{},1,1,0}},offer);
    enterSector(f);
    const Vector2 start = f.enemies.back().pos;
    f.update(.1f,{});
    const auto& fighter = f.enemies.back();
    assert(fighter.fighter && fighter.pos.x<start.x);
    f.player.pos = f.beacon;
    f.bolts.emplace_back(fighter.pos,Vector2{1,0},200,Vector2{2,4},100,200,false);
    f.update(.005f,{});
    assert(f.kills==1 && f.progress==1);
    f.start(2,73,{},faction,0,{});
    enterSector(f);
    assert(!f.operation.defenders && f.operation.difficulty==1 && f.enemies.size()==2);
}

static int eventCount(const Flight& f, Effect kind) {
    return int(std::count_if(f.events.begin(),f.events.end(),[&](const Event& e){return e.type==kind;}));
}

static void dogfights() {
    Flight f;
    // Uncontested sectors used to have no hostile guns at all.
    for (int mission : {0,1,2}) {
        f.start(mission,73,{},Faction::Relay,0,{});
        enterSector(f);
        assert(f.wave==1 && f.portals.empty() && f.supplies.empty());
        bool contact=false;
        for (int tick=0; tick<120; ++tick) {
            f.update(1.f/60,{});
            for (const auto& e : f.enemies)
                if (e.fighter && Vector2Distance(f.player.pos,e.pos)<rift::engagementRange) contact=true;
        }
        assert(contact);
    }

    // A portal is fixed in world space and gives the full warning even
    // when the player changes course. Flying into it cancels the arrival.
    f.start(0,73,{},Faction::Relay,0,{});
    enterSector(f);
    f.enemies.clear();
    f.player.pos={1800,1300};
    const Input loop{flight::tightTurnRate};
    for (int i=0; i<200 && f.portals.empty(); ++i) f.update(.02f,loop);
    assert(f.portals.size()==1 && f.enemies.empty());
    const auto gate=f.portals.front();
    assert(gate.remaining>rift::spawnWarning-.02f && Vector2Distance(gate.pos,f.player.pos)>600);
    for (int i=0; i<14; ++i) {
        f.update(.1f,loop);
        assert(f.enemies.empty() && f.portals.size()==1 && Vector2Equals(f.portals[0].pos,gate.pos));
    }
    auto blocked=f;
    blocked.player.pos=gate.pos;
    blocked.update(.12f,{});
    assert(blocked.enemies.empty() && blocked.portals.empty());
    f.update(.12f,loop);
    assert(f.portals.empty() && f.enemies.size()==1 && f.enemies.front().fighter);
    assert(Vector2Distance(f.enemies.front().pos,gate.pos)<12);

    // Wave announcements occur once per crossing of the timer, independent
    // of how many simulation steps are needed for the frame.
    f.elapsed=rift::openingWaveSeconds-.1f;
    f.update(.25f,loop);
    assert(f.wave==2 && eventCount(f,Effect::Wave)==1);
    f.update(.25f,loop);
    assert(!eventCount(f,Effect::Wave));
    f.progress=f.goal;
    f.player.pos={950,1300};
    f.enemies.clear();
    f.portals.clear();
    for (int i=0; i<80; ++i) {
        f.update(.25f,loop);
        assert(f.portals.empty() && f.enemies.empty() && f.wave==2);
    }
}

static void hullAlignment() {
    Flight f;
    f.start(0,73,{},Faction::Relay,1,{{{},1,0}});
    enterSector(f);
    f.enemies.clear();
    f.player.pos={1000,1300};
    auto& wing=f.wings.front().ship;
    wing.pos={1000,1351};
    // A bolt passes the Draft's narrow side and touches the Kestrel's
    // wingtip. The Draft has the nearer centre, but its hull is clear.
    f.bolts.emplace_back(Vector2{993,1324},Vector2{1,0},600,Vector2{1,3},5,200,true);
    f.update(.001f,{});
    assert(f.player.hp==f.player.maxHp && wing.hp==wing.maxHp-5 && f.bolts.empty());

    // A banked pair starts on the narrowed wings even during a turn.
    f.player.charge=1;
    f.roll.remaining=flight::Roll::duration*.75f;
    f.update(.001f,{175});
    const hull::Pose lead(f.leadCraft().id,f.player.pos,f.player.dir,f.roll);
    assert(f.bolts.size()==2);
    for (int i=0;i<2;++i)
        assert(Vector2Distance(f.bolts[i].position,lead.muzzle(i))<.001f);

    // The Jackdaw and Rook use the light/heavy Outcast damage profiles.
    // Each must still fire from its own visible wings.
    Operation op{};
    op.outcasts=true;
    for (int model : {2,3}) {
        f.start(0,73,{},Faction::Relay,0,{},op);
        enterSector(f);
        f.enemies.resize(1);
        auto& e=f.enemies.front();
        e.model=model;
        e.tier=model==3 ? EnemyTier::RARE : EnemyTier::GRUNT;
        e.pos={f.player.pos.x+325,f.player.pos.y};
        e.pilot={};
        e.pilot.direction=270;
        e.pilot.pendingFireDirection=275;
        e.pilot.telegraphTimer=.001f;
        f.update(.005f,{});
        const hull::Pose rival(craftFor(f.opponent(),model).id,e.pos,flight::forward(e.pilot.direction));
        assert(f.bolts.size()==2);
        int damage = 0;
        for (int i=0;i<2;++i) {
            assert(f.bolts[i].fromEnemy && f.bolts[i].damage>0);
            assert(Vector2Distance(f.bolts[i].position,rival.muzzle(i))<.001f);
            damage += f.bolts[i].damage;
        }
        assert(damage==e.rig(f.opponent()).stats.power);
    }
}

static void tailshotsAndSupplies() {
    Flight f;
    f.start(0,73,{},Faction::Relay,0,{});
    enterSector(f);
    f.player.pos={1100,1300};
    f.stones.clear(); // Isolate combat drops from the Veilstone lane.
    f.enemies.resize(1);
    auto& target=f.enemies.front();
    target.pos={1500,1300};
    target.tier=EnemyTier::RARE;
    target.model=2; // Cinder Hauler.
    target.hp=target.maxHp=20;
    auto shoot=[&](float heading) {
        target.pilot.direction=heading;
        f.bolts.emplace_back(target.pos,Vector2{1,0},200,Vector2{2,4},5,200);
        f.update(.005f,{});
    };
    shoot(270);
    assert(target.hp==15 && !eventCount(f,Effect::Tailshot) && f.supplies.empty());
    shoot(90);
    assert(f.enemies.empty() && f.kills==1 && eventCount(f,Effect::Tailshot)==1);
    assert(eventCount(f,Effect::ShipDestroyed)==1 && f.supplies.size()==2);
    assert(f.supplies[0].repair==10 && f.supplies[0].velocity.x>0 && !f.supplies[1].repair);
    assert(f.supplies[0].remaining>23.99f && f.supplies[0].remaining<=24.f);
    assert(f.supplies[1].remaining>32.49f && f.supplies[1].remaining<=32.5f);
    // Keep supplies available for the next pass when both gauges are full.
    f.player.pos=f.supplies[0].pos;
    f.update(.005f,{});
    assert(f.supplies.size()==2 && !eventCount(f,Effect::Repair) && !eventCount(f,Effect::Rearm));
    auto expired=f;
    for (auto& drop : expired.supplies) drop.remaining=.01f;
    expired.update(.025f,{});
    assert(expired.supplies.empty());
    f.player.hp-=4;
    --f.rack.ammo;
    f.update(.005f,{});
    assert(f.supplies.empty() && f.rack.ammo==f.rack.capacity && f.player.hp==f.player.maxHp);
    assert(eventCount(f,Effect::Repair)==1 && eventCount(f,Effect::Rearm)==1);
    for (const auto& event : f.events) if (event.type==Effect::Repair) assert(event.amount==4);
    assert(!f.aether && !f.stone && !f.progress);
}

static void sectorRepairs() {
    for (int level : {2,3,5}) {
        for (auto tier : {EnemyTier::GRUNT,EnemyTier::RARE,EnemyTier::ELITE}) {
            Operation op{};
            op.difficulty=level;
            Flight f;
            f.start(0,73,{},Faction::Relay,0,{},op);
            enterSector(f);
            auto& target=f.enemies.front();
            target.tier=tier;
            f.bolts.emplace_back(target.pos,Vector2{1,0},200,Vector2{2,4},100,200);
            f.update(.005f,{});
            const int repair=tier==EnemyTier::GRUNT ? 3 : tier==EnemyTier::RARE ? 5 : 8;
            assert(f.supplies.size()==1);
            assert(f.supplies.front().repair==(level==2 ? rift::fighterStats(tier).repair : repair));
        }
    }
}

static void patrolCover() {
    auto pass=[](int level,Vector2 target,Order order) {
        Operation op{};
        op.difficulty=level;
        Flight f;
        f.start(2,73,{},Faction::Relay,0,{{{},1,1,0,3}},op);
        enterSector(f);
        f.enemies.clear();
        f.player.pos={1300,1300};
        auto& wing=f.wings.front().ship;
        wing.pos={1300,1400};
        f.update(.005f,{}); // Clear the arrival rift before issuing orders.
        f.issue(order);
        wing.dir=Vector2Normalize(Vector2Subtract(target,wing.pos));
        wing.charge=1;
        f.enemies={{target,false,200}};
        f.update(.005f,{});
        return f;
    };
    const Vector2 flank{1300,1640};
    auto guarded=pass(3,flank,Order::Auto);
    assert(guarded.bolts.empty() && !guarded.wings.front().ship.charge);
    assert(pass(2,flank,Order::Auto).bolts.size()==2);
    assert(pass(3,flank,Order::Attack).bolts.size()==2);
    assert(pass(3,{1300,1460},Order::Auto).bolts.size()==2);

    // A Grade 4 Quick Draft can support a run straight ahead. Its two guns
    // keep their trained damage but cannot repeat at the lead's 0.12 s rate.
    auto ahead=pass(3,{1620,1400},Order::Auto);
    assert(ahead.bolts.size()==2 && ahead.bolts.front().damage==13);
    ahead.update(.25f,{});
    assert(!eventCount(ahead,Effect::Fire));
    ahead.update(.09f,{});
    assert(!eventCount(ahead,Effect::Fire));
    ahead.update(.02f,{});
    assert(eventCount(ahead,Effect::Fire)==1);
}

static void tractorBeams(Faction faction) {
    const Loadout tractor{Module::None,Module::None,Module::Tractor};
    const Vector2 item{1000,1000};
    auto launch=[&](bool lead,bool wing) {
        Flight f;
        Escort escort{{},2,1,0};
        if (wing) escort.loadout=tractor;
        f.start(0,44,{},faction,0,{escort},{},lead ? tractor : Loadout{});
        enterSector(f);
        f.enemies.clear();
        // The nearer ship might have no tractor, or be unable to use the supply.
        f.player.pos={lead ? 840.f : 1110.f,1000};
        f.wings.front().ship.pos={lead ? 1110.f : 840.f,1000};
        f.supplies={{item,{},10,5},{item,{},0,5}};
        f.scrapDrops={{item,44}};
        f.stones={item};
        f.relicPosition=item;
        f.wrecks={item};
        return f;
    };
    for (bool lead : {true,false}) {
        auto f=launch(lead,!lead);
        auto& wing=f.wings.front();
        auto& collector=lead ? f.player : wing.ship;
        auto& rack=lead ? f.rack : wing.rack;
        collector.hp-=4;
        --rack.ammo;
        f.update(.005f,{});
        assert(f.scrap==44 && f.scrapDrops.empty() && f.supplies.empty());
        assert(collector.hp==collector.maxHp && rack.ammo==rack.capacity);
        assert(!f.stone && !f.relic && !f.salvaged);
        for (auto kind : {Effect::Repair,Effect::Rearm,Effect::Scrap}) {
            assert(eventCount(f,kind)==1);
            for (const auto& e:f.events) if (e.type==kind)
                assert(e.tractored && e.berth==(lead ? -1 : wing.berth) && Vector2Equals(e.pos,item));
        }
    }
    auto shared=launch(true,true);
    auto& wing=shared.wings.front();
    shared.player.hp-=15;
    --shared.rack.ammo;
    shared.update(.005f,{});
    assert(shared.scrap==44 && eventCount(shared,Effect::Scrap)==1 && shared.supplies.empty());
    assert(shared.player.hp==shared.player.maxHp-5 && shared.rack.ammo==shared.rack.capacity);
    for (const auto& e:shared.events) {
        if (e.type==Effect::Scrap) assert(e.berth==wing.berth);
        if (e.type==Effect::Repair || e.type==Effect::Rearm) assert(e.berth==-1);
    }
    for (bool dead : {true,false}) {
        auto f=launch(false,true);
        auto& escort=f.wings.front();
        escort.ship.pos.x=dead ? 840.f : item.x-tractorRange-5;
        escort.ship.hp=dead ? 0 : escort.ship.maxHp-10;
        --escort.rack.ammo;
        f.update(.005f,{});
        assert(!f.scrap && f.scrapDrops.size()==1 && f.supplies.size()==2);
    }
}

static void salvageProcessors(Faction faction) {
    const Loadout processor{Module::None,Module::None,Module::Salvage};
    for (int model=0;model<craftCountFor(faction);++model) {
        for (bool both : {false,true}) {
            Flight f;
            Escort wing{{},2,model,0};
            wing.loadout=processor;
            f.start(0,44,{},faction,model,{wing},{},both ? processor : Loadout{});
            enterSector(f);
            f.enemies.clear();
            f.player.pos={1000,1000};
            f.wings.front().ship.pos={1100,1000};
            // Both ships can reach each pile. Only the nearest ship processes it.
            f.scrapDrops={{{1030,1000},20},{{1070,1000},44},{{1070,1000},76}};
            const bool tug=f.leadCraft().id==magpie.id;
            if (tug) f.wrecks={f.player.pos};
            f.update(.005f,{});
            const int lead=both ? 25 : 20;
            assert(f.scrapDrops.empty() && eventCount(f,Effect::Scrap)==3);
            int collected=0;
            for (const auto& event:f.events) if (event.type==Effect::Scrap) {
                assert(!event.tractored);
                if (event.berth==-1) assert(event.amount==lead);
                else assert(event.berth==wing.berth && (event.amount==55 || event.amount==95));
                collected+=event.amount;
            }
            assert(collected==lead+55+95);
            assert(f.scrap==collected+(tug ? wreckScrap : 0));
            f.update(.005f,{});
            assert(!eventCount(f,Effect::Scrap) && f.scrap==collected+(tug ? wreckScrap : 0));
        }
    }
}

static void quickTurn() {
    for (int model : {0,1}) {
        Flight f;
        f.start(0,73,{},Faction::Relay,model,{});
        enterSector(f);
        f.player.pos={1600,1300};
        f.enemies.clear();
        Input input{};
        input.flip=true;
        f.update(.25f,input);
        assert(f.heading==(model ? 270.f : 90.f));
        assert(model ? f.player.pos.x<1600 : f.player.pos.x>1600);
        for (const auto& b : f.bolts) assert(b.direction.x==(model ? -1.f : 1.f));
    }
}

static void riftRelics() {
    for (int region=0; region<10; ++region) {
        bool visited[10]{};
        for (int round=0; round<40; ++round) {
            int sites=0;
            for (int area=0; area<10; ++area) {
                const Operation op{region,area};
                if (!hasRelic(op,round)) continue;
                ++sites;
                assert(!visited[area]);
                visited[area]=true;
            }
            assert(sites==(round%4==2 ? 1 : 0));
            assert(roundsToRelic(round)==(6-round%4)%4);
        }
        for (bool seen:visited) assert(seen);
    }
    for (int mission=0; mission<=mineContract; ++mission) {
        Flight f;
        Operation op{0,9};
        op.round=2;
        assert(hasRelic(op,op.round));
        f.start(mission,73,{},Faction::Relay,0,{},op);
        assert(!f.relic && !f.relicPosition);
        enterSector(f);
        assert(!f.relic && f.relicPosition);
        const Vector2 drop=*f.relicPosition;
        const auto opening=f.enemies.front().pos;
        // Reach it from the rift with normal flight controls on all four missions.
        int collected=0;
        for (int frame=0; frame<240; ++frame) {
            const float angle=std::atan2(drop.y-f.player.pos.y,drop.x-f.player.pos.x)*RAD2DEG+90;
            const float turn=std::remainder(angle-f.heading,360.f);
            f.update(1.f/60,{std::clamp(turn*60,-175.f,175.f)});
            for (const auto& event : f.events) if (event.type==Effect::Relic) ++collected;
        }
        assert(f.relic && !f.relicPosition && collected==1 && !f.failed);
        assert(!f.complete() && !f.aether && !f.stone);
        ++op.round;
        f.start(mission,73,{},Faction::Relay,0,{},op);
        enterSector(f);
        assert(!f.relic && !f.relicPosition);
        assert(f.enemies.front().pos.x==opening.x && f.enemies.front().pos.y==opening.y);
    }
}

static void radarSweep(int hz, int level) {
    Flight f;
    ShipUpgrades upgrades;
    upgrades.radar = level;
    f.start(0,73,upgrades,Faction::Relay,0,{});
    enterSector(f);
    // Keep the enemy directly east as it closes. The first pass takes a quarter turn.
    const float firstPass = (5.f-.75f*level)/4;
    f.enemies={{{f.player.pos.x+1000,f.player.pos.y},false,1000}};
    while (f.elapsed<firstPass-.1f) f.update(1.f/hz,{});
    assert(f.enemies.front().echo.seenAt<0);
    while (f.elapsed<firstPass+.1f) f.update(1.f/hz,{});
    const auto ping=f.enemies.front().echo;
    assert(std::abs(ping.seenAt-firstPass)<.012f);
    assert(ping.position.x>f.enemies.front().pos.x);
    f.update(.25f,{});
    assert(f.enemies.front().echo.position.x==ping.position.x);
    assert(f.enemies.front().echo.seenAt==ping.seenAt);
    f.start(0,73,{},Faction::Relay,0,{});
    enterSector(f);
    assert(f.radar.sweepSeconds==5.f);
    for (const auto& enemy : f.enemies) assert(enemy.echo.seenAt<0);
}

static void riftTravel() {
    // The opening bends to the right at the top and to the left at the
    // bottom. The empty space within its bounding box must stay flyable.
    assert(riftShape::contains({0,0}));
    assert(riftShape::contains({32,-150}) && !riftShape::contains({0,-150}));
    assert(riftShape::contains({-42,146}) && !riftShape::contains({0,146}));
    assert(!riftShape::contains({53,-riftShape::halfHeight-1}));
    assert(!riftShape::contains({-60,riftShape::halfHeight+1}));
    Flight f;
    f.start(0,73,{},Faction::Relay,0,{{{},1,1,0,0}});
    // Six tight loops keep us clear of the rift well beyond a normal arrival.
    Input loop{};
    loop.turnRate = 400;
    loop.bomb = true;
    for (int frame=0; frame<324; ++frame) {
        f.update(1.f/60, loop);
        assert(f.approaching() && !f.crossing() && !f.progress);
        assert(f.bolts.empty() && f.rack.active.empty() && f.rack.ammo == f.rack.capacity);
    }
    enterSector(f);
    f.enemies.clear();
    // The open exit must not take over navigation during the mission.
    for (int frame=0; frame<60; ++frame) f.update(1.f/60, {});
    assert(f.canReturn() && !f.riftTarget() && f.waypoint().x == f.beacon.x);
    f.progress = f.goal;
    f.aether = 95;
    f.stone = 2;
    assert(f.riftTarget() && f.waypoint().x == f.rift.x && f.waypoint().y == f.rift.y);
    // The glow beyond the opening is safe to skim without leaving the sector.
    f.player.pos = {f.rift.x - 120, f.rift.y + riftShape::halfHeight + 10};
    for (int frame=0; frame<60; ++frame) {
        f.update(1.f/60, {});
        assert(!f.crossing() && !f.extracted);
    }
    f.player.pos = {f.rift.x - 220, f.rift.y};
    for (int frame=0; frame<90 && !f.crossing(); ++frame) f.update(1.f/60, {});
    assert(f.crossing() && !f.approaching() && !f.extracted);
    for (int frame=0; frame<120 && !f.extracted; ++frame) f.update(1.f/60, {});
    assert(f.extracted && !f.crossing() && !f.failed && !f.leftEarly() && f.aether == 95 && f.stone == 2);
}

static void earlyReturn(int mission, Faction faction) {
    Flight f;
    f.start(mission,73,{},faction,0,{{{},1,1,0,0}});
    enterSector(f);
    f.enemies.clear();
    // A slow arrival leaves the lead ship inside the tear. Nothing should
    // trigger until it has cleared the opening and deliberately flown back.
    f.update(.2f, {0,false,true});
    assert(!f.canReturn() && !f.crossing() && !f.failed);
    for (int frame=0; frame<150; ++frame) f.update(1.f/60, {});
    assert(f.canReturn() && !f.riftTarget() && !f.complete() && f.stone == 1);
    f.update(.25f, {400});
    f.update(.20f, {400});
    // Keep the return lane clear to isolate the cost of crossing early.
    for (int frame=0; frame<180 && !f.crossing(); ++frame) {
        f.portals.clear();
        f.update(1.f/60, {});
    }
    assert(f.crossing() && !f.canReturn() && !f.extracted && !f.failed);
    assert(std::count_if(f.events.begin(), f.events.end(),
        [](Event e){ return e.type == Effect::Rift; }) == 1);
    for (int frame=0; frame<60 && f.crossing(); ++frame) f.update(1.f/60, {});
    assert(f.leftEarly() && f.failed && !f.extracted && !f.crossing());
    assert(f.player.hp == f.player.maxHp && f.wings[0].ship.hp == f.wings[0].ship.maxHp);
    const float ended = f.elapsed;
    f.update(.25f, {});
    assert(f.elapsed == ended && f.events.empty() && f.leftEarly());
}

// Exercise normal movement, auto-fire, fleet combat, interaction timers and extraction.
// Fly within the stick's full-deflection limit with LT held.
static void play(int mission, unsigned seed, int wingCount, Faction faction, bool swapped) {
    constexpr float fastTurn = 175.f;
    Flight f;
    std::vector<Escort> wings;
    if (wingCount>0) wings.push_back({{},1,swapped ? 0 : 1,0});
    if (wingCount>1) wings.push_back({{},2,2});
    if (wingCount>2) wings.push_back({{},3,0});
    f.start(mission,seed,{},faction,swapped ? 1 : 0,wings);
    assert(f.liveWings()==wingCount);
    const int startHp = f.player.hp;
    assert(startHp == squadron(faction,swapped).lead.hull);
    bool circling = false;
    int passages = 0;
    Vector2 orbit{};
    for (int frame=0; frame<60*120 && !f.failed && !f.extracted; ++frame) {
        Input input{};
        Vector2 target = f.waypoint();
        auto distance = [&](Vector2 p) { return std::hypot(p.x-f.player.pos.x,p.y-f.player.pos.y); };
        const bool travelling = f.riftTarget();
        const bool patrol = mission==2 && !travelling;
        const float toSite = distance(target);
        // Give the wider wings separate attack runs inside the patrol ring.
        if (patrol && f.order==Order::Auto && toSite<patrolRadius) f.issue(Order::Attack);
        if (f.complete() && f.order==Order::Attack) f.issue(Order::Follow);
        if (orbit.x!=target.x || orbit.y!=target.y) circling=false;
        if (!travelling && !patrol && toSite<48) { circling=true; orbit=target; }
        // Line up pursuers early enough for a second volley, then return to the objective.
        // Once the objective is complete, fly home instead of chasing more enemies.
        float best = f.complete() ? 0.f : 535.f;
        bool tracking=false;
        for (const auto& enemy : f.enemies) {
            const float d = distance(enemy.pos);
            if (d>=best) continue;
            // Aim ahead of crossing fighters instead of chasing their exhaust.
            target=enemy.fighter ? Vector2Add(enemy.pos,Vector2Scale(enemy.pilot.velocity,
                d/f.leadCraft().stats.shotSpeed)) : enemy.pos;
            best=d;
            tracking=true;
        }
        if (tracking) circling=false;
        if (circling || (!tracking && patrol && toSite<48)) {
            // Brake to keep the wider turn inside the objective.
            input.turnRate=fastTurn;
            input.brake=true;
        } else {
            const float desired=atan2f(target.y-f.player.pos.y,target.x-f.player.pos.x)*RAD2DEG+90;
            const float turn=std::remainder(desired-f.heading,360.f);
            input.turnRate=std::clamp(turn*60,-fastTurn,fastTurn);
            input.brake=std::abs(turn)>30;
            // Don't boost straight through a close interceptor on the way back.
            input.boost=f.complete() && toSite>350 && std::abs(turn)<20 &&
                std::none_of(f.enemies.begin(),f.enemies.end(),[&](const Enemy& e) {
                    return distance(e.pos)<300 && Vector2DotProduct(Vector2Subtract(e.pos,f.player.pos),f.player.dir)>0;
                });
        }
        // With no escorts left to cover the exit, roll clear of incoming fire.
        if (!f.liveWings() && f.complete() && !f.roll.cooldown && f.boost*f.boostCapacity()>=flight::Roll::cost) {
            for (const auto& bolt:f.bolts) {
                if (!bolt.fromEnemy) continue;
                const auto toShip=Vector2Subtract(f.player.pos,bolt.position);
                const auto closing=Vector2Subtract(Vector2Scale(bolt.direction,bolt.speed),f.player.velocity);
                const float time=Vector2DotProduct(toShip,closing)/std::max(1.f,Vector2LengthSqr(closing));
                if (time<=0 || time>.45f) continue;
                const auto miss=Vector2Subtract(toShip,Vector2Scale(closing,time));
                if (Vector2Length(miss)>28) continue;
                input.roll=f.player.dir.x*miss.y-f.player.dir.y*miss.x>0 ? 1 : -1;
                break;
            }
        }
        // Roll past a charge in the flight path. Bank away instead if
        // the engine doesn't have enough reserve for a roll.
        for (const auto& charge : f.hostileBombs.active) {
            const Vector2 gap = Vector2Subtract(charge.position,f.player.pos);
            const float along = Vector2DotProduct(gap,f.player.dir);
            const float across = f.player.dir.x*gap.y-f.player.dir.y*gap.x;
            if (along<0 || along>205 || std::abs(across)>90) continue;
            const int side = across>0 ? -1 : 1;
            if (f.boost*f.boostCapacity()>=flight::Roll::cost) input.roll = side;
            else {
                input.turnRate = side*fastTurn;
                input.boost = false;
            }
            break;
        }
        f.update(1.f/60, input);
        for (const auto& event : f.events) {
            if (event.type != Effect::Rift) continue;
            ++passages;
            assert(f.crossing() && (passages==1 ? f.approaching() : f.complete()));
        }
        assert(f.player.hp <= startHp && f.player.hp >= 0);
        assert(f.complete() || !f.extracted);
    }
    if (!f.extracted) fprintf(stderr,"Failed mission %d seed %u escorts %d hp %d progress %d kills %d elapsed %.1f faction %d swapped %d\n",mission,seed,wingCount,f.player.hp,f.progress,f.kills,f.elapsed,int(faction),swapped);
    assert(f.extracted && !f.failed && f.complete() && passages==2);
    if (mission == 1) assert(f.aether >= aetherGoal && f.progress == aetherGoal);
    if (mission == 2) assert(f.kills >= 12);
    float ended = f.elapsed;
    f.update(.1f, {});
    assert(f.elapsed == ended && f.events.empty());
}

static std::vector<int> harvest(unsigned seed, bool delayed,Module utility=Module::None) {
    Flight f;
    f.start(1,seed,{},Faction::Relay,0,{},{},{Module::None,Module::None,utility});
    const int ticksPerPull=utility==Module::Mining ? 45 : 70;
    enterSector(f);
    assert(f.goal == 900 && f.currents.size() == 3);
    if (delayed) {
        // Extra ambient spawns consume encounter rolls before the first pull.
        for (int i=0; i<20; ++i) {
            f.enemies.clear();
            f.update(.25f, {});
        }
    }
    std::vector<int> yields;
    int waves = 0;
    for (int site=0; site<2; ++site) {
        const auto& tear = f.currents[site];
        assert(tear.left == 6);
        f.player.pos = tear.pos;
        for (int tick=1; tick<=pullsPerTear*ticksPerPull; ++tick) {
            f.enemies.clear();
            int before = f.aether;
            f.update(.01f, {400});
            for (const auto& event : f.events) {
                if (event.type != Effect::Harvest) {
                    assert(event.amount == 0);
                    continue;
                }
                assert(event.pos.x == tear.pos.x && event.pos.y == tear.pos.y);
                assert(event.amount >= 75 && event.amount <= 100);
                assert(f.aether == before + event.amount);
                yields.push_back(event.amount);
            }
            // A single ambient spawn is distinct from a two-creature rush.
            if (f.enemies.size() >= 2) {
                assert(yields.size() == (waves == 0 ? 3u : 9u));
                ++waves;
            }
            assert(tear.left == 6 - tick/ticksPerPull);
            assert(int(yields.size()) == 6*site + tick/ticksPerPull);
            assert(f.progress == std::min(f.aether, aetherGoal));
            assert(f.complete() == (f.aether >= aetherGoal));
        }
        assert(f.channel == 0);
    }
    assert(waves == 2 && f.complete() && f.aether >= aetherGoal);
    return yields;
}

static void controls(int hz) {
    Flight f;
    f.start(0,1,{},Faction::Relay,0,{});
    enterSector(f);
    assert(f.enemies.size()==4);
    f.enemies={{{100,1300},false,32}}; // A pursuer behind us cannot steer the ship.
    int volleys=0;
    for(int i=0;i<hz;++i) {
        f.update(1.f/hz,{});
        for (auto& e : f.events) if (e.type==Effect::Fire) ++volleys;
    }
    assert(std::abs(f.player.pos.x-f.rift.x-180)<.02f && f.player.pos.y==f.rift.y && f.heading==90);
    assert(volleys==2 && f.bolts.size()==4);
    for (const auto& bolt : f.bolts) {
        assert(bolt.direction.x==1 && bolt.direction.y==0 && bolt.speed==600 && bolt.damage==10);
        // Kestrel pylons are 5.5 pixels either side of centre on the 32px hull.
        const float offset = 5.5f * flight::hull::fighterSize / 32.f;
        assert(std::abs(std::abs(bolt.position.y-f.rift.y)-offset)<.001f);
    }
    // With no throttle input, both turns trace full-speed arcs. Releasing
    // steering continues along the tangent instead of bringing the ship to rest.
    for (float turn : {-120.f, 175.f}) {
        f.start(0,1,{},Faction::Relay,0,{});
        enterSector(f);
        f.enemies.clear();
        for (int i=0; i<hz/2; ++i) f.update(1.f/hz,{turn});
        const float r=180.f/(turn*DEG2RAD), a=turn*.5f*DEG2RAD;
        assert(std::abs(f.player.pos.x-f.rift.x-r*std::sin(a))<.04f);
        assert(std::abs(f.player.pos.y-f.rift.y-r*(1-std::cos(a)))<.04f);
        Vector2 before=f.player.pos;
        f.update(.2f,{});
        assert(std::abs(f.player.pos.x-before.x-36*std::cos(a))<.03f);
        assert(std::abs(f.player.pos.y-before.y-36*std::sin(a))<.03f);
    }
    f.start(0,1,{},Faction::Relay,0,{});
    enterSector(f);
    f.player.pos={2200,1300};
    f.enemies={{{2470,1300},false,20}};
    for (int i=0;i<hz;++i) f.update(1.f/hz,{});
    assert(f.kills==1); // Hits beyond Arcade's screen bounds.
}

static void delayedFormation(int hz) {
    // Compare with pilots making the same ordinary formation adjustments.
    // Try turning at launch and again after a second of steady flight.
    for (int warmup : {0,hz}) {
        Flight turning;
        turning.start(0,73,{},Faction::Relay,0,{{{},1,0},{{},2,0},{{},3,0}});
        for (int i=0; i<warmup; ++i) turning.update(1.f/hz,{});
        Flight control = turning;
        int reacted[3]{};
        for (int frame=1; frame<=hz*4/5; ++frame) {
            turning.update(1.f/hz,{flight::normalTurnRate});
            control.update(1.f/hz,{});
            for (int slot=0; slot<3; ++slot) {
                const auto& a = turning.wings[slot].ship;
                const auto& b = control.wings[slot].ship;
                if (!reacted[slot] && Vector2Distance(a.dir,b.dir)>.001f) reacted[slot]=frame;
            }
        }
        for (int slot=0; slot<3; ++slot) {
            const float delay = .5f+.1f*slot;
            assert(reacted[slot]>hz*delay && reacted[slot]<=hz*delay+2);
        }
    }
}

static void wingFlight() {
    Flight f;
    f.start(0,73,{},Faction::Relay,0,{{{},1,1,0,0}});
    enterSector(f);
    const auto& craft = craftFor(f.factionId(),f.wings[0].craft);
    const float cruise = craft.stats.speed * WORLD_TRAVEL_SPEED_SCALE;
    constexpr float dt = 1.f/120; // One physics slice, so the bolt and nose should agree.
    auto fly = [&](Input input) {
        const auto before = f.wings[0].ship;
        f.update(dt,input);
        const Vector2 dir = f.wings[0].ship.dir;
        const Vector2 travel{f.wings[0].ship.pos.x-before.pos.x,f.wings[0].ship.pos.y-before.pos.y};
        const float step = std::hypot(travel.x,travel.y);
        assert(step >= .49f*cruise*dt && step <= cruise*craft.stats.boost*dt+.001f);
        // Even a tight turn must carry the hull forward along its arc.
        assert(before.dir.x*dir.x+before.dir.y*dir.y >= std::cos(flight::tightTurnRate*dt*DEG2RAD)-.00001f);
        assert(travel.x*dir.x+travel.y*dir.y > .998f*step);
    };

    f.wings[0].ship.charge = 1;
    f.enemies = {{{f.wings[0].ship.pos.x-180,f.wings[0].ship.pos.y},false,100}};
    for (int i=0; i<12; ++i) {
        fly({});
        assert(f.bolts.empty()); // A target behind us cannot turn the guns around.
    }

    f.start(0,73,{},Faction::Relay,0,{{{},1,1,0,0}});
    enterSector(f);
    f.wings[0].ship.pos.x = f.player.pos.x;
    f.wings[0].ship.charge = 1;
    f.enemies = {{{f.wings[0].ship.pos.x+180,f.wings[0].ship.pos.y},true,100}};
    fly({});
    assert(f.bolts.size()==2);
    for (const auto& bolt : f.bolts) {
        assert(bolt.speed==craft.stats.shotSpeed);
        assert(bolt.direction.x==f.wings[0].ship.dir.x && bolt.direction.y==f.wings[0].ship.dir.y);
    }

    f.enemies.clear();
    f.player.pos.x += 550;
    auto gap = [&] { return std::hypot(f.player.pos.x-f.wings[0].ship.pos.x,f.player.pos.y-f.wings[0].ship.pos.y); };
    const float initial = gap();
    for (int i=0; i<120; ++i) fly({0,false,true});
    assert(f.order==Order::Auto && f.effectiveOrder(f.wings[0])==Order::Follow && gap() < initial-50);

    // While the leader loops over a site, the escort should fly its own wider circuit.
    for (int hz : {30,60,120}) {
        f.start(0,73,{},Faction::Relay,0,{{{},1,1,0,0}});
        for (int i=0; i<4*hz; ++i) {
            f.update(1.f/hz,{flight::tightTurnRate});
            if (i>2*hz) assert(gap()>75 && gap()<250);
        }
    }
}

static Flight roleFlight(Faction faction, int mission=1,Module utility=Module::None) {
    // Put the Wing in the middle so guarding cannot rely on berth or list order.
    std::vector<Escort> ships{{{},1,1},{{},2,0,0},{{},3,2,1}};
    ships[1].role=Role::Wing;
    ships[2].role=Role::Miner;
    ships[2].loadout.slots[3]=utility;
    Flight f;
    f.start(mission,33,{},faction,0,ships);
    f.issue(Order::Attack); // No orders during the safe approach.
    assert(f.order==Order::Auto);
    enterSector(f);
    f.enemies.clear();
    f.update(.25f,{});
    f.update(.25f,{});
    assert(f.canReturn() && f.order==Order::Auto);
    return f;
}

static float separation(const Flight& f, const Escort& ship) {
    return std::hypot(f.player.pos.x-ship.ship.pos.x,f.player.pos.y-ship.ship.pos.y);
}

static void combatOrders(Faction faction) {
    Flight f=roleFlight(faction);
    auto& escort=f.wings[0];
    auto& wing=f.wings[1];
    auto& miner=f.wings[2];
    // Beyond both the leader's firing range and the usual escort engagement range.
    f.enemies={{{2150,1300},false,7}};
    f.issue(Order::Attack);
    assert(f.effectiveOrder(wing)==Order::Follow && f.effectiveOrder(miner)==Order::Attack);
    for (int frame=0;frame<60*8 && !f.kills;++frame) {
        f.update(1.f/60,{flight::tightTurnRate});
        assert(separation(f,wing)<320);
        if (frame==60*3) assert(separation(f,escort)>500 && separation(f,miner)>350);
        if (f.enemies.size()>1) f.enemies.resize(1); // Ignore ambient spawns.
    }
    assert(f.kills==1 && !f.aether);
    f.issue(Order::Follow);
    for (int i=0;i<60*9;++i) {
        f.enemies.clear();
        f.update(1.f/60,{flight::tightTurnRate});
    }
    for (const auto& ship : f.wings) {
        assert(f.effectiveOrder(ship)==Order::Follow && separation(f,ship)<300);
    }
    assert(!f.aether && miner.role==Role::Miner);
    f.issue(Order::Defend);
    assert(f.effectiveOrder(wing)==Order::Follow && f.effectiveOrder(miner)==Order::Defend);
    f.issue(Order::Auto);
    assert(f.effectiveOrder(escort)==Order::Follow && f.effectiveOrder(miner)==Order::Mine);
}

static void autonomousMining(Faction faction, const std::vector<int>& expected) {
    Flight f=roleFlight(faction);
    f.currents.resize(2);
    const auto& miner=f.wings[2];
    int waves=0, total=0, completions=0;
    std::vector<int> yields;
    // The lead ship circles near the rift. Only the miner can reach the two tears.
    for (int i=0;i<60*40;++i) {
        f.enemies.clear();
        f.update(1.f/60,{flight::tightTurnRate});
        assert(!f.harvesting() && separation(f,f.wings[0])<300 && separation(f,f.wings[1])<300);
        if (f.enemies.size()>=2) ++waves;
        for (const auto& event : f.events) {
            if (event.type==Effect::Complete) ++completions;
            if (event.type!=Effect::Harvest) continue;
            assert(event.berth==miner.berth);
            assert(std::hypot(event.pos.x-miner.ship.pos.x,event.pos.y-miner.ship.pos.y)<=currentRadius);
            total+=event.amount;
            yields.push_back(event.amount);
        }
        assert(f.aether==total && f.progress==std::min(aetherGoal,total));
        assert(int(yields.size())+f.currents[0].left+f.currents[1].left==2*pullsPerTear);
    }
    assert(yields==expected && waves==2 && completions==1 && f.complete());
    assert(!f.harvesting(miner) && !miner.channel && separation(f,miner)<300);
}

static void miningOrders() {
    // On a rescue contract, a direct Mine order sends even the uncrewed
    // escort to collect cargo but cannot complete the rescue objective.
    Flight remote=roleFlight(Faction::Relay,0);
    remote.issue(Order::Mine);
    remote.update(.01f,{});
    const auto& first=remote.wings[0];
    const auto& second=remote.wings[2];
    assert(first.tear>=0 && second.tear>=0 && first.tear!=second.tear);
    bool firstPaid=false, secondPaid=false;
    for (int i=0;i<60*18 && !(firstPaid && secondPaid);++i) {
        remote.enemies.clear();
        remote.update(1.f/60,{flight::tightTurnRate});
        assert(separation(remote,remote.wings[1])<300);
        for (const auto& event : remote.events) if (event.type==Effect::Harvest) {
            assert(event.berth==first.berth || event.berth==second.berth);
            firstPaid |= event.berth==first.berth;
            secondPaid |= event.berth==second.berth;
        }
    }
    assert(firstPaid && secondPaid && remote.aether>=2*minAetherYield && !remote.progress);

    Flight f=roleFlight(Faction::Relay);
    auto& escort=f.wings[0];
    auto& wing=f.wings[1];
    auto& miner=f.wings[2];
    f.currents={{{1400,1300},1}};
    const auto site=f.currents[0].pos;
    auto circle=[&](int ticks) {
        for (int i=0;i<ticks;++i) f.update(.01f,{flight::tightTurnRate});
    };
    for (auto& ship : f.wings) ship.ship.pos=site;
    f.issue(Order::Mine);
    circle(35);
    assert(f.harvesting(escort) && f.harvesting(miner) && !f.harvesting(wing));
    assert(!f.aether && std::abs(escort.channel-.5f)<.01f);
    f.issue(Order::Follow);
    circle(1);
    assert(!escort.channel && !miner.channel && !f.harvesting(escort) && !f.harvesting(miner));
    // Everyone races for the last pull. The cancelled half-pulls must not carry over.
    f.player.pos=escort.ship.pos=miner.ship.pos=site;
    f.issue(Order::Mine);
    circle(65);
    assert(!f.aether && f.harvesting() && f.harvesting(escort) && f.harvesting(miner));
    circle(5);
    assert(f.aether>=minAetherYield && f.aether<=maxAetherYield && f.currents[0].left==0);
    assert(std::count_if(f.events.begin(),f.events.end(),[](Event e){return e.type==Effect::Harvest;})==1);
    circle(5);
    assert(!f.channel && !escort.channel && !miner.channel && !f.harvesting(miner));

    Flight loss=roleFlight(Faction::Foundry);
    auto& lost=loss.wings[2];
    lost.ship.pos=loss.currents[0].pos;
    loss.update(.25f,{});
    assert(lost.channel>0 && loss.harvesting(lost));
    loss.bolts.emplace_back(lost.ship.pos,Vector2{1,0},200,Vector2{2,4},lost.ship.hp,200,true);
    for (int i=0;i<4;++i) loss.update(.25f,{});
    assert(lost.pod && !lost.channel && !loss.harvesting(lost));
    assert(!loss.aether && loss.currents[0].left==pullsPerTear);
}

static void miningLaser(Faction faction,int expected) {
    Flight f=roleFlight(faction,1,Module::Mining);
    auto& miner=f.wings[2];
    const Vector2 site{1400,1300};
    f.currents={{site,1}};
    f.player.pos={1400,1245};
    miner.ship.pos={1400,1355};
    for (int i=0;i<44;++i) f.update(.01f,{flight::tightTurnRate});
    assert(!f.aether && f.channel<.64f && miner.channel>.97f);
    f.update(.01f,{flight::tightTurnRate});
    assert(f.aether==expected && !f.currents[0].left && !miner.channel && !f.channel);
    assert(eventCount(f,Effect::Harvest)==1);
    for (const auto& e:f.events) if (e.type==Effect::Harvest) assert(e.berth==miner.berth);
}

static void wingIntercept() {
    Flight f;
    f.start(mineContract,73,{},Faction::Relay,0,{{{},1,1,0,0}});
    enterSector(f);
    auto& wing = f.wings.front().ship;
    f.player.pos = {840,920};
    wing.pos = {840,1000};
    wing.charge = 1;
    // This fighter is directly ahead, flying across the nose toward extractor A.
    Enemy crossing{};
    crossing.fighter = true;
    crossing.hp = 7;
    crossing.objective = 0;
    crossing.pos = {mine::sites[0].x,wing.pos.y};
    // Keep the crossing trajectory straight instead of letting a nearby
    // fighter turn in towards its target during the intercept test.
    crossing.pilot.playstyle=EnemyPlaystyle::FIRING_RUN;
    crossing.pilot.commitTimer=1;
    crossing.pilot.direction=crossing.pilot.runHeading=180;
    crossing.pilot.velocity = {0,flight::sootMoth.speed*.85f*1.1f*WORLD_TRAVEL_SPEED_SCALE};
    f.enemies = {crossing};
    f.update(1.f/120,{});
    assert(f.bolts.empty());
    for (int i=0; i<30 && f.bolts.empty(); ++i) f.update(1.f/120,{});
    assert(f.bolts.size()==2 && wing.dir.y>.19f);
    for (const auto& bolt : f.bolts)
        assert(bolt.direction.x==wing.dir.x && bolt.direction.y==wing.dir.y);
    for (int i=0; i<60 && !f.kills; ++i) f.update(1.f/120,{});
    assert(f.kills==1);
}

static void fullFlight(Faction faction) {
    Flight f;
    f.start(0,73,{},faction,0,{{{},1,1,0,1},{{},2,2},{{},3,0,2,2}});
    auto checkFormation = [&] {
        assert(f.wings.size()==3 && f.liveWings()==3);
        assert(f.wings[0].ship.pos.y>f.player.pos.y && f.wings[1].ship.pos.y<f.player.pos.y);
        assert(f.wings[2].ship.pos.x<f.wings[0].ship.pos.x);
        for (const auto& wing : f.wings)
            assert(wing.ship.hp==craftFor(faction,wing.craft).hull+10*wing.training);
    };
    checkFormation();
    enterSector(f);
    checkFormation();
    f.enemies.clear();
    f.player.pos = {1000,1300};
    f.update(.01f,{});
    f.issue(Order::Attack);
    // Each escort has a separate firing lane, including the uncrewed ship.
    for (auto& wing : f.wings) {
        wing.ship.pos = {1300,600.f*wing.berth};
        wing.ship.dir = {1,0};
        wing.ship.charge = 1;
        f.enemies.push_back({{1480,wing.ship.pos.y},true,100});
    }
    f.update(.005f,{});
    for (const auto& wing : f.wings) {
        const auto& craft = craftFor(faction,wing.craft);
        int shots = 0;
        for (const auto& bolt : f.bolts) {
            if (std::abs(bolt.position.y-wing.ship.pos.y)>hull::fighterSize*.5f) continue;
            assert(bolt.speed==craft.stats.shotSpeed && bolt.damage==craft.stats.power+2*wing.training);
            ++shots;
        }
        assert(shots==(craft.id==blackDraft.id ? 3 : 2));
    }
    f.enemies.clear();
    f.bolts.clear();
    auto& first = f.wings[0];
    auto& automatic = f.wings[1];
    auto& last = f.wings[2];
    // Surviving ships still take orders when the first escort goes down.
    first.ship.hp = 1;
    f.enemies = {{first.ship.pos,false,20}};
    f.update(.005f,{});
    assert(first.pod && f.liveWings()==2 && !f.failed);
    f.issue(Order::Defend);
    assert(f.order==Order::Defend);
    // One explosion destroys two hulls. Only the second pilot leaves a pod.
    automatic.ship.pos = {2500,1200};
    last.ship.pos = {2500,1400};
    automatic.ship.hp = last.ship.hp = 10;
    f.enemies = {{{2500,1300},true,18,1}};
    f.update(.005f,{});
    assert(f.liveWings()==0 && !f.failed && first.pod && last.pod && !automatic.pod);
    f.player.pos = last.ship.pos;
    f.update(.005f,{});
    assert(last.rescued && !last.pod && first.pod && !first.rescued);
    f.player.pos = first.ship.pos;
    f.update(.005f,{});
    assert(first.rescued && !first.pod && !automatic.rescued && !f.liveWings());
}

static void creatureContact() {
    Flight f;
    f.start(0,1,{},Faction::Relay,0,{});
    enterSector(f);
    f.enemies = {{{800, 1300}, true, 18}};
    // The inner bolt grazes the volatile core. The outer bolt clears it.
    for (float y : {1312.f, 1318.f})
        f.bolts.emplace_back(Vector2{797, y}, Vector2{1, 0}, 600, Vector2{4.8f, 12}, 10, 640);
    f.update(.005f, {});
    assert(f.enemies.size() == 1 && f.enemies[0].hp == 8);
    assert(f.bolts.size() == 1 && f.bolts[0].position.y == 1318);

    for (bool skull : {false,true}) {
        f.start(0,1,{},Faction::Relay,0,{});
        enterSector(f);
        f.enemies = {{{800,1300},false,32}};
        f.enemies[0].skullHusk = skull;
        // Sweep past both hands and through the open gap between the arms.
        for (float x : {794.f,800.f,806.f})
            f.bolts.emplace_back(Vector2{x,1274},Vector2{0,1},1500,Vector2{.3f,2},10,640);
        f.update(.008f,{});
        assert(f.enemies.size()==1 && f.enemies[0].hp==12);
        assert(f.bolts.size()==1 && f.bolts[0].position.x==800);

        f.start(0,1,{},Faction::Relay,0,{});
        enterSector(f);
        const Vector2 start{f.player.pos.x+65,f.player.pos.y};
        f.enemies = {{start,false,32}};
        f.enemies[0].skullHusk = skull;
        f.update(.01f,{});
        assert(f.player.hp==f.player.maxHp);
        assert(f.enemies[0].pos.x<start.x && f.enemies[0].creatureFacing.x<-.99f);
        f.update(.10f,{});
        assert(f.player.hp==f.player.maxHp-6);
        assert(f.enemies.size()==1 && f.enemies[0].hp==32);
        assert(Vector2Distance(f.enemies[0].pos,start)<13);
        f.update(.01f,{});
        assert(f.player.hp==f.player.maxHp-6 && f.enemies.size()==1);
        for (int i=0; i<5; ++i) f.update(.25f,{0,false,true});
        assert(f.player.hp==f.player.maxHp-12 && f.enemies.size()==1);
    }

    f.start(0,1,{},Faction::Relay,0,{});
    enterSector(f);
    f.player.pos = {1600,1300};
    Enemy fighter{{1295,1300},false,100};
    fighter.fighter = true;
    f.enemies = {{{1350,1300},false,32},fighter};
    f.update(.01f,{});
    assert(f.enemies[0].creatureFacing.x<-.99f);
    assert(f.enemies[1].hp==100);
    f.enemies[1].pos = {1336,1300};
    f.update(.01f,{});
    assert(f.enemies[1].hp==94 && f.player.hp==f.player.maxHp);
    assert(f.enemies.size()==2 && f.enemies[0].hp==32);
    assert(f.kills==0);

}

static void rollTest(int side, int hz) {
    Flight f;
    f.start(0,1,{},Faction::Relay,0,{});
    enterSector(f);
    f.enemies.clear();
    const float dt = 1.f/hz;
    f.update(dt,{0,false,false,side});
    for (int frame=1; frame<hz/2; ++frame) {
        assert(f.roll.remaining>0);
        f.update(dt,{});
    }
    assert(f.roll.remaining==0 && std::abs(f.roll.cooldown-.5f)<.00001f);
    assert(std::abs((1.f-f.boost)*f.boostCapacity()-flight::Roll::cost)<.01f && f.bolts.size()==2);
    assert(std::abs(f.player.pos.x-f.rift.x-90)<.02f);
    assert(std::abs(f.player.pos.y-f.rift.y-side*90)<.02f && f.heading==90);
    // Neither wing roll can restart before one second.
    for (int frame=hz/2; frame<hz; ++frame) {
        f.update(dt,{0,false,false,frame%2 ? -side : side});
        assert(f.roll.remaining==0);
    }
    assert(f.boost==1 && f.roll.cooldown==0);
    f.update(dt,{0,false,false,-side});
    assert(f.roll.remaining>0 && f.roll.velocity.y*side<0);
}

static void stickManoeuvres(int hz) {
    for (bool rear : {false,true}) {
        Flight f;
        f.start(0,1,{},Faction::Foundry,0,{});
        enterSector(f);
        f.enemies.clear();
        f.player.pos={1100,800};
        f.heading=135;
        f.player.dir=flight::forward(f.heading);
        const float dt=1.f/hz;
        f.update(dt,{0,true}); // Enter the manoeuvre at boosted speed.
        const auto start=f.player.pos;
        const float speed=Vector2Length(f.player.velocity);
        const float fuel=f.boost*f.boostCapacity();
        Input input{120,true};
        const auto direction=flight::forward(rear?315.f:225.f);
        input.dodge=direction;
        for (int i=0;i<hz/2;++i) {
            f.update(dt,input);
            input.dodge={};
            assert(!f.boosting);
        }
        assert(std::abs(fuel-f.boost*f.boostCapacity()-flight::Roll::cost)<.02f);
        assert(!f.roll.remaining && std::abs(f.roll.cooldown-.5f)<.0001f);
        const float distance=rear ? speed*(2*flight::Roll::duration/3-flight::Roll::apex)
                                  : flight::Roll::distance;
        assert(Vector2Distance(f.player.pos,Vector2Add(start,Vector2Scale(direction,distance)))<.03f);
        assert(std::abs(f.heading-(rear?315.f:195.f))<.01f);
        // A rejected flick must not be retried during later slices of the same frame.
        f.roll.cooldown=.005f;
        input.dodge=direction;
        f.update(.05f,input);
        assert(!f.roll.remaining && f.boosting);
    }
}

static void swapRoles(Faction faction) {
    assert(squadron(faction,true).lead.id==(faction == Faction::Foundry ? 2 : 5));
    assert(squadron(faction,true).wing.id==(faction == Faction::Foundry ? 6 : 0));
    const auto& lead = faction == Faction::Foundry ? flight::sootMoth : flight::courier;
    const auto& escort = faction == Faction::Foundry ? flight::blackDraft : flight::kestrel;
    Flight f;
    for (bool boost : {false,true}) {
        f.start(0,1,{2,1},faction,1,{{{},1,0,0,3}});
        assert(f.player.hp == 115 && f.wings[0].ship.hp == (faction == Faction::Foundry ? 150 : 130));
        const float speed = lead.speed * WORLD_TRAVEL_SPEED_SCALE * (boost ? lead.boost : 1.f);
        auto checkSpeed = [&] {
            const float start = f.player.pos.x;
            f.update(.1f,{0,boost});
            assert(std::abs(f.player.pos.x - start - speed*.1f)<.001f);
            assert(std::abs(f.boost - (boost ? 1.f-12.f/lead.capacity : 1.f))<.001f);
        };
        checkSpeed();
        enterSector(f);
        f.enemies.clear();
        checkSpeed();
    }
    f.start(0,1,{0,1},faction,1,{{{},1,0,0,3}});
    enterSector(f);
    f.enemies = {{{f.wings[0].ship.pos.x,f.wings[0].ship.pos.y+280},false,100}};
    f.update(.25f,{});
    assert(f.bolts.size()==(faction == Faction::Foundry ? 2u : 4u));
    for (const auto& bolt : f.bolts)
        assert(bolt.speed==lead.shotSpeed && bolt.damage==lead.power+3);
    f.update(.25f,{});
    int wingBolts=0;
    for (const auto& bolt : f.bolts) {
        if (bolt.speed==escort.shotSpeed) {
            assert(bolt.damage==escort.power+6);
            ++wingBolts;
        }
    }
    assert(wingBolts==(faction == Faction::Foundry ? 3 : 2));
    // The next deployment can switch back, even after a solo mission.
    f.start(0,1,{},faction,1,{});
    enterSector(f);
    assert(f.player.hp==75 && f.wings.empty());
    assert(f.rack.capacity==1 && f.rack.ammo==1);
    Input drop{};
    drop.bomb = true;
    f.update(.1f,drop);
    f.update(.1f,drop);
    assert(f.rack.ammo==0 && f.rack.active.size()==1);
    f.start(0,1,{},faction,0,{{{},1,1,0,0}});
    assert(f.player.hp==(faction == Faction::Foundry ? 120 : 100) && f.wings[0].ship.hp==75);
    assert(f.rack.capacity==2 && f.rack.ammo==2 && f.rack.active.empty());
}

static void assignedShips(Faction faction) {
    Flight f;
    // A lead ship's upgrades never transfer to another copy of the same model.
    for (int lead=0; lead<craftCountFor(faction); ++lead) {
        for (int wing=0; wing<craftCountFor(faction); ++wing) {
            for (int pilot=0; pilot<pilotCount; ++pilot) {
                const auto& recruit = pilotFor(faction,pilot);
                const auto& playerShip = craftFor(faction,lead);
                const auto& wingShip = craftFor(faction,wing);
                f.start(0,73,{1,1},faction,lead,{{{},1,wing,pilot,recruit.level}});
                assert(f.wings.size()==1 && f.wings[0].pilotId==pilot);
                assert(&f.leadCraft()==&playerShip && &craftFor(f.factionId(),f.wings[0].craft)==&wingShip);
                assert(f.player.hp==playerShip.hull+20 && f.wings[0].ship.hp==wingShip.hull+10*recruit.level);
                assert(f.rack.ammo==playerShip.bombs && f.wings[0].rack.ammo==wingShip.bombs);
                enterSector(f);
                // Compare one volley per ship, independent of each model's cooldown.
                f.bolts.clear();
                f.player.charge=playerShip.stats.cooldown;
                f.wings[0].ship.charge=wingShip.stats.cooldown;
                f.wings[0].ship.dir={0,1};
                f.enemies = {{{f.wings[0].ship.pos.x,f.wings[0].ship.pos.y+280},false,100}};
                f.update(1.f/120,{});
                int escortBolts = 0, playerBolts = 0;
                for (const auto& bolt : f.bolts) {
                    const bool allied = bolt.direction.y > .5f;
                    const auto& craft = allied ? wingShip : playerShip;
                    const auto& body = allied ? f.wings[0].ship : f.player;
                    const hull::Pose pose(craft.id,body.pos,body.dir);
                    const int gun=allied ? escortBolts++ : playerBolts++;
                    assert(gun<pose.guns() && Vector2Distance(bolt.position,pose.muzzle(gun))<.001f);
                    assert(bolt.speed==craft.stats.shotSpeed);
                    assert(bolt.damage==craft.stats.power+(allied ? recruit.level*2 : 3));
                }
                assert(escortBolts==(wingShip.id==blackDraft.id ? 3 : 2));
                assert(int(f.bolts.size())-escortBolts==(playerShip.id==blackDraft.id ? 3 : 2));
            }
        }
    }
    f.start(0,73,{},faction,craftCountFor(faction)-1,{});
    assert(f.wings.empty() && f.rack.capacity==4);
    assert(f.leadCraft().id==(faction==Faction::Outcasts ? rook.id : faction==Faction::Relay ? 1 : 3));
}

static void fittedLasers(Faction faction) {
    for (int index=0;index<craftCountFor(faction);++index) {
        const auto& craft=craftFor(faction,index);
        const ShipUpgrades refit{1,2};
        const Loadout laser{Module::Laser};
        Escort wing{{},1,index,0,3};
        wing.upgrades=refit;
        wing.loadout=laser;
        Flight f;
        f.start(0,73,refit,faction,index,{wing},{},laser);
        enterSector(f);
        auto& escort=f.wings.front().ship;
        f.player.charge=escort.charge=craft.stats.cooldown;
        escort.dir={0,1};
        f.enemies={{{escort.pos.x,escort.pos.y+280},false,100}};
        f.roll.remaining=flight::Roll::duration*.5f;
        f.update(1.f/120,{});
        for (bool lead : {true,false}) {
            const auto& ship=lead ? f.player : escort;
            const hull::Pose body(craft.id,ship.pos,ship.dir,lead ? f.roll : f.wings.front().roll);
            const int training=lead ? 0 : 3;
            const auto predicted=resolveLoadout(craft,refit,laser,training);
            const int base=body.guns()*refit.power(craft,training);
            assert(predicted.spare==craft.baseReactor()-1 && !predicted.shield &&
                   predicted.extraDamage==int(std::round(base*.2)));
            int count=0, total=0;
            for (const auto& bolt : f.bolts) {
                if ((bolt.direction.y>.5f)==lead) continue;
                if (count==body.guns()) {
                    assert(Vector2Distance(bolt.position,laserMuzzle(body))<.001f);
                    assert(bolt.damage==predicted.extraDamage);
                }
                ++count;
                total+=bolt.damage;
            }
            assert(count==body.guns()+1 && total==predicted.volley);
        }
    }
}

static void repairDrones() {
    for (int hz : {30,60,120}) {
        Escort wing{{},1,1,0};
        wing.loadout={Module::Drones,Module::Shield,Module::Drones};
        Flight f;
        f.start(2,37,{},Faction::Relay,0,{wing},{},{Module::Laser,Module::Tractor,Module::Shield,Module::Drones});
        enterSector(f);
        f.enemies.clear();
        auto& lead=f.player;
        auto& escort=f.wings.front().ship;
        assert(lead.systems.extraDamage && lead.systems.shield==25 && lead.systems.tractorReach()==tractorRange);
        assert(lead.systems.droneTime==0 && escort.systems.droneTime==0);
        lead.hp-=5;
        escort.hp-=12;
        const int ticks=int(ShipSystems::repairSeconds*hz);
        for (int i=1;i<ticks;++i) f.update(1.f/hz,{});
        assert(lead.hp==lead.maxHp-5 && escort.hp==escort.maxHp-12);
        f.update(1.f/hz,{});
        assert(lead.hp==lead.maxHp-1 && escort.hp==escort.maxHp-4);
        assert(lead.systems.repairFlash>0 && escort.systems.repairFlash>0);
        escort.hp=0;
        for (int i=0;i<ticks;++i) {
            f.enemies.clear();
            f.update(1.f/hz,{});
        }
        assert(lead.hp==lead.maxHp && !escort.hp);
        f.start(0,37,{},Faction::Relay,0,{});
        assert(!f.player.systems.droneKits && !f.player.systems.repairFlash);
    }
}

static void stackedUtilities() {
    Flight f;
    f.start(1,44,{0,0,0,0,0,3},Faction::Relay,0,{},{},
            {Module::Tractor,Module::Salvage,Module::Tractor,Module::Mining});
    enterSector(f);
    f.enemies.clear();
    const auto pos=f.currents.front().pos;
    f.player.pos=pos;
    f.scrapDrops={{{pos.x+220,pos.y},20},{{pos.x-260,pos.y},20}};
    f.update(.005f,{});
    assert(f.scrap==25 && f.scrapDrops.size()==1 && f.player.systems.tractorReach()==240);
    assert(f.channel>0 && std::abs(f.channel-.005f/miningSeconds)<.0001f);
}

static void shipShields() {
    const Loadout shield{Module::None,Module::Shield};
    Escort wing{{},1,0,0};
    wing.loadout=shield;
    Flight f;
    f.start(2,37,{},Faction::Foundry,0,{wing},{},shield);
    enterSector(f);
    f.enemies.clear();
    auto& lead=f.player;
    auto& escort=f.wings.front().ship;
    assert(lead.systems.shield==25 && escort.systems.shield==25);
    auto hit=[&](Ship& ship,int damage) {
        f.bolts.emplace_back(ship.pos,Vector2{1,0},200,Vector2{2,4},damage,200,true);
        f.update(.005f,{});
    };
    hit(escort,12);
    assert(escort.systems.shield==13 && escort.hp==escort.maxHp && lead.systems.shield==25);
    assert(std::any_of(f.events.begin(),f.events.end(),[](const auto& e) {
        return e.type==Effect::Damage && e.berth==1 && e.amount==0 && e.absorbed==12;
    }));
    hit(lead,34);
    assert(!lead.systems.shield && lead.hp==lead.maxHp-9 && escort.systems.shield==13);
    // Fly clear of the arrival rift. Take another hit mid-recharge.
    for (int i=0;i<20;++i) f.update(.25f,{});
    assert(!lead.systems.shield && escort.systems.shield==13);
    for (int i=0;i<4;++i) f.update(.25f,{});
    assert(lead.systems.shield==ShipSystems::hpPerSecond);
    hit(lead,1);
    assert(lead.systems.rechargeDelay>4.9f);
    auto systems=lead.systems;
    systems.update(4.5f);
    assert(systems.shield==lead.systems.shield);
    systems.update(30);
    assert(systems.shield==25);
    f.start(2,37,{},Faction::Foundry,0,{{{},1,0,0}});
    assert(!f.player.systems.shield && !f.wings.front().ship.systems.maxShield);
}

static void maximumUpgrades(Faction faction) {
    const bool foundry = faction==Faction::Foundry;
    const int top = foundry ? 4 : 3;
    for (System system : {System::Hull,System::Engine,System::Bombs})
        assert(maxUpgradeLevel(faction,system)==top);
    const int electronics = faction==Faction::Relay ? 4 : 3;
    assert(maxUpgradeLevel(faction,System::Weapon)==electronics && maxUpgradeLevel(faction,System::Radar)==electronics);
    ShipUpgrades fittedElectronics{0,electronics,0,0,electronics};
    assert(fittedElectronics.valid(faction));
    assert(fittedElectronics.sweepSeconds()==5.f-.75f*electronics);
    assert(fittedElectronics.detectionBonus()==75.f*electronics);
    assert(fittedElectronics.power(craftFor(faction,0))==craftFor(faction,0).stats.power+3*electronics);
    const ShipUpgrades fitted{top,0,top,top,0};
    for (int model=0; model<craftCountFor(faction); ++model) {
        const auto& craft = craftFor(faction,model);
        for (bool fitLead : {false,true}) {
            // Two copies of the same hull. Fit one and keep the other at stock.
            Flight f;
            Escort escort{{},1,model,0};
            if (!fitLead) escort.upgrades=fitted;
            f.start(0,73,fitLead ? fitted : ShipUpgrades{},faction,model,{escort});
            assert(f.boostCapacity()==craft.stats.capacity*(fitLead && foundry ? 1.2f : 1.f));
            auto& wing = f.wings.front();
            auto check = [&](const campaign::Ship& ship,const bomb::Rack& rack,float reserve,bool upgraded,bool boost) {
                const int hp = craft.hull+(upgraded ? (foundry ? 80 : 60) : 0);
                assert(ship.hp==hp && ship.maxHp==hp);
                assert(rack.ammo==craft.bombs+(upgraded ? top : 0) && rack.capacity==rack.ammo);
                const float scale = upgraded ? (foundry ? 1.27f : 1.24f) : 1.f;
                const float speed = craft.stats.speed*WORLD_TRAVEL_SPEED_SCALE*scale*(boost ? craft.stats.boost : 1.f);
                assert(std::abs(ship.velocity.x-speed)<.001f);
                const float capacity = craft.stats.capacity*(upgraded && foundry ? 1.2f : 1.f);
                assert(std::abs(reserve-(boost ? 1.f-12.f/capacity : 1.f))<.0001f);
            };
            // Fly along the escort's normal lane, then place it far enough back
            // to boost to catch the leader without turning or braking.
            for (bool boost : {false,true}) {
                wing.ship.pos={f.player.pos.x-(boost ? 350.f : 100.f),f.player.pos.y+95};
                f.update(.1f,{0,boost});
                assert(f.boosting==boost && wing.input.boost==boost);
                check(f.player,f.rack,f.boost,fitLead,boost);
                check(wing.ship,wing.rack,wing.boost,!fitLead,boost);
            }
        }
    }
}

static void independentUpgrades(Faction faction) {
    const auto& craft = craftFor(faction,0);
    for (Role role : {Role::Escort,Role::Wing}) {
        for (int level : {0,1}) {
            Escort escort{{},1,0,0,2};
            escort.role = role;
            escort.upgrades = {2,1,1,2,level};
            Flight f;
            f.start(0,73,{1,2,3,1,3},faction,0,{escort});
            enterSector(f);
            auto& wing = f.wings[0];
            assert(f.player.hp==craft.hull+20 && wing.ship.hp==craft.hull+40+20);
            assert(f.rack.ammo==craft.bombs+1 && wing.rack.ammo==craft.bombs+2);
            f.player.pos = {1200,1000};
            wing.ship.pos = {1200,1080};
            f.player.charge = wing.ship.charge = 1;
            // Just outside each role's normal reach. Only the upgraded radar
            // should let the escort see the target and open fire.
            f.enemies = {{{role==Role::Wing ? 1480.f : 1600.f,1080},true,100}};
            f.update(.005f,{});
            const float speed = craft.stats.speed*WORLD_TRAVEL_SPEED_SCALE;
            assert(std::abs(f.player.velocity.x-speed*1.24f)<.001f);
            if (level) assert(std::abs(wing.ship.velocity.x-speed*1.08f)<.001f);
            const int count = craft.id==blackDraft.id ? 3 : 2;
            assert(int(f.bolts.size())==count*(1+level));
            for (const auto& bolt : f.bolts) {
                const bool allied = bolt.position.y>1040;
                assert(bolt.damage==craft.stats.power+(allied ? 3+4 : 6));
            }
            assert(wing.rack.active.empty());
        }
    }
}

static void friendlyHullContacts(Faction faction) {
    Flight f;
    f.start(0,73,{},faction,0,{{{},1,1,0},{{},2,0,1},{{},3,2,2}});
    auto& first = f.wings[0].ship;
    auto& second = f.wings[1].ship;
    auto& third = f.wings[2].ship;
    auto lineUp = [&] {
        first.pos = Vector2Add(f.player.pos,{38,0});
        first.dir = {-1,0};
        second.pos = {1800,1100};
        second.dir = {1,0};
        third.pos = {1838,1100};
        third.dir = {-1,0};
    };
    // Identical head-on encounters are harmless on the way to the rift.
    lineUp();
    f.update(.005f,{});
    for (auto* ship : {&f.player,&first,&second,&third}) assert(ship->hp==ship->maxHp);
    enterSector(f);
    f.enemies.clear();
    // Glancing along the same heading separates the hulls without damage.
    first.pos = Vector2Add(f.player.pos,{0,47});
    f.update(.005f,{});
    assert(f.player.hp==f.player.maxHp && first.hp==first.maxHp);
    first.pos.y += 100;
    f.update(.005f,{});
    lineUp();
    f.update(.005f,{});
    auto checkPair = [&](const campaign::Ship& a, const campaign::Ship& b, int aCraft, int bCraft) {
        const auto normal = Vector2Normalize(Vector2Subtract(a.pos,b.pos));
        const float speed = ContactClosingSpeed(a.velocity,b.velocity,normal);
        assert(speed>100 && a.hit>0 && b.hit>0);
        assert(a.hp==a.maxHp-int(std::round(HullDamage(speed,craftFor(faction,bCraft).stats.power))));
        assert(b.hp==b.maxHp-int(std::round(HullDamage(speed,craftFor(faction,aCraft).stats.power))));
    };
    checkPair(f.player,first,0,1);
    checkPair(second,third,0,2);
    assert(std::count_if(f.events.begin(),f.events.end(),[](const Event& e) {
        return e.type==Effect::Damage && e.source==DamageSource::FriendlyRam;
    })==4);
    assert(!f.failed && !f.kills);

    // A sustained contact cannot tick damage, even with hit protection gone.
    const int hull = f.player.hp;
    for (auto* ship : {&f.player,&first,&second,&third}) {
        ship->hit = ship->impactCooldown = 0;
        ship->recoil = {};
    }
    lineUp();
    f.update(.005f,{});
    assert(f.player.hp==hull && !first.hit && !second.hit && !third.hit);
    // Separate, then ram again. Friendly casualties go through normal flight failure.
    first.pos.x += 100;
    third.pos.x += 100;
    f.update(.005f,{});
    lineUp();
    f.player.hp = 1;
    f.update(.005f,{});
    assert(f.failed && !f.player.hp && !f.kills);
}

static void friendlyBlasts(Faction faction) {
    for (bool escortDrop : {false,true}) {
        Flight f;
        f.start(0,73,{},faction,0,{{{},1,1,0},{{},2,0,1},{{},3,2,2}});
        enterSector(f);
        f.enemies.clear();
        auto& near = f.wings[0];
        auto& edge = f.wings[1].ship;
        auto& clear = f.wings[2].ship;
        f.player.pos = {1200,1300};
        near.ship.pos = Vector2Add(f.player.pos,{90,0});
        edge.pos = Vector2Add(f.player.pos,{0,bomb::blastRadius});
        clear.pos = Vector2Add(f.player.pos,{0,-250});
        near.ship.hp = int(bomb::selfDamage);
        f.player.hit = near.ship.hit = .3f;
        auto& rack = escortDrop ? near.rack : f.rack;
        rack.active.push_back({f.player.pos,bomb::fuse});
        f.update(.005f,{});
        assert(rack.active.empty() && f.player.hp==f.player.maxHp-bomb::selfDamage);
        assert(!near.ship.hp && near.pod && !near.rescued && !f.kills);
        assert(edge.hp<edge.maxHp && edge.hp>edge.maxHp-bomb::selfDamage);
        assert(clear.hp==clear.maxHp && !f.failed);
        assert(std::any_of(f.events.begin(),f.events.end(),[](const Event& e) {
            return e.type==Effect::BombBlast && e.source==DamageSource::SquadronBomb;
        }));
        assert(std::count_if(f.events.begin(),f.events.end(),[](const Event& e) {
            return e.type==Effect::Damage && e.source==DamageSource::SquadronBomb;
        })==3);
    }
}

static void rivalBlasts(Faction faction) {
    Flight f;
    f.start(2,73,{},faction,0,{});
    enterSector(f);
    f.player.pos = f.beacon;
    const auto drop = Vector2Add(f.beacon,{350,0});
    Enemy fighter = f.enemies.front();
    fighter.pos = drop;
    fighter.hp = fighter.maxHp = 25;
    f.enemies = {fighter,fighter,fighter,fighter};
    f.enemies[1].pos.y += bomb::blastRadius;
    f.enemies[2].pos.y -= 240;
    f.enemies[3].pos.x -= 80;
    f.enemies[3].hp = 10;
    f.enemies.push_back({{drop.x,drop.y-75},false,32});
    f.hostileBombs.active.push_back({drop,bomb::armTime});
    f.update(.005f,{});
    assert(f.hostileBombs.active.size()==1); // Friendly hulls don't trip the charge.
    f.hostileBombs.active.front().age = bomb::fuse;
    f.update(.005f,{});
    assert(f.hostileBombs.active.empty() && f.enemies.size()==4);
    assert(std::any_of(f.events.begin(),f.events.end(),[](const Event& e) {
        return e.type==Effect::BombBlast && e.source==DamageSource::EnemyBomb;
    }));
    assert(f.enemies[0].hp==25-bomb::selfDamage && f.enemies[0].pilot.hitFlashTimer>0);
    assert(f.enemies[1].hp>f.enemies[0].hp && f.enemies[1].hp<25);
    assert(f.enemies[2].hp==25 && f.enemies[3].hp==32-bomb::selfDamage);
    assert(eventCount(f,Effect::ShipDestroyed)==1 && !f.kills && !f.progress);
    assert(std::none_of(f.events.begin(),f.events.end(),[](const Event& e) { return e.kill!=rift::Kill::None; }));
    assert(f.scrapDrops.size()==1 && !f.supplies.empty());
    // Player bombs still trigger on the surviving pilot and earn patrol credit.
    f.rack.active.push_back({drop,bomb::armTime});
    f.update(.005f,{});
    assert(f.rack.active.empty() && f.kills>=2 && f.progress==f.kills);
}

static void defensiveBombs() {
    bomb::Field field;
    bomb::Bay pilot;
    const Vector2 east{1,0}, drop{500,300}, behind{400,300};
    auto attempt = [&](Vector2 pos, Vector2 velocity) {
        return pilot.tryDrop(field,drop,east,pos,velocity,24);
    };
    assert(!attempt({600,300},{-180,0})); // Head-on.
    assert(!attempt({100,300},{240,0}));  // Still out of range.
    assert(!attempt(behind,{180,150}));   // Will pass wide.
    assert(!attempt({250,300},{20,0}));   // Cannot arrive before the fuse expires.
    assert(!attempt({460,300},{360,0}));  // Already clear when the charge arms.
    assert(attempt(behind,{180,0}) && pilot.ammo==1);
    bomb::Bay second;
    assert(!second.tryDrop(field,{505,300},east,behind,{180,0},24));
    assert(second.ammo==2 && field.active.size()==1);
    field.active.clear();
    pilot.tick(.5f);
    assert(!attempt(behind,{180,0})); // A fast detonation doesn't bypass the cooldown.
    pilot.tick(bomb::fuse);
    assert(attempt(behind,{180,0}) && !pilot.ammo);
    field.active.clear();
    pilot.tick(bomb::fuse);
    assert(!attempt(behind,{180,0}));
    // A ship crossing from the side can hit the trigger or be caught at
    // the fuse even if its predicted path just misses the trigger circle.
    assert(bomb::OnBlastCourse(drop,east,{500,50},{0,200},24));
    assert(bomb::OnBlastCourse(drop,east,{570,50},{0,125},24));
}

static void escortBombs() {
    for (int level : {0,1,3}) {
        Escort escort{{},1,1,0};
        escort.upgrades.bombs = level;
        Flight f;
        f.start(0,73,{},Faction::Relay,0,{escort});
        enterSector(f);
        auto& wing = f.wings[0];
        assert(wing.rack.ammo==1+level && wing.rack.capacity==1+level);
        const Vector2 drop{800,1400};
        wing.ship.pos = drop;
        f.player.pos = {drop.x+250,drop.y};
        f.enemies = {{{drop.x-60,drop.y},false,32}};
        f.update(.2f,{});
        // Stock and upgraded pilots both use the defensive bay. Each level
        // leaves one more charge after the first drop.
        assert(wing.rack.active.size()==1 && wing.rack.ammo==level);
        assert(f.rack.active.empty() && f.rack.ammo==2);
        if (level==3) {
            // A dead escort's charge can still kill the commander.
            wing.ship.hp=0;
            f.player.hp = int(bomb::selfDamage);
            f.player.pos = {drop.x+60,drop.y};
            f.enemies[0].pos = drop;
        }
        f.update(.25f,{});
        assert(f.kills==1 && wing.rack.active.empty());
        assert(std::none_of(f.enemies.begin(),f.enemies.end(),[](const Enemy& e){return e.hp>0;}));
        assert(std::any_of(f.events.begin(),f.events.end(),[](Event e){ return e.type==Effect::BombBlast; }));
        assert(f.failed==(level==3) && f.player.hp==(level==3 ? 0 : f.player.maxHp));
        assert(f.rack.ammo==2);
    }
}

static void bombs(Faction faction) {
    Flight f;
    Input drop{};
    drop.bomb=true;
    f.start(0,11,{},faction,0,{});
    enterSector(f);
    f.enemies.clear();
    assert(f.rack.capacity==2 && f.rack.ammo==2);
    f.update(.25f, drop); // Multiple physics steps must consume only one press.
    assert(f.rack.ammo==1 && f.rack.active.size()==1);
    assert(f.rack.active[0].position.x==f.rift.x && f.rack.active[0].position.y==f.rift.y);
    f.update(.25f, drop);
    f.update(.25f, drop);
    assert(f.rack.ammo==0 && f.rack.active.size()==2);
    for (int i=0; i<4; ++i) f.update(.25f,{});
    assert(f.rack.active.size()==2);
    f.update(.25f,{});
    assert(f.rack.active.size()==1 && f.player.hp==f.player.maxHp);
    f.update(.25f,{});
    assert(f.rack.active.empty() && f.player.hp==f.player.maxHp);

    // A nearby target should trigger an armed bomb. The same blast can hit
    // several creatures and its pilot, and only kills inside the ring count.
    for (bool inside : {false,true}) {
        f.start(2,11,{},faction,0,{});
        enterSector(f);
        if (inside) f.player.pos=f.beacon;
        f.enemies.clear();
        const auto pos=f.player.pos;
        f.update(.2f,drop);
        assert(f.rack.active.size()==1);
        f.enemies={{{pos.x-25,pos.y},false,32}, {{pos.x-72,pos.y},true,18},
                   {{pos.x-240,pos.y},false,32}};
        f.update(.04f,{});
        assert(f.kills==0 && f.rack.active.size()==1);
        f.update(.02f,{});
        assert(f.rack.active.empty() && f.rack.ammo==1 && f.kills==2);
        assert(f.progress==(inside ? 2 : 0) && f.enemies.size()==1 && f.enemies[0].hp==32);
        assert(f.player.hp==f.player.maxHp-20);
        assert(std::count_if(f.events.begin(), f.events.end(),
            [](Event e){return e.type==Effect::BombBlast;})==1);
    }
    f.start(0,11,{},faction,0,{{{},1,1,0,0}});
    enterSector(f);
    assert(f.rack.ammo==2 && f.rack.active.empty());
    f.enemies.clear();
    f.wings[0].ship.pos.x += 1100; // Keep the escort outside the commander's tight loop.
    drop.turnRate=400;
    f.update(.25f,drop);
    for (int i=0;i<7;++i) f.update(.25f,{400});
    assert(f.player.hp==f.player.maxHp-20 && f.wings[0].ship.hp==f.wings[0].ship.maxHp);
}

int main() {
    dogfights();
    hullAlignment();
    tailshotsAndSupplies();
    sectorRepairs();
    patrolCover();
    quickTurn();
    riftRelics();
    shipShields();
    repairDrones();
    stackedUtilities();
    for (Faction faction : {Faction::Relay,Faction::Foundry,Faction::Outcasts}) regionalFlights(faction);
    for (int hz : {30,60,120})
        for (int level=0;level<=maxUpgradeLevel(Faction::Relay,System::Radar);++level) radarSweep(hz,level);
    for (int i=0; i<playableFactionCount; ++i) {
        const auto faction = static_cast<Faction>(i);
        assignedShips(faction);
        tractorBeams(faction);
        salvageProcessors(faction);
        fittedLasers(faction);
        independentUpgrades(faction);
        maximumUpgrades(faction);
        friendlyHullContacts(faction);
        friendlyBlasts(faction);
        rivalBlasts(faction);
    }
    defensiveBombs();
    escortBombs();
    riftTravel();
    for (int mission=0; mission<3; ++mission)
        for (Faction faction : {Faction::Relay, Faction::Foundry}) earlyReturn(mission,faction);
    swapRoles(Faction::Relay);
    swapRoles(Faction::Foundry);
    fullFlight(Faction::Relay);
    fullFlight(Faction::Foundry);
    for (int hz : {30,60,120}) delayedFormation(hz);
    wingFlight();
    wingIntercept();
    creatureContact();
    const auto payouts = harvest(33, false);
    assert(payouts == harvest(33,false,Module::Mining));
    for (Faction faction : {Faction::Relay,Faction::Foundry,Faction::Outcasts})
        miningLaser(faction,payouts.front());
    assert(payouts == harvest(33, true));
    assert(payouts != harvest(34, false));
    for (Faction faction : {Faction::Relay,Faction::Foundry}) {
        combatOrders(faction);
        autonomousMining(faction,payouts);
    }
    miningOrders();
    bombs(Faction::Relay);
    bombs(Faction::Foundry);
    for (int hz : {30,60,120}) {
        rollTest(-1,hz);
        rollTest(1,hz);
        stickManoeuvres(hz);
        controls(hz);
    }
    for (unsigned seed=1; seed<=8; ++seed) {
        for (int mission=0; mission<3; ++mission) {
            for (Faction faction : {Faction::Relay, Faction::Foundry}) {
                for (bool swapped : {false, true}) {
                    for (int n=0; n<=3; ++n) play(mission, seed, n, faction, swapped);
                }
            }
            // Both Outcast starter pairs can finish the contracts together.
            for (bool swapped : {false,true}) play(mission,seed,1,Faction::Outcasts,swapped);
        }
    }

    Flight f;
    f.start(1,33,{0,1},Faction::Foundry,0,{});
    enterSector(f);
    f.enemies.clear();
    f.update(.25f, {});
    assert(f.bolts.size()==3 && f.bolts[2].position.y==f.rift.y);
    for (const auto& bolt : f.bolts)
        assert(bolt.speed==800 && bolt.damage==13 && bolt.direction.x==1);
    for (bool boost : {false, true}) {
        f.start(1,33,{2,1},Faction::Foundry,0,{{{},1,1,0,3}});
        enterSector(f);
        assert(f.player.hp == 160 && f.wings[0].ship.hp == 105);
        f.update(.1f, {0,boost});
        const float speed = boost ? 405.f : 225.f;
        assert(std::abs(f.player.pos.x - f.rift.x - speed*.1f) < .001f);
        f.start(1,33,{2,1},Faction::Relay,0,{{{},1,1,0,3}});
        enterSector(f);
        f.update(.1f, {0,boost});
        const float relaySpeed = boost ? 252.f : 180.f;
        assert(std::abs(f.player.pos.x - f.rift.x - relaySpeed*.1f) < .001f);
    }
    f.start(1,33,{2,1},Faction::Relay,0,{{{},1,1,0,3}});
    enterSector(f);
    assert(f.player.hp == 140 && f.wings[0].ship.hp == 105 && f.liveWings()==1);
    f.enemies.clear();
    f.player.pos = f.currents[0].pos;
    f.update(.25f, {});
    assert(f.channel > 0 && f.aether == 0 && f.stone == 1);
    f.player.pos.x += 2*currentRadius;
    f.update(.1f, {});
    assert(f.channel == 0 && !f.crossing());
    f.player.pos = f.currents[0].pos;
    for (int i=0; i<4; ++i) f.update(.25f, {400});
    const int first = f.aether;
    assert(first >= minAetherYield && first <= maxAetherYield && f.channel > 0);
    f.player.pos.x += 2*currentRadius;
    f.update(.1f, {});
    assert(f.channel == 0 && f.aether == first && f.currents[0].left == 5);
    f.player.pos = f.currents[0].pos;
    for (int i=0; i<2; ++i) f.update(.25f, {400});
    assert(f.aether == first);
    for (int i=0; i<16; ++i) f.update(.25f, {400});
    assert(f.currents[0].left == 0 && f.progress == f.aether && !f.complete() && f.stone == 1);

    f.start(0,1,{},Faction::Relay,0,{{{},1,1,0,0}});
    enterSector(f);
    f.wings[0].ship.hp = 1;
    f.enemies = {{f.wings[0].ship.pos, false, 44}};
    f.update(.01f, {});
    assert(f.wings[0].ship.hp == 0 && f.wings[0].pod && !f.wings[0].rescued);
    f.player.pos = f.wings[0].ship.pos;
    f.update(.01f, {});
    assert(f.wings[0].rescued && !f.wings[0].pod && f.wings[0].ship.hp == 0);

    f.start(0,1,{},Faction::Relay,0,{});
    enterSector(f);
    assert(f.wings.empty() && !f.stone && !f.aether);
    f.player.hp = 1;
    f.enemies = {{{f.player.pos.x-60, f.player.pos.y}, true, 18}};
    f.update(.2f, {400});
    assert(f.enemies[0].fuse > 0 && !f.failed);
    for (int i=0; i<4; ++i) f.update(.2f, {400});
    assert(f.failed && !f.leftEarly() && !f.extracted && f.player.hp == 0 && f.kills == 0);

    f.start(2,1,{},Faction::Relay,0,{});
    enterSector(f);
    f.enemies = {{{f.player.pos.x-60, f.player.pos.y}, true, 18}};
    f.update(.25f, {0,true});
    f.update(.25f, {0,true});
    assert(f.boost < 1);
    f.update(.25f, {});
    f.update(.25f, {});
    assert(f.player.hp == 100 && f.enemies.empty());
    std::puts("Relay, Foundry and Outcast flight checks passed");
}
