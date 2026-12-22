#include "campaignFlight.hpp"
#include "etherZombie.hpp"
#include "shipCollision.hpp"
#include "bombs.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace campaign {
namespace hull = flight::hull;
namespace {
// The volatile core takes hits. Its outer curls are decorative.
constexpr float creatureRadius = 10.f;
constexpr float skullSpawnChance = .6f;
constexpr float creaturePursuitRange = 1030.f;
constexpr int mineLimit = 13, sectorLimit = 18;
constexpr float salvageRadius = 85;
constexpr float pickupRadius = 85;

bool highThreatSector(const Operation& op) {
    return !op.finale && op.difficulty>=3;
}

hull::Pose pose(const Flight& f,const Ship& ship) {
    for (const auto& wing : f.wings)
        if (&wing.ship==&ship)
            return {craftFor(f.factionId(),wing.craft).id,ship.pos,ship.dir,wing.roll};
    return {f.leadCraft().id,ship.pos,ship.dir,f.roll};
}

hull::Pose pose(const Flight& f,const Enemy& e) {
    // Outcast variants share combat stats, but each flies its own hull.
    return {craftFor(f.opponent(),e.model).id,e.pos,flight::forward(e.pilot.direction)};
}

Vector2 delta(Vector2 to, Vector2 from) { return {to.x - from.x, to.y - from.y}; }
float dot(Vector2 a, Vector2 b) { return a.x*b.x + a.y*b.y; }
float length(Vector2 v) { return std::sqrt(v.x*v.x + v.y*v.y); }
float distance(Vector2 a, Vector2 b) { return length(delta(a,b)); }
// Pursuit and aim use the nearest pilot. Hits test every live hull.
template<class Fleet>
auto& closestShip(Fleet& fleet, Vector2 point) {
    auto* nearest = &fleet.player;
    float best = distance(point,nearest->pos);
    for (auto& wing : fleet.wings) {
        if (wing.ship.hp<=0) continue;
        const float d = distance(point,wing.ship.pos);
        if (d<best) { nearest = &wing.ship; best = d; }
    }
    return *nearest;
}

Vector2 zombiePursuit(const Flight& f, Vector2 from) {
    Vector2 pursuit{};
    float best = INFINITY;
    auto consider = [&](Vector2 pos) {
        const auto gap = delta(pos,from);
        const float d = Vector2LengthSqr(gap);
        if (d<best) { best=d; pursuit=gap; }
    };
    if (f.player.hp>0) consider(f.player.pos);
    for (const auto& escort : f.wings)
        if (escort.ship.hp>0) consider(escort.ship.pos);
    for (const auto& enemy : f.enemies)
        if (enemy.fighter && enemy.hp>0) consider(enemy.pos);
    return pursuit;
}

// Choose one eligible collector before changing any cargo, HP or ammunition.
// A closer, unequipped ship must not block a tractor on another hull.
bool collectDrop(Flight& f, Effect kind, Vector2 pos, int amount=0) {
    Event pickup{kind,pos,amount};
    Ship* collector=nullptr;
    bomb::Rack* rack=nullptr;
    float nearest=0;
    auto consider=[&](Ship& ship, bomb::Rack& bay, int berth) {
        if (!ship.hp || (kind==Effect::Repair && ship.hp>=ship.maxHp) ||
            (kind==Effect::Rearm && bay.ammo>=bay.capacity)) return;
        const float reach=ship.systems.tractorReach();
        const bool tractor=reach>0;
        const float range=distance(ship.pos,pos);
        if ((collector && range>=nearest) || (tractor && range>reach)) return;
        if (!tractor) {
            if (kind==Effect::Scrap) {
                if (range>pickupRadius) return;
            } else {
                // Stock supplies still require the lead hull to touch the canister.
                if (&ship!=&f.player) return;
                const bool repair=kind==Effect::Repair;
                const float radius=repair ? rift::repairRadius(amount) : bomb::pickupRadius;
                if (!hull::collects(pose(f,ship),pos,radius,(repair ? 10.f : 12.f)*COMBAT_SIZE_SCALE)) return;
            }
        }
        nearest=range;
        collector=&ship;
        rack=&bay;
        pickup.berth=berth;
        pickup.tractored=tractor;
    };
    consider(f.player,f.rack,-1);
    for (auto& wing : f.wings) consider(wing.ship,wing.rack,wing.berth);
    if (!collector) return false;
    if (kind==Effect::Scrap) {
        pickup.amount=collector->systems.scrapYield(amount);
        f.scrap+=pickup.amount;
    } else if (kind==Effect::Rearm) ++rack->ammo;
    else {
        pickup.amount=std::min(amount,collector->maxHp-collector->hp);
        collector->hp+=pickup.amount;
    }
    f.events.push_back(pickup);
    return true;
}

Vector2 unit(Vector2 v) {
    const float d = length(v);
    return d > .001f ? Vector2{v.x/d, v.y/d} : Vector2{};
}
Vector2 advance(Vector2 pos, Vector2 v, float step) {
    return {pos.x + v.x*step, pos.y + v.y*step};
}
Vector2 bound(Vector2 p, float margin = 28.f) {
    return {std::clamp(p.x,margin,worldWidth-margin), std::clamp(p.y,margin,worldHeight-margin)};
}

// Only project the silhouette when the art can touch a sector boundary.
Vector2 keepInside(const hull::Pose& ship) {
    Vector2 p=ship.centre;
    const float edge=1.415f*ship.radius();
    if (p.x<edge) p.x=std::max(p.x,hull::reach(ship,{-1,0}));
    if (p.x>worldWidth-edge) p.x=std::min(p.x,worldWidth-hull::reach(ship,{1,0}));
    if (p.y<edge) p.y=std::max(p.y,hull::reach(ship,{0,-1}));
    if (p.y>worldHeight-edge) p.y=std::min(p.y,worldHeight-hull::reach(ship,{0,1}));
    return bound(p);
}

void separateRaiders(Flight& f) {
    auto& enemies=f.enemies;
    auto ship = [&](std::size_t i) -> Enemy& { return enemies[i]; };
    SeparateFleet(enemies.size(), ship, [&](Enemy& a, Enemy& b, bool& touching) {
        if (!a.fighter || !b.fighter || a.hp<=0 || b.hp<=0) return false;
        if (!hull::mayContact(delta(a.pos,b.pos),touching,hull::fighterSize)) return false;
        // Fighter velocity already includes recoil from the previous step.
        const auto hit = hull::contact(pose(f,a),pose(f,b),a.pilot.velocity,b.pilot.velocity,touching);
        if (!hit) return false;
        hit->separate(a.pos,b.pos,a.pilot.contactRecoil,b.pilot.contactRecoil);
        a.pos = keepInside(pose(f,a));
        b.pos = keepInside(pose(f,b));
        return true;
    });
}

template<class T, class Test>
void discard(std::vector<T>& list, Test test) {
    list.erase(std::remove_if(list.begin(), list.end(), test), list.end());
}
Enemy creature(Vector2 p, bool volatileType, std::minstd_rand& artRng) {
    Enemy enemy{p, volatileType, volatileType ? 18 : 32};
    enemy.skullHusk = !volatileType && std::bernoulli_distribution(skullSpawnChance)(artRng);
    return enemy;
}

hull::Pose zombiePose(const Enemy& enemy, float elapsed) {
    return etherZombie::pose(enemy.pos,enemy.creatureFacing,enemy.skullHusk,elapsed);
}
void volley(std::vector<Laser>& bolts,const hull::Pose& ship,Vector2 aim,
            const flight::Fighter& stats,int power,bool enemy) {
    const auto first = bolts.size();
    Laser::volley(bolts,ship,aim,stats.shotSpeed,stats.size,power,stats.range,enemy);
    const int guns = int(bolts.size() - first);
    // Enemy power is the damage of one full salvo. Every bolt can hit now,
    // so a second barrel improves coverage without doubling the power rating.
    if (enemy && guns > 1)
        for (int i = 0; i < guns; ++i)
            bolts[first+i].damage = power/guns + (i < power%guns);
}
float creatureSpeed(const Enemy& e, float elapsed) {
    const float escalation = std::min(1.f,elapsed/85);
    return e.volatileType ? 183.f + escalation*56 : etherZombie::speed(elapsed);
}

bool flyShip(Ship& ship, const CampaignCraft& craft, const ShipUpgrades& upgrades,
             flight::Pilot pilot, Input input, float dt) {
    // Campaign HUD and AI use fractions. The flight model spends engine units.
    const float capacity = upgrades.boostCapacity(craft);
    pilot.reserve *= capacity;
    const float cruise = craft.stats.speed*upgrades.speedScale();
    flight::Engine engine{cruise,craft.stats.boost,capacity};
    engine.canFlip = craft.id==quickDraft.id;
    const auto motion = flight::fly(ship.pos,pilot,engine,input,dt,ship.recoil);
    ship.recoil = Vector2Scale(ship.recoil,std::exp(-12.f*dt));
    pilot.reserve /= capacity;
    ship.dir = flight::forward(pilot.heading);
    ship.velocity = motion.travel;
    ship.pos = keepInside({craft.id,ship.pos,ship.dir,pilot.roll});
    return motion.boosting;
}

// Blend from a direct approach to a banking pass around the target.
Vector2 orbitCourse(Vector2 gap, Vector2 forward, float radius, float side) {
    const float d = length(gap);
    const Vector2 inward = d>.01f ? unit(gap) : forward;
    const Vector2 tangent{-side*inward.y,side*inward.x};
    const float radial = std::clamp((d-radius)/radius,-1.f,1.f);
    return unit(advance({inward.x*radial,inward.y*radial},tangent,1-std::abs(radial)));
}

// Formation orders arrive with a delay, but a pilot can see a nearby hull
// crossing its path. Yield to the earliest close pass using normal flight controls.
void avoidSquadron(const Flight& f, const Ship& wing, Vector2& course, bool& brake, bool& boost) {
    constexpr float clearance = 90.f;
    // Give an escort time to turn clear with the shared, full-size hull.
    float soonest = .9f;
    const Vector2 right{-wing.dir.y,wing.dir.x};
    auto avoid = [&](const Ship& other) {
        if (&other==&wing || !other.hp) return;
        const Vector2 gap = delta(other.pos,wing.pos);
        const Vector2 approach = delta(wing.velocity,other.velocity);
        const float closing = dot(gap,approach);
        if (closing<=0) return;
        const float time = closing/dot(approach,approach);
        if (time>=soonest) return;
        const Vector2 miss = advance(gap,approach,-time);
        if (dot(miss,miss)>=clearance*clearance) return;
        soonest = time;
        // Both pilots turn to starboard on a head-on course.
        course = dot(miss,right)>1 ? Vector2Negate(right) : right;
        brake = dot(gap,wing.dir)>0 && dot(other.velocity,wing.dir)>0;
        boost = false;
    };
    avoid(f.player);
    for (const auto& ally : f.wings) avoid(ally.ship);
}
}

