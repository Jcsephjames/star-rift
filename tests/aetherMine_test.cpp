#include "campaignFlight.hpp"
#include "shipHull.hpp"
#include <cassert>
#include <cmath>

using namespace campaign;
namespace hull = flight::hull;

static Flight deploy(Faction faction, bool escort) {
    Flight f;
    // Bring a purchased hull and a different pilot. The contract must honour both.
    std::vector<Escort> wings;
    if (escort) wings.push_back({{},1,0,1,1});
    f.start(mineContract,73,{},faction,2,wings);
    assert(f.mineMission() && f.goal == 5);
    assert(f.opponent() == (faction == Faction::Relay ? Faction::Foundry : Faction::Relay));
    for (int i=0; i<360 && f.approaching(); ++i) {
        assert(f.enemies.empty() && !f.progress);
        f.update(1.f/60,{});
    }
    assert(!f.approaching() && !f.failed && f.currents.empty());
    assert(f.leadCraft().id == craftFor(faction,2).id && f.liveWings() == int(escort));
    if (escort) assert(f.wings[0].pilotId == 1 && f.wings[0].craft == 0);
    f.player.pos = mine::hub;
    f.update(.01f,{});
    assert(f.canReturn());
    assert(mine::shipmentSeconds == 12 && std::abs(f.mine.untilShipment - 11.99f) < .001f);
    return f;
}

static void waves(Faction faction) {
    Flight f = deploy(faction,false);
    bool light = false, heavy = false;
    // Remove each wave as it arrives so later waves always have room to spawn.
    for (int i=0; i<400; ++i) {
        for (const auto& e : f.enemies) {
            assert(e.fighter && !e.volatileType && e.hp == (e.tier==EnemyTier::RARE ? 14 : 7));
            (e.tier==EnemyTier::RARE ? heavy : light) = true;
        }
        f.enemies.clear();
        f.update(.1f,{400});
    }
    assert(f.mine.wave >= 2 && light && heavy && f.wings.empty());
}

static int eventCount(const Flight& f, Effect kind) {
    return int(std::count_if(f.events.begin(),f.events.end(),[&](const Event& e){ return e.type==kind; }));
}

static void arcadeFighters(Faction faction) {
    constexpr float dt=1.f/120;
    for (auto style : {EnemyPlaystyle::STALKER,EnemyPlaystyle::FIRING_RUN,EnemyPlaystyle::PURSUE}) {
        auto f=deploy(faction,false);
        auto fighter=f.enemies.front();
        fighter.objective=0;
        fighter.pos={f.player.pos.x-300,f.player.pos.y};
        fighter.pilot={};
        fighter.pilot.playstyle=style;
        fighter.pilot.timeSinceLastShot=3;
        fighter.pilot.direction=270; // The player is behind the ship.
        f.enemies={fighter};
        for (int i=0;i<24;++i) {
            const float heading=f.enemies.front().pilot.direction;
            f.update(dt,{});
            const float turn=std::remainder(f.enemies.front().pilot.direction-heading,360.f);
            assert(std::abs(turn)<=125*dt+.001f);
            assert(f.bolts.empty() && !eventCount(f,Effect::EnemyFire));
        }
    }
    for (bool heavy : {false,true}) {
        auto f=deploy(faction,false);
        const auto& craft=craftFor(f.opponent(),heavy ? 0 : 1);
        auto fighter=f.enemies.front();
        fighter.tier=heavy ? EnemyTier::RARE : EnemyTier::GRUNT;
        fighter.model=heavy ? 0 : 1;
        fighter.objective=-1;
        fighter.pos={f.player.pos.x-350,f.player.pos.y};
        auto& pilot=fighter.pilot;
        pilot={};
        pilot.playstyle=EnemyPlaystyle::FIRING_RUN;
        pilot.direction=90;
        pilot.timeSinceLastShot=3;
        f.enemies={fighter};
        f.update(dt,{});
        assert(f.enemies.front().pilot.commitTimer>0 && f.bolts.empty());
        f.update(dt,{});
        assert(eventCount(f,Effect::EnemyFire)==1);
        assert(f.bolts.size()==(craft.id==blackDraft.id ? 3u : 2u));
        const auto& rival=f.enemies.front();
        const hull::Pose body(craft.id,rival.pos,flight::forward(rival.pilot.direction));
        const Vector2 axis=f.bolts.front().direction;
        const auto aim=Vector2Normalize(Vector2Add(axis,f.bolts[1].direction));
        assert(aim.x>std::cos(8.5f*DEG2RAD));
        for (std::size_t i=0; i<f.bolts.size(); ++i) {
            const auto& b=f.bolts[i];
            assert(b.fromEnemy && b.speed==craft.stats.shotSpeed && b.damage==craft.stats.power);
            assert(Vector2Distance(body.muzzle(i),b.position)<.001f);
        }
        // Even moving the target behind the run cannot bend a shot or redirect the guns.
        f.player.pos.x=rival.pos.x-260;
        for (int i=0;i<30;++i) {
            f.update(dt,{});
            assert(!eventCount(f,Effect::EnemyFire));
            assert(f.bolts.front().direction.x==axis.x && f.bolts.front().direction.y==axis.y);
        }
    }
    auto f=deploy(faction,false);
    f.enemies.resize(1);
    auto& e=f.enemies.front();
    e.objective=-1;
    e.pos={f.player.pos.x-370,f.player.pos.y};
    e.pilot={};
    e.pilot.direction=90;
    e.pilot.timeSinceLastShot=3;
    for (int i=0;i<12 && e.pilot.telegraphTimer<=0;++i) f.update(dt,{});
    assert(e.pilot.telegraphTimer>0 && f.bolts.empty());
    const auto aim=flight::forward(e.pilot.pendingFireDirection);
    f.player.pos.y+=230;
    for (int i=0;i<35 && f.bolts.empty();++i) f.update(dt,{});
    assert(!f.bolts.empty() && f.bolts.front().fromEnemy && e.pilot.repositionTimer>0);
    const hull::Pose body(craftFor(f.opponent(),e.model).id,e.pos,flight::forward(e.pilot.direction));
    for (int i=0;i<body.guns();++i) {
        assert(Vector2Distance(f.bolts[i].direction,body.shot(i,aim))<.001f);
        assert(Vector2Distance(f.bolts[i].position,body.muzzle(i))<.001f);
    }
}