float Flight::random() {
    rng = 1664525u*rng + 1013904223u;
    return float(rng >> 8) / 16777216.f;
}

void Flight::start(int contract, unsigned seed, ShipUpgrades upgrades,
                   Faction selected, int leadModel, std::vector<Escort> escorts,
                   Operation assignment, Loadout loadout) {
    *this = Flight{};
    mission = contract;
    operation = assignment;
    operation.mission = mission;
    if (operation.finale) goal = Mothership::pylons + 1;
    else if (operation.retrieval) goal = cargoGoal;
    else goal = mineMission() ? mine::shipments : mission == 0 ? 1 : mission == 1 ? aetherGoal : 12;
    rng = seed;
    // Keep the payout sequence independent of placement and encounter rolls.
    harvestRng.seed(seed + 1u);
    creatureArtRng.seed(seed ^ 0x9e3779b9u);
    leadUpgrades = upgrades;
    player.pos = advance(rift, {-1,0}, 430);
    heading = 90; // A straight approach works for either squadron.
    player.dir = flight::forward(heading);
    faction = selected;
    leadIndex = leadModel;
    player.hp = player.maxHp = leadUpgrades.maxHull(leadCraft());
    player.systems.launch(resolveLoadout(leadCraft(),leadUpgrades,loadout));
    rack.ammo = rack.capacity = leadUpgrades.capacity(leadCraft());
    radar.sweepSeconds = leadUpgrades.sweepSeconds();
    wings = std::move(escorts);
    for (auto& escort : wings) {
        escort.ship = {};
        escort.pod = escort.rescued = false;
        const auto& craft = craftFor(faction,escort.craft);
        escort.ship.hp = escort.ship.maxHp = escort.upgrades.maxHull(craft,escort.training);
        escort.ship.systems.launch(resolveLoadout(craft,escort.upgrades,escort.loadout,escort.training));
        escort.rack = {};
        escort.rack.ammo = escort.rack.capacity = escort.upgrades.capacity(craft);
    }
    formUp();
}

int Flight::liveWings() const {
    return int(std::count_if(wings.begin(),wings.end(),[](const Escort& e){ return e.ship.hp>0; }));
}

int Flight::formationSlot(int index) const {
    // The dedicated Wing trades places with the right flank. Keep the
    // original vector order so pilot, casualty and harvest records stay stable.
    if (index>0) return wings[index].role==Role::Wing ? 0 : index;
    for (int i=1; i<int(wings.size()); ++i)
        if (wings[i].role==Role::Wing) return i;
    return 0;
}

void Flight::formUp() {
    player.velocity = {};
    player.recoil = {};
    player.contacts = {};
    // The two flanks and the rear guard enter the rift in a diamond.
    for (int i=0; i<int(wings.size()); ++i) {
        auto& escort = wings[i];
        const int slot = formationSlot(i);
        escort.input = {};
        escort.leader.reset();
        escort.boost = 1;
        escort.roll = {};
        escort.stalled = false;
        escort.stallTime = 0;
        escort.ship.velocity = {};
        escort.ship.recoil = {};
        escort.ship.contacts = {};
        escort.returning = false;
        escort.leaveTear();
        escort.ship.dir = player.dir;
        escort.ship.pos = advance(player.pos, slot==2 ? Vector2{-2,0} : Vector2{-1,slot ? -1.f : 1.f}, 80);
    }
}

void Flight::checkRift() {
    const Vector2 d = delta(player.pos, rift);
    // Keep the same exit clearance for every starter. A slow turn inside
    // the arrival rift should never count as a fresh crossing.
    if (stage == Stage::Arriving) {
        if (!riftShape::contains(d, 48.f)) stage = Stage::Sector;
        return;
    }
    if (!riftShape::contains(d)) return;
    stage = approaching() ? Stage::Entering : Stage::Returning;
    boosting = false;
    events.push_back({Effect::Rift, rift});
}

void Flight::enterSector() {
    // The approach is safe. Start combat, the mission clock and the encounter
    // sequence here, regardless of how long the pilot took to line up.
    stage = Stage::Arriving;
    transit = elapsed = stallTime = 0;
    roll = {};
    boost = 1;
    stalled = false;
    rift = {360,1300};
    player.pos = rift;
    heading = 90;
    player.dir = flight::forward(heading);
    formUp();
    if (operation.finale) spawn = 5;
    else if (mineMission()) launchWave();
    else populateSector();

    if (hasRelic(operation,operation.round)) {
        // Visible on arrival, a short detour to either side of the outbound lane.
        const int site = operation.region + operation.area;
        const float side = (site+operation.round)%2 ? 1.f : -1.f;
        relicPosition = Vector2{rift.x+430+40*(site%3),rift.y+190*side};
    }

    // Regional patrols approach from alternating flanks, well outside
    // firing range. They pursue the squadron instead of taking extractors.
    const bool swarm = opponent()==Faction::Outcasts;
    for (int i=0; i<operation.defenders; ++i) {
        const Vector2 pos{1450.f+(swarm ? 220 : 350)*i, i%2 ? 1990.f : 610.f};
        const bool heavy = swarm ? i%4==1 : i%3==2;
        spawnFighter(pos,delta(player.pos,pos),heavy ? EnemyTier::RARE : EnemyTier::GRUNT,-1,i);
    }
}

float Flight::spawnInterval(float seconds) const {
    // A level-five operation brings the next encounter 20% sooner.
    return seconds * (1.f - .05f*(operation.difficulty-1));
}

void Flight::populateSector() {
    // Scatter sites along two routes; leave the centre clear for a direct rescue run.
    const float side = random() > .5f ? 1 : -1;
    beacon = {3260, rift.y + (random()-.5f)*900};
    if (mission==2) beacon = {1890,rift.y};
    if (operation.retrieval) {
        // Stagger the pods across the wreck's trail. None overlaps a Veil Tear.
        cargo = {{1300,rift.y-410*side}, {2340,rift.y+540*side}, beacon};
    }
    currents = {{{1010, rift.y + side*(475+random()*330)}},
                {{2060, rift.y + (random()-.5f)*520}},
                {{2990, rift.y - side*(600+random()*300)}}};
    for (const Current& c : currents) stones.push_back(advance(c.pos, {-1,0}, 50));
    for (int i=0; i<4; ++i)
        stones.push_back({790.f + i*670, rift.y + (random()-.5f)*125});
    // Two crossing approaches, both visible as the player emerges. Leave
    // enough space to pick a target and bank before either pilot can fire.
    wave = 1;
    for (float flank : {-side,side}) {
        const Vector2 pos{rift.x+655+random()*195,rift.y+flank*(115+random()*215)};
        spawnFighter(pos,delta(player.pos,pos),EnemyTier::GRUNT);
    }
    // The Undertow still guards the distant tears. It no longer fills the
    // outbound lane or competes with fighters for every reinforcement slot.
    if (mission!=2) {
        enemies.push_back(creature(advance(currents[1].pos,{1,0},205),false,creatureArtRng));
        enemies.push_back(creature(advance(currents[2].pos,{1,0},205),true,creatureArtRng));
    }
    spawn = spawnInterval(rift::spawnDelay(0,wave));
}

void Flight::openPortal() {
    // Keep warnings fixed in world space. Try both flanks and steer
    // clear of sector walls, remote escorts and already advertised arrivals.
    const float side = complete() ? (rift.x<player.pos.x ? -1.f : 1.f) : random()<.5f ? -1.f : 1.f;
    for (int i=0; i<8; ++i) {
        const float x = (i%2 ? -side : side)*(640+random()*175);
        const Vector2 pos = bound({player.pos.x+x,player.pos.y+(random()-.5f)*830},65);
        if (distance(player.pos,pos)<620 || distance(closestShip(*this,pos).pos,pos)<420) continue;
        if (std::any_of(portals.begin(),portals.end(),[&](const Portal& p){
                return distance(pos,p.pos)<260;
            })) continue;
        portals.push_back({pos});
        return;
    }
}

void Flight::updateEncounters(float dt) {
    // Keep the long return leg alive with light interceptors. Stop calling
    // for help in the last kilometre and let the player make the crossing.
    const bool returning = complete();
    const int next = 1+int(elapsed/rift::openingWaveSeconds);
    if (!returning && next!=wave) {
        wave = next;
        events.push_back({Effect::Wave,player.pos});
    }
    const bool patrol = !returning && mission==2 && distance(player.pos,beacon)<=patrolRadius;
    const int bonus = (operation.difficulty-1)/2 + (patrol ? 2 : 0);
    const int cap = returning ? 2 : rift::fighterCap(elapsed,wave,bonus);
    int nearby = 0;
    for (const auto& e : enemies)
        if (e.fighter && distance(e.pos,player.pos)<1100) ++nearby;
    discard(portals,[&](Portal& gate) {
        gate.remaining -= dt;
        if (gate.remaining>0) return false;
        // A boost or a passing wing can close the gap during the warning.
        // Cancel an unsafe arrival instead of moving it to an unmarked spot.
        if (nearby>=cap || enemies.size()>=sectorLimit ||
            distance(closestShip(*this,gate.pos).pos,gate.pos)<220) return true;
        EnemyTier tier = EnemyTier::GRUNT;
        if (!returning && random()*100>=rift::gruntPercent(wave+operation.difficulty-1))
            tier = opponent()==Faction::Outcasts || random()<.7f ? EnemyTier::RARE : EnemyTier::ELITE;
        spawnFighter(gate.pos,delta(player.pos,gate.pos),tier);
        ++nearby;
        return true;
    });

    if (returning && distance(player.pos,rift)<=1000) return;

    // Pressing into the patrol zone calls in a pair, with a second push at
    // halfway. Between pushes the same clock as Rift Fight feeds the battle.
    const bool surge = patrol && objectiveRushes<2 && progress>=6*objectiveRushes;
    if (surge) ++objectiveRushes;
    if (!surge && (spawn>0 || !portals.empty())) return;
    const int room = std::min(cap-nearby,sectorLimit-int(enemies.size()))-int(portals.size());
    const int count = std::min(room,patrol ? 2 : 1);
    for (int i=0; i<count; ++i) openPortal();
    const float delay = spawnInterval(rift::spawnDelay(elapsed,wave));
    spawn = portals.empty() ? .25f : rift::spawnWarning + (patrol ? delay*.6f : delay);
}

void Flight::spawnFighter(Vector2 pos, Vector2 approach, EnemyTier tier, int objective, int slot) {
    auto& e = enemies.emplace_back();
    e.pos = pos;
    e.fighter = true;
    e.tier = tier;
    const bool heavy = tier==EnemyTier::RARE;
    const bool swarm = opponent()==Faction::Outcasts;
    if (swarm || mineMission() || operation.finale) {
        // Keep the mine and mothership's existing raider wings, including
        // the specialist salvage rigs in larger Outcast formations.
        const bool variant = swarm && slot>=3 && slot%2==1;
        e.model = variant ? (heavy ? 3 : 2) : (heavy ? 0 : 1);
        e.hp = swarm ? e.rig(opponent()).hull : (heavy ? 14 : 7);
    } else {
        // Both fleets fly bombers at rare tier. Relay leads with Kestrels
        // and fields Quick Draft aces, Foundry with Moths and Black Drafts.
        const int grunt = opponent()==Faction::Relay ? 0 : 1;
        e.model = heavy ? 2 : tier==EnemyTier::GRUNT ? grunt : 1-grunt;
        e.hp = rift::fighterStats(tier).hull;
    }
    // The local garrison supplies the mothership's guard. Taking sites at
    // its base weakens reinforcements without changing the boss or the waves.
    if (operation.finale) e.hp += (heavy ? 4 : 2)*operation.defenders;
    e.maxHp = e.hp;
    // Keep ordinary interceptors on the guns. A bomber or ace joining
    // the fight is the cue to watch for mines on its tail.
    const bool interceptor = !mineMission() && !operation.finale && tier==EnemyTier::GRUNT;
    e.bombs.ammo = interceptor ? 0 : e.rig(opponent()).bombs;
    e.objective = objective;
    e.pilot.direction = e.pilot.runHeading = std::atan2(approach.y,approach.x)*RAD2DEG+90;
    e.pilot.playstyle = rift::pickPlaystyle(e.tier,int(random()*100));
    if (opponent()==Faction::Outcasts && !heavy && e.pilot.playstyle==EnemyPlaystyle::STALKER)
        e.pilot.playstyle = EnemyPlaystyle::PURSUE;
    e.pilot.breakDirection = random()<.5f ? -1.f : 1.f;
    e.pilot.timeSinceLastShot = int(random()*31)/10.f;
}

void Flight::launchWave() {
    // Approach in flights from outside the mine. Never add friendly ships or
    // adjust durability, wave size or timing to the player's roster.
    constexpr Vector2 lanes[]={{3500,1300},{2020,130},{2020,2470},{3450,820},{3450,1780}};
    const int wave = mine.wave;
    const bool swarm = opponent()==Faction::Outcasts;
    // A full-strength regular patrol can arrive alongside the opening wave.
    // Let later waves build up to seven, keeping the lighter swarms intact.
    const int reinforcements = (operation.difficulty-1)/(swarm ? 2 : 4);
    const int count = std::min(7,4+wave/2+reinforcements) + (swarm ? 2 : 0);
    if (int(enemies.size())+count > mineLimit) { spawn = 1; return; }
    int lane = wave % int(std::size(lanes));
    if (distance(lanes[lane],player.pos)<900) lane = (lane+1)%int(std::size(lanes));
    const Vector2 approach = unit(delta(mine::hub,lanes[lane]));
    const Vector2 side{-approach.y,approach.x};
    // Stagger raiders and interceptors, changing the order of the sites
    // between waves. An unattended ring can change hands behind the player.
    const int first = wave == 0 ? 1 : int(random()*3)%3;
    for (int i=0; i<count; ++i) {
        const float offset = (i-(count-1)*.5f)*112;
        const Vector2 pos = bound(advance(advance(lanes[lane],side,offset),approach,-std::abs(offset)*.27f));
        const bool heavy = swarm ? i%4==1 : i%3==1;
        spawnFighter(pos,approach,heavy ? EnemyTier::RARE : EnemyTier::GRUNT,i%2 ? -1 : (first+i/2)%3,i);
    }
    ++mine.wave;
    spawn = spawnInterval(std::max(9.f,13.f-.65f*wave));
}

bool Flight::hasMagpie(std::optional<Vector2> wreck) const {
    if (faction!=Faction::Outcasts) return false;
    auto ready = [&](const Ship& ship, int model) {
        return ship.hp>0 && craftFor(faction,model).id==magpie.id &&
               (!wreck || distance(*wreck,ship.pos)<salvageRadius);
    };
    return ready(player,leadIndex) || std::any_of(wings.begin(),wings.end(),[&](const Escort& e) {
        return e.pilotId>=0 && ready(e.ship,e.craft);
    });
}

void Flight::leaveWreck(Vector2 pos) {
    // Cap the whole sortie so rebuilding raiders cannot sustain an endless attack.
    if (complete() || salvaged+int(wrecks.size())>=salvageLimit) return;
    if (opponent()==Faction::Outcasts || hasMagpie()) wrecks.push_back(pos);
}

void Flight::recoverWrecks() {
    // Called after combat and removal, so a destroyed salvager cannot collect
    // and adding a fighter cannot invalidate the simulation's enemy iterators.
    discard(wrecks,[&](Vector2 wreck) {
        if (faction==Faction::Outcasts) {
            if (!hasMagpie(wreck)) return false;
            ++salvaged;
            scrap+=wreckScrap;
            events.push_back({Effect::Salvage,wreck,salvageRate});
            return true;
        }
        if (int(enemies.size()) >= (mineMission() ? mineLimit : sectorLimit)) return false;
        const bool collected = std::any_of(enemies.begin(),enemies.end(),[&](const Enemy& e) {
            return e.fighter && e.magpieHull() && distance(wreck,e.pos)<salvageRadius;
        });
        if (!collected) return false;
        ++salvaged;
        events.push_back({Effect::Salvage,wreck});
        // Stagger incoming ships outside firing range. A distant wing can be
        // right on that route, so keep clear of the rest of the squadron too.
        const float offset = (player.pos.x<worldWidth/2 ? 1.f : -1.f)*(810+100*salvaged);
        Vector2 pos{player.pos.x+offset,wreck.y};
        for (float y : {100.f,900.f,1700.f,2500.f}) {
            if (distance(closestShip(*this,pos).pos,pos)>350) break;
            pos.y = y;
        }
        spawnFighter(pos,delta(player.pos,pos),EnemyTier::GRUNT);
        return true;
    });
}