static void fighterBombs(Faction faction) {
    // A rival can trap either the lead ship or a pursuing escort.
    for (bool chasingWing : {false,true}) {
        auto f = deploy(faction,true);
        for (const auto& e : f.enemies)
            assert(e.bombs.ammo==craftFor(f.opponent(),e.tier==EnemyTier::RARE ? 0 : 1).bombs);
        f.enemies.resize(1);
        auto& rival = f.enemies.front();
        rival.pilot = {};
        rival.pilot.direction = 90;
        rival.pos = mine::hub;
        auto& chaser = chasingWing ? f.wings[0].ship : f.player;
        auto& other = chasingWing ? f.player : f.wings[0].ship;
        other.pos = {500,500};
        chaser.pos = {rival.pos.x-100,rival.pos.y};
        for (Vector2 velocity : {Vector2{},Vector2{-180,0},Vector2{45,180}}) {
            chaser.velocity = velocity;
            f.update(.005f,{});
            assert(f.hostileBombs.active.empty() && rival.bombs.ammo==1);
        }
        const Vector2 drop = rival.pos;
        chaser.velocity = {180,0};
        f.update(.005f,{});
        assert(rival.bombs.ammo==0 && f.hostileBombs.active.size()==1);
        assert(f.rack.ammo==f.rack.capacity && f.wings[0].rack.ammo==f.wings[0].rack.capacity);
        // The pilot's removal cannot disarm a dropped bomb. It can hit
        // both squadrons without awarding a kill to the player.
        f.enemies.clear();
        chaser.pos = drop;
        f.update(.23f,{});
        assert(chaser.hp==chaser.maxHp && f.hostileBombs.active.size()==1);
        chaser.pos = drop;
        other.pos = {drop.x,drop.y+85};
        Enemy witness{};
        witness.fighter = true;
        witness.hp = 14;
        witness.pos = {drop.x,drop.y-85};
        f.enemies.push_back(witness);
        f.update(.02f,{});
        assert(f.hostileBombs.active.empty() && eventCount(f,Effect::BombBlast)==1);
        assert(chaser.hp==chaser.maxHp-bomb::targetDamage && other.hp==other.maxHp-bomb::targetDamage);
        assert(f.enemies.empty() && eventCount(f,Effect::ShipDestroyed)==1 && !f.kills);
    }
}

static void hullContact(Faction faction) {
    auto f=deploy(faction,false);
    f.enemies.resize(1);
    auto& e=f.enemies.front();
    // Overlap the painted noses of both ships, including the forked hulls.
    e.pos={f.player.pos.x+32,f.player.pos.y};
    e.pilot={};
    e.pilot.direction=270;
    e.hp=7;
    const Enemy next=e;
    f.update(.005f,{});
    assert(f.enemies.empty() && f.kills==1 && f.player.hp<f.player.maxHp);
    assert(eventCount(f,Effect::ShipDestroyed)==1 && eventCount(f,Effect::Destroy)==0);
    assert(std::any_of(f.events.begin(),f.events.end(),[](const Event& evt){return evt.kill==rift::Kill::Ram;}));
    assert(f.supplies.empty() && f.scrap==rift::scrapDrop(next.tier));
    // A fresh hull in the same pass still bounces off. The recovery window
    // cannot be used to destroy a second fighter without taking damage.
    const int hp=f.player.hp;
    f.enemies.push_back(next);
    f.update(.005f,{});
    assert(f.player.hp==hp && f.player.recoil.x<0 && f.kills==1);
    assert(f.enemies.size()==1 && f.enemies.front().hp==next.hp);
    f.player.hit=0;
    f.bolts.emplace_back(f.player.pos,Vector2{1,0},200,Vector2{2,4},f.player.hp,200,true);
    f.update(.005f,{});
    assert(f.failed && f.player.hp==0 && eventCount(f,Effect::ShipDestroyed)==1);
    f.update(.005f,{});
    assert(f.events.empty());
}