void Flight::flyFighter(Enemy& e, const Ship& target, float dt) {
    if (e.objective >= 0 && (complete() || mine.owner[e.objective]==Control::Rival))
        e.objective = -1;
    const auto& craft = e.rig(opponent());
    auto& pilot = e.pilot;
    auto rollInt = [this](int low, int high) { return low + int(random()*(high-low+1)); };
    std::optional<float> shot;
    auto shoot = [&](float heading) { shot=heading; };
    rift::FighterAI ai{pilot,e.pos,craft.stats.speed,craft.stats.cooldown,rollInt,shoot};
    const Vector2 previous = e.pos;
    const float heading = pilot.direction;
    const rift::Target sighting{target.pos,target.velocity,pose(*this,target).radius()};
    if (opponent()==Faction::Outcasts && e.magpieHull() && !wrecks.empty() && !pilot.committed()) {
        // The salvage ship breaks off to tow scrap, even under fire.
        const auto nearest = std::min_element(wrecks.begin(),wrecks.end(),[&](Vector2 a,Vector2 b) {
            return distance(a,e.pos)<distance(b,e.pos);
        });
        const Vector2 course = delta(*nearest,e.pos);
        pilot.track(dt,sighting);
        ai.move(std::atan2(course.y,course.x)*RAD2DEG+90,dt);
    } else {
        std::optional<Vector2> waypoint;
        if (e.objective>=0) waypoint = mine::sites[e.objective];
        ai.update(dt,sighting,waypoint,pose(*this,e).radius());
    }
    pilot.finishStep(dt,e.pos,previous,heading);
    e.pos = keepInside(pose(*this,e));
    if (shot) {
        volley(bolts,pose(*this,e),flight::forward(*shot),craft.stats,craft.stats.power,true);
        events.push_back({Effect::EnemyFire,e.pos});
    }
}

void Flight::checkSquadronContacts() {
    auto ship = [&](std::size_t i) -> Ship& { return i ? wings[i-1].ship : player; };
    auto power = [&](const Ship& hull) {
        for (const auto& wing : wings)
            if (&hull==&wing.ship) return craftFor(faction,wing.craft).stats.power;
        return leadCraft().stats.power;
    };
    SeparateFleet(1+wings.size(), ship, [&](Ship& a, Ship& b, bool& touching) {
        if (a.hp<=0 || b.hp<=0) return false;
        if (!hull::mayContact(delta(a.pos,b.pos),touching)) return false;
        const auto hit = hull::contact(pose(*this,a),pose(*this,b),
            Vector2Add(a.velocity,a.recoil),Vector2Add(b.velocity,b.recoil),touching);
        if (!hit) return false;
        // Let pilots cross lanes in a tight turn without losing hull to
        // formation bumps. A fast head-on ram can still destroy both ships.
        if (hit->fresh && !approaching() && hit->closing>=160) {
            damage(a,int(std::round(HullDamage(hit->closing,power(b)))),DamageSource::FriendlyRam);
            damage(b,int(std::round(HullDamage(hit->closing,power(a)))),DamageSource::FriendlyRam);
        }
        if (!a.hp || !b.hp) return false;
        hit->separate(a.pos,b.pos,a.recoil,b.recoil);
        a.pos = keepInside(pose(*this,a));
        b.pos = keepInside(pose(*this,b));
        return true;
    });
}

void Flight::checkFighterContacts(Enemy& e) {
    auto& pilot = e.pilot;
    auto contact = [&](Ship& ship, const CampaignCraft& craft, bool& touching) {
        if (!ship.hp || e.hp<=0) return;
        if (!hull::mayContact(delta(ship.pos,e.pos),touching)) return;
        const auto hit = hull::contact(pose(*this,ship),pose(*this,e),
                                         Vector2Add(ship.velocity,ship.recoil),pilot.velocity,touching);
        if (!hit) return;
        // Protected hulls still bounce, but neither side gets a free ram
        // by ploughing through the rest of a formation during hit recovery.
        if (hit->fresh && ship.impactCooldown<=0 && pilot.collisionDamageCooldown<=0) {
            const auto& rival = e.rig(opponent());
            const int incoming = int(std::round(HullDamage(hit->closing,rival.stats.power,rift::collisionMultiplier(e.tier))));
            damage(ship,incoming,DamageSource::Ram);
            const int amount = int(std::round(HullDamage(hit->closing,craft.stats.power)));
            if (amount>0) {
                hitEnemy(e,amount,rift::Kill::Ram,nullptr,Vector2Negate(hit->normal));
                pilot.collisionDamageCooldown = impactGraceSeconds;
            }
        }
        if (ship.hp>0 && e.hp>0) {
            hit->separate(ship.pos,e.pos,ship.recoil,pilot.contactRecoil);
            ship.pos=keepInside(pose(*this,ship));
            e.pos=keepInside(pose(*this,e));
        }
    };
    contact(player,leadCraft(),e.touching[0]);
    for (std::size_t i=0; i<wings.size() && i+1<std::size(e.touching); ++i)
        contact(wings[i].ship,craftFor(faction,wings[i].craft),e.touching[i+1]);
}

void Flight::updateMine(float dt) {
    int friendly = 0, rival = 0;
    for (int i=0; i<3; ++i) {
        const Vector2 site = mine::sites[i];
        const bool here = distance(closestShip(*this,site).pos,site)<=mine::radius;
        const bool hostile = std::any_of(enemies.begin(),enemies.end(),[&](const Enemy& e){
            return distance(e.pos,site)<=mine::radius;
        });
        mine.contested[i] = here && hostile;
        auto& owner = mine.owner[i];
        if (!hostile) {
            mine.takeover[i] = 0;
            if (here && owner!=Control::Friendly) {
                owner = Control::Friendly;
                events.push_back({Effect::Collect,site});
            }
        } else if (!here && owner!=Control::Rival) {
            mine.takeover[i] += dt;
            if (mine.takeover[i] >= mine::takeoverSeconds) {
                owner = Control::Rival;
                mine.takeover[i] = 0;
            }
        }
        friendly += owner==Control::Friendly;
        rival += owner==Control::Rival;
    }
    mine.untilShipment -= dt;
    if (mine.untilShipment > .0001f) return;
    mine.untilShipment += mine::shipmentSeconds;
    mine.lastShipment = friendly>=2 ? Control::Friendly : rival>=2 ? Control::Rival : Control::Neutral;
    if (mine.lastShipment==Control::Friendly) {
        ++progress;
        if (complete()) {
            aether += mine::reward;
            issue(Order::Regroup);
        }
    } else if (mine.lastShipment==Control::Rival) {
        ++mine.rivalScore;
        if (mineLost()) failed = true;
    }
}

const Mothership::Node& Flight::nearestNode(Vector2 from) const {
    const auto* nearest = &mothership.core();
    float best = worldWidth + worldHeight;
    for (int i=0; i<Mothership::pylons; ++i) {
        const auto& node = mothership.nodes[i];
        if (!node.hp) continue;
        const float d = distance(from,node.pos);
        if (d<best) { nearest = &node; best = d; }
    }
    return *nearest;
}

void Flight::hitNode(Mothership::Node& node, int amount, const Laser* bolt) {
    if (!node.hp || amount<=0) return;
    if (bolt) events.push_back({Effect::Hit,bolt->position,amount,-1,bolt->direction});
    const bool core = &node==&mothership.core();
    if (core && progress<Mothership::pylons) return;
    node.hp = std::max(0,node.hp-amount);
    node.flash = .12f;
    if (node.hp) return;
    ++progress;
    events.push_back({core ? Effect::CoreDown : Effect::PylonDown,node.pos,progress});
    if (core) {
        mothership.pulse.reset();
        mothership.echo.reset();
        issue(Order::Regroup);
    }
}

bool Flight::inPulseZone(const Ship& ship) const {
    if (!mothership.pulse) return false;
    const auto body = pose(*this,ship);
    return hull::intersects(body,*mothership.pulse,blastRadius) ||
           (mothership.echo && hull::intersects(body,*mothership.echo,blastRadius));
}

void Flight::updateMothership(float dt) {
    auto& boss = mothership;
    for (auto& node : boss.nodes) node.flash = std::max(0.f,node.flash-dt);
    if (complete()) return;
    const bool exposed = progress==Mothership::pylons;
    if (spawn<=0) {
        // Reinforcements come from the far side of the arena, never on top of a pilot.
        const Vector2 gate{3450, player.pos.y<1300 ? 2130.f : 470.f};
        const int wave = opponent()==Faction::Outcasts ? 4 : 3;
        for (int i=0; i<wave && enemies.size()<8; ++i) {
            const Vector2 start{gate.x-115*i,gate.y};
            spawnFighter(start,delta(player.pos,start),i==1 ? EnemyTier::RARE : EnemyTier::GRUNT,-1,i);
        }
        // Apply the same threat scaling as other encounters. At threat 10
        // waves arrive every 5.5 seconds, then every 4.4 once the core opens.
        spawn = spawnInterval(exposed ? 8.f : 10.f);
    }

    // Lead the ship once, then keep the warning fixed for the full countdown.
    // Changing course after the warning appears should always be useful.
    boss.timer -= dt;
    if (boss.timer>0) return;
    if (!boss.pulse) {
        if (distance(player.pos,boss.core().pos)>1060) return;
        boss.pulse = bound(advance(player.pos,player.velocity,Mothership::warningSeconds*.8f));
        if (exposed) boss.echo = player.pos;
        boss.timer = Mothership::warningSeconds;
        return;
    }
    events.push_back({Effect::Blast,*boss.pulse});
    if (boss.echo) events.push_back({Effect::Blast,*boss.echo});
    // One volley can hit each hull only once, even where the two circles overlap.
    if (inPulseZone()) damage(player,Mothership::pulseDamage,DamageSource::MothershipPulse);
    for (auto& wing : wings)
        if (wing.ship.hp && inPulseZone(wing.ship)) damage(wing.ship,Mothership::pulseDamage,DamageSource::MothershipPulse);
    boss.pulse.reset();
    boss.echo.reset();
    boss.timer = exposed ? .65f : 1.35f;
}