static void combat(Faction faction) {
    Flight f = deploy(faction,false);
    Enemy fighter{};
    fighter.fighter = true;
    fighter.pos = mine::sites[0];
    auto shoot = [&](Vector2 pos, bool rival) {
        f.bolts.emplace_back(pos,Vector2{1,0},200,Vector2{2,4},7,200,rival);
        f.update(.005f,{});
    };
    for (bool heavy : {false,true}) {
        fighter.tier = heavy ? EnemyTier::RARE : EnemyTier::GRUNT;
        fighter.model = heavy ? 0 : 1;
        fighter.hp = heavy ? 14 : 7;
        f.enemies = {fighter};
        shoot(fighter.pos,true);
        assert(f.enemies.size() == 1 && f.enemies.front().hp == fighter.hp); // No rival friendly fire.
        shoot(fighter.pos,false);
        if (heavy) {
            assert(f.enemies.size() == 1 && f.enemies.front().hp == 7);
            assert(f.enemies.front().pilot.hitFlashTimer>0 && eventCount(f,Effect::Hit)==1);
            shoot(f.enemies.front().pos,false);
        }
        assert(f.enemies.empty());
        assert(eventCount(f,Effect::Hit)==1 && eventCount(f,Effect::ShipDestroyed)==1);
        assert(!eventCount(f,Effect::Destroy) && f.events.back().kill==rift::Kill::Laser);
    }
    shoot(f.player.pos,true);
    assert(f.player.hp == f.player.maxHp-7);
    f.enemies = {fighter,fighter};
    f.enemies.back().pos.x += 60;
    f.rack.active.push_back({fighter.pos,bomb::armTime});
    f.update(.005f,{});
    assert(f.rack.active.empty() && f.enemies.empty() && f.kills == 4 && !f.progress);
    assert(eventCount(f,Effect::ShipDestroyed)==2 && f.events.back().kill==rift::Kill::Bomb);
}

static void capture() {
    Flight f = deploy(Faction::Relay,false);
    f.enemies.clear();
    const auto site = mine::sites[0];
    f.player.pos = site;
    f.update(.01f,{});
    assert(f.mine.owner[0] == Control::Friendly);
    Enemy rival{};
    rival.fighter = true;
    rival.objective = 0;
    rival.hp = 14;
    f.enemies = {rival};
    // Keep the ships in the ring on separate flight paths. Contesting the
    // extractor for longer than a takeover must preserve the original owner.
    for (int i=0; i<80; ++i) {
        f.player.pos = i<40 ? site : mine::hub;
        assert(f.enemies.size() == 1);
        f.enemies.front().pos = {site.x,site.y + mine::radius*.7f};
        f.update(.05f,{});
        assert(f.mine.contested[0] == (i<40));
        if (i<60) assert(f.mine.owner[0] == Control::Friendly);
    }
    assert(f.mine.owner[0] == Control::Rival);
    f.enemies.clear();
    f.update(.1f,{});
    assert(f.mine.owner[0] == Control::Rival);
    f.player.pos = site;
    f.update(.01f,{});
    assert(f.mine.owner[0] == Control::Friendly);
}