int Flight::nearestExtractor() const {
    int closest = 0;
    for (int i=1; i<3; ++i)
        if (distance(player.pos,mine::sites[i]) < distance(player.pos,mine::sites[closest])) closest = i;
    return closest;
}

void Flight::issue(Order next) {
    if (!canReturn() || !liveWings()) return;
    order = next;
    for (auto& escort : wings) {
        const auto duty = effectiveOrder(escort);
        if (duty != Order::Mine) escort.leaveTear();
        escort.returning = duty == Order::Follow;
    }
    defendedSite = order==Order::Defend && mineMission() ? nearestExtractor() : -1;
    defence = defendedSite >= 0 ? mine::sites[defendedSite] : player.pos;
}

Order Flight::effectiveOrder(const Escort& escort) const {
    if (order == Order::Regroup) return order;
    if (escort.role == Role::Wing) return Order::Follow;
    Order duty = order;
    if (duty == Order::Auto) duty = escort.role == Role::Miner ? Order::Mine : Order::Follow;
    if (duty == Order::Mine && (!canReturn() || !hasTears())) return Order::Follow;
    return duty;
}

int Flight::selectTear(const Escort& escort) const {
    if (escort.tear>=0 && escort.tear<int(currents.size()) && currents[escort.tear].left>0)
        return escort.tear;

    // Spread the squadron across fresh tears, then share the last stock.
    int best = -1;
    float score = 0;
    for (int i=0; i<int(currents.size()); ++i) {
        if (currents[i].left<=0) continue;
        float d = distance(escort.ship.pos,currents[i].pos);
        if (d>=currentRadius && (active==i || std::any_of(wings.begin(),wings.end(),[i](const Escort& other) {
                return other.ship.hp>0 && other.tear==i;
            }))) d += worldWidth + worldHeight;
        if (best<0 || d<score) { best = i; score = d; }
    }
    return best;
}

const Current* Flight::harvesting(const Escort& escort) const {
    const int site = escort.tear;
    if (!canReturn() || !escort.ship.hp || site<0 || site>=int(currents.size())) return nullptr;
    const auto& tear = currents[site];
    return tear.left>0 && distance(escort.ship.pos,tear.pos)<currentRadius ? &tear : nullptr;
}

const Enemy* Flight::wingTarget(const Escort& escort, Order duty, Vector2 leaderPos) const {
    if (duty==Order::Regroup || (escort.returning && duty!=Order::Follow)) return nullptr;
    const Ship& wing = escort.ship;
    const float bonus = escort.upgrades.detectionBonus();
    const bool screen = mission==2 && highThreatSector(operation) && duty==Order::Follow;
    const Enemy* target = nullptr;
    float best = worldWidth + worldHeight;
    for (const auto& e : enemies) {
        if (e.hp<=0) continue;
        const Vector2 gap = delta(e.pos,wing.pos);
        const float d = length(gap);
        if (d<.01f || (duty!=Order::Attack && d>escortRange+bonus)) continue;
        // On dangerous patrols, cover the commander's firing pass and
        // close threats. An Attack order releases escorts to hunt freely.
        if (screen) {
            const auto fromLead = delta(e.pos,player.pos);
            const float range = length(fromLead);
            if (range>175 && dot(player.dir,fromLead)<.86f*range) continue;
        }
        // While catching up, cover threats ahead near the leader without
        // reversing course to pursue enemies behind the formation.
        if (escort.returning && (dot(wing.dir,gap)<.5f*d || distance(e.pos,leaderPos)>155)) continue;
        if (escort.role==Role::Wing && distance(e.pos,leaderPos)>230+bonus) continue;
        // Prefer a reachable firing pass over reversing for every closer contact.
        const float score = d - 100*dot(wing.dir,gap)/d;
        if (score<best) { target = &e; best = score; }
    }
    return target;
}

Vector2 Flight::wingAim(const Escort& escort, const Enemy& e) const {
    Vector2 velocity{};
    if (e.fighter) {
        velocity = e.pilot.velocity;
    } else {
        const auto pursuit = e.volatileType ? delta(closestShip(*this,e.pos).pos,e.pos)
                                            : zombiePursuit(*this,e.pos);
        const float d = length(pursuit);
        if (d<creaturePursuitRange && !(e.volatileType && (e.fuse>0 || d<110)))
            velocity = advance({},unit(pursuit),creatureSpeed(e,elapsed));
    }
    // Intercept the target on its present course. All bolts outrun their targets.
    const Vector2 gap = delta(e.pos,escort.ship.pos);
    const float speed = craftFor(faction,escort.craft).stats.shotSpeed;
    const float a = speed*speed-dot(velocity,velocity);
    const float b = dot(gap,velocity);
    const float time = (b+std::sqrt(b*b+a*dot(gap,gap)))/a;
    return advance(e.pos,velocity,time);
}

void Flight::flyWing(Escort& escort, int slot, float dt, const LeaderMotion& leader) {
    auto& wing = escort.ship;
    auto& wingInput = escort.input;
    const auto& craft = craftFor(faction,escort.craft);
    const auto duty = effectiveOrder(escort);
    const bool defend = duty==Order::Defend;
    const bool guard = escort.role==Role::Wing;
    if (duty==Order::Mine) {
        const int tear = selectTear(escort);
        if (tear!=escort.tear) { escort.tear = tear; escort.channel = 0; }
    } else escort.leaveTear();
    const bool mining = escort.tear>=0;
    const float circuit = guard ? 130.f : 140.f+30.f*slot;
    const auto turnCentre = duty==Order::Regroup ? std::nullopt : leader.turnCentre;
    Vector2 anchor = leader.pos;
    if (mining) anchor = currents[escort.tear].pos;
    else if (defend) anchor = defence;
    else if (turnCentre) anchor = bound(*turnCentre,circuit+30);
    else if (slot==2) anchor = advance(leader.pos,leader.dir,-105);
    const Vector2 home = delta(anchor,wing.pos);
    const float gap = length(home);
    // Rejoin the assigned circuit before committing to another pass.
    const float rejoin = defend ? 80.f : turnCentre ? circuit+15 : 155.f;
    if (duty==Order::Attack || mining || gap<rejoin) escort.returning = false;
    else if (gap>(defend ? 105.f : guard ? 200.f : 300.f)) escort.returning = true;

    const Enemy* target = wingTarget(escort,duty,leader.pos);
    const Mothership::Node* objective = nullptr;
    if (operation.finale && !approaching() && !complete() && !target &&
        (duty==Order::Attack || (duty==Order::Follow && !escort.returning))) {
        const auto& node = nearestNode(wing.pos);
        if (duty==Order::Attack || distance(leader.pos,node.pos)<escortRange)
            objective = &node;
    }
    // On automatic follow a crewed tug can break formation for nearby scrap.
    // Direct orders and mining still take precedence, and the pilot stays local.
    const Vector2* salvage = nullptr;
    if (order==Order::Auto && duty==Order::Follow && escort.pilotId>=0 && craft.id==magpie.id) {
        float best = 370;
        for (const auto& wreck : wrecks) {
            const float d = distance(wreck,wing.pos);
            if (d<best && distance(wreck,leader.pos)<430) {
                best = d;
                salvage = &wreck;
            }
        }
    }
    Vector2 course;
    bool brake = false;
    bool boostToCatch = guard ? gap>(wingInput.boost ? 110.f : 155.f) || (leader.boosting && dot(home,leader.dir)>35)
                              : gap>(wingInput.boost ? 140.f : 195.f);
    if (mining) {
        // Keep flying inside the collection radius, firing only on targets
        // that cross the nose without dragging us off the tear.
        course = orbitCourse(home,wing.dir,75.f+slot*8,slot==1 ? -1.f : 1.f);
        boostToCatch = gap>255;
    } else if (salvage) {
        course = delta(*salvage,wing.pos);
        brake = length(course)<145;
        boostToCatch = length(course)>235;
    } else if (target) {
        course = delta(wingAim(escort,*target),wing.pos);
        const float intercept = length(course);
        // On a long attack run, pass beside the leader before lining up the
        // shot. A rear escort would otherwise boost straight through the lead.
        if (duty==Order::Attack && intercept>escortRange) {
            const Vector2 ahead = unit(course);
            const Vector2 right{-ahead.y,ahead.x};
            const Vector2 toLead = delta(leader.pos,wing.pos);
            const float along = dot(toLead,ahead), across = dot(toLead,right);
            const float clearance = pose(*this,wing).radius()+pose(*this,player).radius();
            if (along>0 && along<escortRange && std::abs(across)<clearance)
                course = advance(toLead,right,across>=0 ? -clearance : clearance);
        }
        brake = intercept<145;
        boostToCatch = intercept>430;
    } else if (objective) {
        course = delta(objective->pos,wing.pos);
        brake = length(course)<180;
        boostToCatch = length(course)>540;
    } else if (defend) {
        // Circle the defended site in the same direction so patrols don't
        // meet head-on and repeatedly dodge outside the capture ring.
        course = orbitCourse(home,wing.dir,70.f+10.f*slot,1.f);
    } else if (turnCentre) {
        // Cover a looping leader on a wider circuit, clear of the inner turn.
        course = orbitCourse(home,wing.dir,circuit,1);
        // Tighten the turn when the faster hulls overshoot the circuit.
        brake = gap>circuit && dot(home,wing.dir)<0;
        boostToCatch = gap>300;
    } else {
        // Keep separate lanes as the leader turns. Aim ahead so the wing can
        // cruise through formation and let the leader pull away if overtaken.
        const Vector2 right{-leader.dir.y,leader.dir.x};
        const float side = slot==2 ? 0.f : slot==1 ? -1.f : 1.f;
        const Vector2 goal = advance(advance(anchor,leader.dir,65),right,side*95);
        course = delta(bound(goal,105),wing.pos);
        brake = gap<150 && dot(home,leader.dir)<(wingInput.brake ? 65.f : 15.f);
    }

    if (mothership.pulse) {
        // Break off a pass if it would take this escort through a marked burst.
        const auto predicted = advance(wing.pos,wing.velocity,mothership.timer);
        const float margin = blastRadius + pose(*this,wing).radius();
        auto avoid = [&](Vector2 centre) {
            if (distance(predicted,centre)>margin && distance(wing.pos,centre)>margin) return false;
            course = delta(wing.pos,centre);
            brake = false;
            boostToCatch = true;
            return true;
        };
        if (!avoid(*mothership.pulse) && mothership.echo) avoid(*mothership.echo);
    }
    if (!approaching()) avoidSquadron(*this,wing,course,brake,boostToCatch);
    const float error = std::atan2(wing.dir.x*course.y-wing.dir.y*course.x,dot(wing.dir,course))*RAD2DEG;
    const float limit = std::abs(error)>45 ? flight::tightTurnRate : flight::normalTurnRate;
    const float turn = std::clamp(error,-limit*dt,limit*dt);
    float nose = std::atan2(wing.dir.y,wing.dir.x)*RAD2DEG+90;
    // Release the throttle before stalling and let the reserve refill between bursts.
    const bool powered = escort.boost>(wingInput.boost || wingInput.brake ? .08f : .55f);
    wingInput = {turn/dt, powered && !brake && boostToCatch && std::abs(error)<25, powered && brake};
    wingInput.boost = flyShip(wing,craft,escort.upgrades,
                              {nose,escort.roll,escort.boost,escort.stalled,escort.stallTime},wingInput,dt);

    if (approaching() || duty==Order::Regroup) return;
    // Automatic cover in a dangerous sector needs a target to start aiming.
    if (highThreatSector(operation) && duty==Order::Follow && !target) {
        wing.charge = 0;
        return;
    }
    // Slow rapid-fire escorts without changing the damage of a fitted volley
    // or the cadence used in the mothership assault.
    const float cooldown = craft.stats.cooldown;
    const float interval = operation.finale ? cooldown : std::max(.35f,cooldown);
    wing.charge += dt*flight::fireRateScale(wingInput.brake)*(cooldown/interval);
    if (objective) {
        const Vector2 aim = delta(objective->pos,wing.pos);
        if (length(aim)<=craft.stats.range && dot(wing.dir,unit(aim))>.997f)
            fire(wing,craft,escort.upgrades.power(craft,escort.training));
        return;
    }
    if (!target || distance(target->pos,wing.pos)>escortRange+escort.upgrades.detectionBonus()) return;
    const Vector2 aim = delta(wingAim(escort,*target),wing.pos);
    // The intercept steers the pilot. Only fire along the actual nose, within 2.6 degrees.
    if (length(aim)<=craft.stats.range && dot(wing.dir,unit(aim))>.999f)
        fire(wing,craft,escort.upgrades.power(craft,escort.training));
}

Vector2 Flight::waypoint() const {
    if (riftTarget()) return rift;
    if (operation.finale) return nearestNode(player.pos).pos;
    if (mineMission()) {
        // Prefer a threatened friendly point, then the nearest unclaimed one.
        int choice = -1;
        float best = worldWidth + worldHeight;
        for (int i=0; i<3; ++i) {
            const bool ours = mine.owner[i] == Control::Friendly;
            if (ours && mine.takeover[i] == 0) continue;
            float score = distance(player.pos,mine::sites[i]);
            if (ours) score -= worldWidth;
            if (score < best) { choice = i; best = score; }
        }
        return mine::sites[choice < 0 ? nearestExtractor() : choice];
    }
    if (mission != 1 && !operation.retrieval) return beacon;
    float best = worldWidth + worldHeight;
    Vector2 target = player.pos;
    auto consider = [&](Vector2 p) {
        const float d = distance(p, player.pos);
        if (d < best) { best = d; target = p; }
    };
    if (operation.retrieval) {
        for (Vector2 pod : cargo) consider(pod);
    } else for (const auto& c : currents) if (c.left) consider(c.pos);
    return target;
}

void Flight::fire(Ship& ship, const CampaignCraft& craft, int power) {
    const auto& stats = craft.stats;
    if (ship.charge + .000001f < stats.cooldown) return;
    ship.charge = 0;
    const auto body=pose(*this,ship);
    volley(bolts,body,ship.dir,stats,power,false);
    if (ship.systems.extraDamage) {
        bolts.emplace_back(laserMuzzle(body),ship.dir,stats.shotSpeed,
                           Vector2Scale(stats.size,COMBAT_SIZE_SCALE),ship.systems.extraDamage,stats.range);
    }
    events.push_back({Effect::Fire, ship.pos});
}

void Flight::damage(Ship& ship, int amount, DamageSource source, const Laser* bolt) {
    const bool ram = source==DamageSource::Ram || source==DamageSource::FriendlyRam;
    if (!ship.hp || amount <= 0 || (ram && ship.impactCooldown > 0)) return;
    const int absorbed=ship.systems.absorb(amount);
    amount-=absorbed;
    const int hullLost = std::min(ship.hp,amount);
    ship.hp = std::max(0, ship.hp-amount);
    ship.hit = .15f;
    if (ram) ship.impactCooldown = impactGraceSeconds;
    int berth = -1;
    for (auto& escort : wings) {
        if (&ship != &escort.ship) continue;
        berth = escort.berth;
        if (!ship.hp) {
            escort.pod = escort.pilotId>=0;
            escort.leaveTear();
        }
        break;
    }
    events.push_back({Effect::Damage,bolt ? bolt->position : ship.pos,amount,berth,
                      bolt ? bolt->direction : Vector2{},rift::Kill::None,source,absorbed,false,hullLost});
    if (ship.hp) return;
    events.push_back({Effect::ShipDestroyed,ship.pos,0,berth});
    if (&ship == &player) failed = true;
    else leaveWreck(ship.pos);
}

void Flight::hitEnemy(Enemy& e, int amount, rift::Kill cause, const Laser* bolt, Vector2 impact) {
    if (e.hp <= 0 || amount <= 0) return;
    if (e.fighter && bolt && rift::tailshot(e.pilot.direction,bolt->direction)) {
        amount *= rift::tailshotMultiplier;
        events.push_back({Effect::Tailshot,e.pos});
    }
    e.hp -= amount;
    if (e.fighter) {
        e.pilot.hitFlashTimer = .15f;
        if (bolt) impact=bolt->direction;
        if (impact.x || impact.y) events.push_back({Effect::Hit,bolt ? bolt->position : e.pos,amount,-1,impact});
        if (e.hp<=0) {
            events.push_back({Effect::ShipDestroyed,e.pos,0,-1,impact,cause});
            leaveWreck(e.pos);
            // Scatter loose parts clear of the wreck and its supply canisters.
            const Vector2 towardCrew=unit(delta(closestShip(*this,e.pos).pos,e.pos));
            scrapDrops.push_back({bound(advance(e.pos,towardCrew,42)),rift::scrapDrop(e.tier)});
            const auto& craft = e.rig(opponent());
            if (cause!=rift::Kill::Ram) {
                const auto drift = Vector2Scale(flight::forward(e.pilot.direction),craft.stats.speed*.4f);
                const int base = rift::fighterStats(e.tier).repair;
                const int repair = highThreatSector(operation) ? (base+1)/2 : base;
                supplies.push_back({e.pos,drift,repair,rift::repairLifetime});
            }
            if (craft.bombs==4 || (opponent()==Faction::Outcasts && e.model==3))
                supplies.push_back({e.pos,{},0,bomb::pickupLifetime});
        }
    } else {
        events.push_back({e.hp <= 0 ? Effect::Destroy : Effect::Hit, e.pos});
    }
    if (e.hp <= 0 && cause!=rift::Kill::None) {
        ++kills;
        if (mission==2 && !operation.finale && !complete() &&
            distance(player.pos,beacon) <= patrolRadius) ++progress;
    }
}

void Flight::updateSupplies(float dt) {
    if (supplies.empty()) return;
    // Arcade damps a drifting repair by .985 per frame at 60 Hz.
    const float drag=std::pow(.985f,dt*60);
    discard(supplies,[&](Supply& drop) {
        drop.remaining -= dt;
        if (drop.remaining<=0) return true;
        if (!drop.repair) return collectDrop(*this,Effect::Rearm,drop.pos);
        drop.pos = bound(advance(drop.pos,drop.velocity,dt));
        drop.velocity = Vector2Scale(drop.velocity,drag);
        if (collectDrop(*this,Effect::Repair,drop.pos,drop.repair)) return true;
        if (player.hp<player.maxHp) {
            const Vector2 gap = delta(player.pos,drop.pos);
            const float range = length(gap);
            // A close fly-by pulls in the repair without requiring a full turn.
            if (range<100) drop.pos = advance(drop.pos,unit(gap),540*dt);
        }
        return false;
    });
}