static void threeExtractors() {
    Flight f;
    f.start(mineContract,73,{},Faction::Relay,0,{{{},1,1,0},{{},2,1},{{},3,2}});
    for (int i=0; i<360 && f.approaching(); ++i) f.update(1.f/60,{});
    assert(f.liveWings()==3 && f.enemies.size()==4);
    f.player.pos = mine::hub;
    f.enemies.clear();
    for (int i=0; i<3; ++i) f.wings[i].ship.pos = mine::sites[i];
    f.update(.005f,{});
    for (const auto owner : f.mine.owner) assert(owner==Control::Friendly);
    // A destroyed hull cannot defend or retake an extractor.
    auto& target = f.wings[2].ship;
    f.bolts.emplace_back(target.pos,Vector2{1,0},200,Vector2{2,4},target.hp,200,true);
    f.update(.005f,{});
    assert(f.liveWings()==2 && target.hp==0);
    assert(eventCount(f,Effect::ShipDestroyed)==1);
    assert(std::any_of(f.events.begin(),f.events.end(),[](const Event& event) {
        return event.type==Effect::Damage && event.berth==3 && event.incoming.x==1;
    }));
    f.mine.owner[2] = Control::Rival;
    f.issue(Order::Regroup);
    f.wings[0].ship.pos = f.player.pos;
    f.update(.005f,{});
    assert(f.mine.owner[2]==Control::Rival && f.order==Order::Regroup);
    f.wings[1].ship.pos = f.player.pos;
    f.update(.005f,{});
    assert(f.order==Order::Follow);
    f.player.pos = mine::sites[0];
    f.issue(Order::Defend);
    f.player.pos = mine::hub;
    for (int i=0; i<600; ++i) f.update(1.f/60,{400});
    for (int i=0; i<2; ++i) {
        const Vector2 p=f.wings[i].ship.pos;
        assert(std::hypot(p.x-mine::sites[0].x,p.y-mine::sites[0].y)<mine::radius);
    }
}

static void orders() {
    Flight solo = deploy(Faction::Foundry,false);
    for (auto order : {Order::Attack,Order::Defend,Order::Regroup,Order::Mine,Order::Follow}) solo.issue(order);
    assert(solo.order == Order::Auto && solo.wings.empty());
    solo.player.pos = solo.rift;
    for (int i=0; i<60 && !solo.failed; ++i) solo.update(1.f/60,{});
    assert(solo.failed && solo.leftEarly() && !solo.mineLost() && !solo.extracted);

    Flight f = deploy(Faction::Foundry,true);
    f.enemies.clear();
    f.player.pos = mine::sites[1];
    assert(f.nearestExtractor() == 1);
    f.issue(Order::Defend);
    f.player.pos = mine::sites[2];
    auto& wing = f.wings[0].ship;
    wing.pos = mine::sites[1];
    f.update(.1f,{});
    assert(f.order == Order::Defend && f.defendedSite == 1);
    assert(f.mine.owner[1] == Control::Friendly && f.mine.owner[2] == Control::Friendly);
    f.issue(Order::Attack);
    assert(f.order == Order::Attack);
    f.issue(Order::Regroup);
    assert(f.order == Order::Regroup);
    auto gap = [&] { return std::hypot(wing.pos.x-f.player.pos.x,wing.pos.y-f.player.pos.y); };
    const float startGap = gap();
    f.update(.25f,{});
    assert(gap() < startGap);
    f.issue(Order::Follow);
    assert(f.order == Order::Follow);

    // The extractor rings are not Veil Tears. Neither miners nor a direct
    // Mine command can produce Aether here or strand a ship at an extractor.
    auto& escort=f.wings[0];
    escort.role=Role::Miner;
    for (Order order : {Order::Auto,Order::Mine}) {
        f.issue(order);
        assert(f.effectiveOrder(escort)==Order::Follow);
        for (int i=0;i<60*12;++i) {
            f.enemies.clear();
            f.update(1.f/60,{flight::tightTurnRate});
            assert(!f.harvesting(escort) && !escort.channel && !f.aether);
        }
        assert(gap()<300);
    }
}

static void finish(Faction faction, bool win) {
    Flight f = deploy(faction,false);
    f.enemies.clear();
    auto shipment = [&] {
        f.mine.untilShipment = .001f;
        f.update(.01f,{});
    };
    f.mine.owner[0] = Control::Friendly;
    f.mine.owner[1] = Control::Rival;
    f.mine.owner[2] = Control::Neutral;
    shipment();
    assert(!f.progress && !f.mine.rivalScore && !f.aether);
    f.mine.owner[2] = win ? Control::Friendly : Control::Rival;
    for (int i=1; i<=5; ++i) {
        assert(!f.failed && !f.complete() && !f.aether);
        shipment();
        assert(f.progress == (win ? i : 0) && f.mine.rivalScore == (win ? 0 : i));
    }
    if (!win) {
        assert(f.mineLost() && f.failed && !f.leftEarly() && !f.extracted && !f.aether && f.player.hp);
        return;
    }
    assert(f.complete() && !f.extracted && f.riftTarget() && f.aether == 500);
    shipment(); // The reward is granted only once, even if we linger.
    assert(f.progress == 5 && f.aether == 500);
    f.player.pos = f.rift;
    for (int i=0; i<60 && !f.extracted; ++i) f.update(1.f/60,{});
    assert(f.extracted && !f.failed && f.aether == 500);
}

int main() {
    capture();
    threeExtractors();
    orders();
    for (auto faction : {Faction::Relay,Faction::Foundry,Faction::Outcasts}) {
        waves(faction);
        arcadeFighters(faction);
        fighterBombs(faction);
        hullContact(faction);
        combat(faction);
        finish(faction,true);
        finish(faction,false);
    }
}