void Flight::updateBombs(float dt) {
    auto blastSquadron = [&](Vector2 position, DamageSource source) {
        const float base = source==DamageSource::EnemyBomb ? bomb::targetDamage : bomb::selfDamage;
        auto blast = [&](Ship& ship) {
            const float fraction = hull::coverage(pose(*this,ship),position,bomb::blastRadius);
            damage(ship,int(std::round(base*fraction)),source);
        };
        blast(player);
        for (auto& wing : wings) blast(wing.ship);
    };
    auto contact = [&](Vector2 position) {
        if (operation.finale)
            for (const auto& node : mothership.nodes)
                if (node.hp && bomb::Within(position,node.pos,bomb::triggerRadius+node.radius)) return true;
        for (const auto& enemy : enemies) {
            if (enemy.hp<=0) continue;
            if (enemy.volatileType) {
                if (bomb::Within(position,enemy.pos,bomb::triggerRadius+creatureRadius)) return true;
                continue;
            }
            const auto body = enemy.fighter ? pose(*this,enemy) : zombiePose(enemy,elapsed);
            if (hull::intersects(body,position,bomb::triggerRadius)) return true;
        }
        return false;
    };
    auto detonate = [&](Vector2 position, bool hostile) {
        const auto source = hostile ? DamageSource::EnemyBomb : DamageSource::SquadronBomb;
        events.push_back({Effect::BombBlast,position,0,-1,{},rift::Kill::None,source});
        blastSquadron(position,source);
        if (!hostile && operation.finale) {
            for (auto& node : mothership.nodes) {
                const float fraction = bomb::BlastCoverage(position,node.pos,node.radius);
                hitNode(node,int(std::round(bomb::targetDamage*fraction)));
            }
        }
        const float base = hostile ? bomb::selfDamage : bomb::targetDamage;
        for (auto& enemy : enemies) {
            if (hostile && enemy.volatileType) continue;
            const float fraction = enemy.volatileType ? bomb::BlastCoverage(position,enemy.pos,creatureRadius)
                : hull::coverage(enemy.fighter ? pose(*this,enemy) : zombiePose(enemy,elapsed),position,bomb::blastRadius);
            hitEnemy(enemy, int(std::round(base*fraction)), hostile ? rift::Kill::None : rift::Kill::Bomb);
        }
        return !failed;
    };
    auto friendlyBlast = [&](Vector2 position) { return detonate(position,false); };
    rack.update(dt,contact,friendlyBlast);
    if (failed) return;
    for (auto& escort : wings) {
        auto& bay = escort.rack;
        bay.tick(dt);
        const auto& wing = escort.ship;
        if (wing.hp>0 && order!=Order::Regroup && bay.ready()) {
            // Don't leave a charge in the middle of our own formation.
            auto unsafe = [&](const Ship& other) {
                return &other!=&wing && other.hp>0 &&
                       hull::intersects(pose(*this,other),wing.pos,bomb::blastRadius);
            };
            const bool alliesClear = !unsafe(player) && std::none_of(wings.begin(),wings.end(),
                [&](const Escort& ally) { return unsafe(ally.ship); });
            if (alliesClear) for (const auto& e : enemies) {
                // Volatile creatures stop short to charge their own blast.
                if (e.hp<=0 || e.volatileType) continue;
                Vector2 velocity = e.pilot.velocity;
                if (!e.fighter) {
                    if (distance(wing.pos,e.pos)>bomb::blastRadius) continue;
                    velocity = Vector2Scale(unit(zombiePursuit(*this,e.pos)),creatureSpeed(e,elapsed));
                }
                const float radius=(e.fighter ? pose(*this,e) : zombiePose(e,elapsed)).radius();
                if (bay.tryDrop(wing.pos,wing.dir,e.pos,velocity,radius)) {
                    events.push_back({Effect::BombPlaced,wing.pos,bay.ammo,escort.berth,{},rift::Kill::None,DamageSource::SquadronBomb});
                    break;
                }
            }
        }
        bay.update(dt,contact,friendlyBlast);
        if (failed) return;
    }
    for (auto& e : enemies) {
        if (!e.fighter || e.hp<=0) continue;
        e.bombs.tick(dt);
        if (!e.bombs.ready()) continue;
        const auto direction = flight::forward(e.pilot.direction);
        auto drop = [&](const Ship& ship) {
            if (ship.hp<=0 || !e.bombs.tryDrop(hostileBombs,e.pos,direction,ship.pos,ship.velocity,pose(*this,ship).radius()))
                return false;
            events.push_back({Effect::BombPlaced,e.pos,e.bombs.ammo,-1,{},rift::Kill::None,DamageSource::EnemyBomb});
            return true;
        };
        if (!drop(player))
            for (const auto& wing : wings) if (drop(wing.ship)) break;
    }
    hostileBombs.update(dt,[&](Vector2 position) {
        if (hull::intersects(pose(*this,player),position,bomb::triggerRadius)) return true;
        for (const auto& wing : wings)
            if (wing.ship.hp>0 && hull::intersects(pose(*this,wing.ship),position,bomb::triggerRadius)) return true;
        for (const auto& enemy : enemies)
            if (!enemy.fighter && !enemy.volatileType && enemy.hp>0 &&
                hull::intersects(zombiePose(enemy,elapsed),position,bomb::triggerRadius)) return true;
        return false;
    },[&](Vector2 position) { return detonate(position,true); });
}

void Flight::harvest(int site, float& pull, float dt, const Escort* escort) {
    auto& tear = currents[site];
    const auto& ship=escort ? escort->ship : player;
    pull += dt / (ship.systems.has(Module::Mining) ? ship.systems.miningInterval() : harvestSeconds);
    if (pull + .000001f < 1) return;
    pull = std::max(0.f,pull-1);
    --tear.left;
    ++pulls;
    const int amount = std::uniform_int_distribution<int>(minAetherYield, maxAetherYield)(harvestRng);
    aether += amount;
    if (mission == 1) progress = std::min(aether, goal);
    events.push_back({Effect::Harvest, tear.pos, amount, escort ? escort->berth : -1});
    // One finite stock for everyone. Cancel concurrent pulls the instant it runs out.
    if (!tear.left) {
        if (active==site) { active = -1; channel = 0; }
        for (auto& escort : wings) if (escort.tear==site) escort.leaveTear();
    }
}

void Flight::interact(float dt) {
    // A lost pilot is picked up instantly. A near miss never cancels another interaction.
    for (auto& escort : wings) {
        if (!escort.pod || distance(player.pos,escort.ship.pos) >= 72) continue;
        escort.pod = false;
        escort.rescued = true;
        events.push_back({Effect::Rescue, escort.ship.pos});
    }
    // Any live squadron ship can collect loose parts. Only wrecks need a Magpie.
    discard(scrapDrops,[&](ScrapDrop& drop) {
        drop.remaining-=dt;
        if (drop.remaining<=0) return true;
        return collectDrop(*this,Effect::Scrap,drop.pos,drop.amount);
    });
    if (operation.retrieval) {
        discard(cargo,[&](Vector2 pod) {
            if (distance(player.pos,pod)>cargoRadius) return false;
            events.push_back({Effect::Cargo,pod,++progress});
            return true;
        });
    }
    discard(stones, [&](Vector2 p) {
        if (distance(player.pos, p) > pickupRadius) return false;
        ++stone;
        events.push_back({Effect::Collect, p});
        return true;
    });
    if (relicPosition && distance(player.pos,*relicPosition)<=pickupRadius) {
        events.push_back({Effect::Relic,*relicPosition});
        relicPosition.reset();
        relic = true;
    }

    // Only time spent continuously inside a site counts towards the next pull.
    constexpr int none = -1, rescue = -2;
    int site = none;
    if (mission == 0 && !operation.retrieval && !complete() && distance(player.pos, beacon) < rescueRadius) site = rescue;
    else for (int i=0; i<int(currents.size()); ++i) {
        if (currents[i].left && distance(player.pos, currents[i].pos) < currentRadius) site = i;
    }
    if (active != site) { active = site; channel = 0; }
    if (site == rescue) {
        channel += dt / 2.5f;
        if (channel + .000001f >= 1) {
            channel = 0;
            progress = 1;
            events.push_back({Effect::Rescue, beacon});
        }
    } else if (site != none) harvest(site,channel,dt);
    for (auto& escort : wings) {
        if (harvesting(escort)) harvest(escort.tear,escort.channel,dt,&escort);
        else escort.channel = 0;
    }
}

void Flight::flySquadron(float dt, Input input) {
    const auto& lead = leadCraft();
    const Vector2 previous = player.pos;
    // Seed each formation before the first input can reveal a change of course.
    if (elapsed==dt) {
        const auto cruise = Vector2Scale(player.dir,lead.stats.speed*leadUpgrades.speedScale()*WORLD_TRAVEL_SPEED_SCALE);
        for (auto& escort : wings) escort.leader.observe(0,{player.pos,player.dir,cruise,false,{}});
    }
    boosting = flyShip(player,lead,leadUpgrades,{heading,roll,boost,stalled,stallTime,player.velocity},input,dt);
    if (!approaching()) {
        player.charge += dt*flight::fireRateScale(input.brake && !roll.dodging());
        fire(player,lead,leadUpgrades.power(lead));
    }
    if (order==Order::Regroup && std::all_of(wings.begin(),wings.end(),[&](const Escort& e) {
            return !e.ship.hp || distance(e.ship.pos,player.pos)<200;
        })) order = Order::Follow;
    // If the leader's turning circle is tighter than the formation, guard its centre.
    std::optional<Vector2> turnCentre;
    if (order!=Order::Regroup) {
        const float omega = roll.reversing() ? 0.f : input.turnRate*DEG2RAD;
        const float speed = length(player.velocity);
        if (std::abs(omega)*110 > speed)
            turnCentre = advance(player.pos,{-player.dir.y,player.dir.x},speed/omega);
        else if (distance(player.pos,previous) < .25f*speed*dt) // Pinned against the perimeter.
            turnCentre = player.pos;
    }
    const LeaderMotion current{player.pos,player.dir,player.velocity,boosting,turnCentre};
    for (int i=0; i<int(wings.size()); ++i) {
        auto& escort = wings[i];
        if (!escort.ship.hp) continue;
        const int slot = formationSlot(i);
        // Each pilot follows the last known course until the turn registers.
        auto leader = escort.leader.observe(dt,current,.5f+.1f*slot);
        leader.pos = bound(advance(leader.pos,leader.velocity,escort.leader.age()));
        flyWing(escort,slot,dt,leader);
    }
}

void Flight::step(float dt, Input input) {
    const bool wasComplete = complete();
    const float previousTime = elapsed;
    elapsed += dt;
    if (approaching()) {
        flySquadron(dt,input);
        checkSquadronContacts();
        checkRift();
        return;
    }
    spawn -= dt;
    auto updateSystems=[&](Ship& ship,int berth) {
        if (ship.hp<=0) return;
        ship.zombieHitCooldown = std::max(0.f,ship.zombieHitCooldown-dt);
        ship.systems.update(dt);
        const int before=ship.hp;
        ship.systems.repair(dt,ship.hp,ship.maxHp);
        if (ship.hp>before) events.push_back({Effect::DroneRepair,ship.pos,ship.hp-before,berth});
    };
    updateSystems(player,-1);
    for (auto& wing : wings) updateSystems(wing.ship,wing.berth);
    if (operation.finale) {
        updateMothership(dt);
        if (failed) return;
    } else if (mineMission()) {
        if (!complete() && spawn <= 0) launchWave();
    } else {
        updateEncounters(dt);
        if (!complete() && mission==1 && objectiveRushes<2 && pulls>=3+pullsPerTear*objectiveRushes) {
            const float angle = random()*2*PI;
            const Vector2 axis{std::cos(angle),std::sin(angle)};
            for (float side : {-1.f,1.f}) {
                const Vector2 site = bound(advance(player.pos,axis,side*410));
                if (enemies.size()<sectorLimit && distance(site,player.pos)>280)
                    enemies.push_back(creature(site,side>0,creatureArtRng));
            }
            ++objectiveRushes;
        }
    }

    for (auto& e : enemies) {
        if (!e.fighter) continue;
        e.pilot.beginStep(dt);
        e.zombieHitCooldown = std::max(0.f,e.zombieHitCooldown-dt);
    }
    auto ageHitState = [dt](Ship& ship) {
        ship.hit = std::max(0.f, ship.hit-dt);
        ship.impactCooldown = std::max(0.f, ship.impactCooldown-dt);
    };
    ageHitState(player);
    for (auto& escort : wings) ageHitState(escort.ship);
    updateSupplies(dt);
    if (input.bomb && rack.drop(player.pos))
        events.push_back({Effect::BombPlaced,player.pos,rack.ammo,-1,{},rift::Kill::None,DamageSource::SquadronBomb});
    updateBombs(dt);
    if (failed) return;

    const Vector2 previousPlayer = player.pos;
    const auto inFlight=bolts.size();
    flySquadron(dt,input);
    std::size_t index=0;
    discard(bolts, [&](Laser& b) {
        // Newly fired bolts begin at the mounts on this frame, just like
        // enemy fire. Sweep the full drawn bolt between simulation steps.
        if (index++>=inFlight) return false;
        if (!b.Update(dt)) return true;
        float first=2;
        auto nearer = [&](const auto& target) {
            return target.hp>0 && b.mayReach(target.pos) && b.nearer(pose(*this,target),first);
        };
        auto nearerZombie = [&](const Enemy& e) {
            if (e.fighter || e.hp<=0) return false;
            if (!e.volatileType) return b.mayReach(e.pos) && b.nearer(zombiePose(e,elapsed),first);
            if (first<=1 || distance(b.position,e.pos)>creatureRadius+b.size.x) return false;
            first=1;
            return true;
        };
        if (b.fromEnemy) {
            Ship* hit=nearer(player) ? &player : nullptr;
            for (auto& wing : wings)
                if (nearer(wing.ship)) hit=&wing.ship;
            Enemy* zombie = nullptr;
            for (auto& e : enemies)
                if (!e.volatileType && nearerZombie(e)) zombie=&e;
            if (!hit && !zombie) return false;
            b.position=b.at(first);
            if (zombie) hitEnemy(*zombie,b.damage,rift::Kill::None,&b);
            else damage(*hit,b.damage,DamageSource::EnemyLaser,&b);
            return true;
        }
        Enemy* hit=nullptr;
        for (auto& e : enemies)
            if (e.fighter ? nearer(e) : nearerZombie(e)) hit=&e;
        if (hit) {
            b.position=b.at(first);
            hitEnemy(*hit,b.damage,rift::Kill::Laser,&b);
            return true;
        }
        if (operation.finale) {
            for (auto& node : mothership.nodes) {
                if (!node.hp || distance(b.position,node.pos)>node.radius) continue;
                hitNode(node,b.damage,&b);
                return true;
            }
        }
        return false;
    });

    const orbit::Sweep sweep(radar,previousTime,elapsed);
    for (auto& e : enemies) {
        if (e.hp <= 0) continue;
        const Vector2 previousDelta = delta(e.pos,previousPlayer);
        Ship& target = closestShip(*this,e.pos);
        const float d = distance(target.pos, e.pos);
        if (e.fighter) {
            flyFighter(e,target,dt);
        } else if (e.volatileType && (e.fuse > 0 || d < 110)) {
            e.fuse += dt/.9f;
            if (e.fuse >= 1) {
                e.hp = 0;
                events.push_back({Effect::Blast, e.pos});
                if (hull::intersects(pose(*this,player),e.pos,blastRadius)) damage(player, 24, DamageSource::CreatureBlast);
                for (auto& escort : wings)
                    if (hull::intersects(pose(*this,escort.ship),e.pos,blastRadius)) damage(escort.ship, 24, DamageSource::CreatureBlast);
            }
        } else if (e.volatileType) {
            if (d < creaturePursuitRange) e.pos = advance(e.pos,unit(delta(target.pos,e.pos)),creatureSpeed(e,elapsed)*dt);
        } else {
            const auto pursuit = zombiePursuit(*this,e.pos);
            const float gap = length(pursuit);
            if (gap > .001f && gap < creaturePursuitRange) {
                e.creatureFacing = Vector2Scale(pursuit,1.f/gap);
                e.pos = advance(e.pos,e.creatureFacing,std::min(gap,creatureSpeed(e,elapsed)*dt));
            }
            const auto body = zombiePose(e,elapsed);
            auto touch = [&](Ship& ship) {
                if (ship.hp<=0 || ship.zombieHitCooldown>0) return;
                if (!hull::overlaps(body,pose(*this,ship))) return;
                damage(ship,etherZombie::contactDamage,DamageSource::CreatureContact);
                ship.zombieHitCooldown = etherZombie::contactInterval;
            };
            touch(player);
            for (auto& escort : wings) touch(escort.ship);
            for (auto& fighter : enemies) {
                if (!fighter.fighter || fighter.hp<=0 || fighter.zombieHitCooldown>0 ||
                    !hull::overlaps(body,pose(*this,fighter))) continue;
                fighter.zombieHitCooldown = etherZombie::contactInterval;
                hitEnemy(fighter,etherZombie::contactDamage,rift::Kill::None);
            }
        }
        if (!e.fighter && sweep.crosses(previousDelta,delta(e.pos,player.pos))) e.echo={e.pos,elapsed};
    }
    int fighters = 0;
    for (auto& e : enemies) {
        if (!e.fighter || e.hp<=0) continue;
        checkFighterContacts(e);
        if (e.hp>0) ++fighters;
    }
    checkSquadronContacts();
    if (fighters>1) separateRaiders(*this);
    discard(enemies, [](const Enemy& e){ return e.hp <= 0; });
    if (!failed && mineMission() && !complete()) updateMine(dt);
    if (!failed) {
        interact(dt);
        checkRift();
    }
    if (!wasComplete && complete()) events.push_back({Effect::Complete, player.pos});
    if (!wrecks.empty()) {
        if (failed || crossing() || (faction==Faction::Outcasts ? !hasMagpie() : complete())) wrecks.clear();
        else recoverWrecks();
    }
}

void Flight::update(float dt, Input input) {
    events.clear();
    // Short steps prevent fast bolts skipping through targets on slower devices.
    dt = std::min(dt, .25f);
    if (failed || extracted) return;
    if (crossing()) {
        transit = std::min(1.f, transit + dt/crossingSeconds);
        if (transit >= 1) {
            if (approaching()) enterSector();
            else if (complete()) extracted = true;
            else failed = true;
        }
        return;
    }
    while (dt > 0 && !failed && !crossing()) {
        // At 30 Hz, rounding can leave a fourth, nanosecond-long slice that
        // replaces the last real step's velocity and boost state.
        constexpr float stepTime = 1.f/90;
        const float slice = dt-stepTime > .000001f ? stepTime : dt;
        step(slice, input);
        input.roll = 0;
        input.dodge = {};
        input.bomb = input.flip = false;
        dt -= slice;
    }
}
}
