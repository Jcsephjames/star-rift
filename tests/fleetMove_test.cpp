#include "fleetMove.hpp"
#include "territoryChart.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <initializer_list>

using namespace campaign;

static bool samePoint(Vector2 a, Vector2 b) {
    return a.x == b.x && a.y == b.y;
}

static void arrival(FleetMove move, bool battle, bool skip) {
    assert(move.travelling() && !move.fighting() && move.progress() == 0 && move.reveal() == 0);
    assert(!move.update(move.flightTime / 2, false));
    assert(move.progress() > 0 && move.progress() < 1 && !move.fighting());
    if (battle) {
        assert(!move.update(move.flightTime / 2, false));
        assert(move.travelling() && move.fighting() && move.progress() == 1);
    } else assert(move.clashTime == 0);

    // Arrival launches one mission or resolves one AI turn, even when skipped.
    int arrivals = 0;
    for (int frame = 0; move.travelling() && frame < (skip ? 1 : 300); ++frame)
        arrivals += move.update(1.f/60, skip);
    assert(arrivals == 1 && !move.travelling() && !move.fighting());
    assert(move.elapsed >= move.flightTime + move.clashTime);
    assert(move.progress() == 1 && move.reveal() < .05f);
    assert(!move.update(1.f, skip) && move.reveal() == 1);
    assert(!move.update(1.f, true) && move.reveal() == 1);
}

static void playerRoutes() {
    Profile p;
    p.faction = Faction::Outcasts;
    p.home = 1;
    p.map.setMothership(Side::Friendly,p.home);
    p.map.regions = {};
    p.map.regions[p.home].areas[8] = Side::Friendly;
    p.map.regions[5].areas[0] = Side::Friendly;
    TurnResult turn;
    turn.actor = Side::Friendly;
    turn.target = {5, 3};
    FleetMove move;
    for (Side site : {Side::Neutral, Side::Enemy, Side::Outcasts, Side::Friendly}) {
        p.map.regions[5].areas[3] = turn.previousSite = site;
        move.start(p, turn);
        assert(move.origin.matches(p.home, 8) && samePoint(move.from, chartPoint(move.origin)));
        assert(samePoint(move.to, chartPoint(turn.target)));
        // Hostile destinations begin a playable sortie, never an automatic clash.
        arrival(move, false, false);
        arrival(move, false, true);
    }

    // Even when the home port itself is under attack, fly in from another site.
    turn.target = p.map.pending = {p.home, 8};
    p.map.phase = Side::Enemy;
    p.map.regions[5].areas[3] = Side::Neutral;
    move.start(p, turn);
    assert(move.origin.matches(5, 0) && samePoint(move.to, chartPoint(p.map.pending)));
    arrival(move, false, false);
    p.map.regions[5].areas[0] = Side::Neutral;
    move.start(p, turn);
    assert(!move.origin.valid() && samePoint(move.from,mothershipPoint(p,turn.actor)));
    assert(!samePoint(move.from, move.to));
    arrival(move, false, true);
    p.map.phase = Side::Friendly;
    p.map.pending = {};
    p.map.regions[p.home].areas[8] = turn.previousSite = Side::Enemy;
    move.start(p, turn);
    assert(!move.origin.valid() && samePoint(move.from,mothershipPoint(p,turn.actor)));
    arrival(move, false, false);
}

static void playerRoster() {
    Profile p;
    p.faction = Faction::Outcasts;
    p.pilots[1].hired = p.pilots[2].hired = true;
    // A legacy commander may occupy any berth. Escorts keep their sortie order.
    p.berths[0] = {2, 1};
    p.berths[1] = {1, commander};
    p.berths[2] = {3, 2, Role::Miner};
    p.berths[3] = {0, 0, Role::Wing};
    TurnResult turn;
    turn.actor = Side::Friendly;
    turn.target = p.map.opening();
    FleetMove move;
    auto check = [&](std::initializer_list<int> expected) {
        move.start(p, turn);
        assert(move.leaderCraft == 1 && move.wingCount == int(expected.size()));
        assert(std::equal(expected.begin(), expected.end(), move.wingCraft.begin()));
    };
    check({2, 3, 0});
    p.pilots[2].recovering = true;
    check({2, 0});
    p.berths[0].pilot = vacant;
    check({0});
    p.berths[3] = {};
    check({});
}

static void playerCapture() {
    Profile p;
    const int r=p.home;
    auto& region=p.map.regions[r];
    region.areas.fill(Side::Enemy);
    std::fill_n(region.areas.begin(),majority-1,Side::Friendly);
    const Target target{r,majority-1};
    const auto op=p.operation(r,target.area);
    FleetMove move;
    move.start(p,{Side::Friendly,target,Side::Enemy,Side::Neutral,1});
    assert(move.update(0,true));
    assert(region.owner()==Side::Neutral && region.areas[target.area]==Side::Enemy);
    assert(p.map.phase==Side::Friendly && !p.map.defending());

    const auto result=p.map.resolve(op,true);
    assert(result.actor==Side::Friendly && result.previousSite==Side::Enemy);
    assert(result.previousOwner==Side::Neutral && region.owner()==Side::Friendly);
    assert(p.map.phase==Side::Outcasts);
    // A fresh reveal after the debrief cannot emit another arrival.
    move={};
    assert(!move.travelling() && move.reveal()==0);
    assert(!move.update(FleetMove::revealTime/2,false) && move.reveal()==.5f);
    assert(!move.update(FleetMove::revealTime/2,true) && move.reveal()==1);
}

static void carrierOrigins() {
    Profile p;
    constexpr Side sides[]={Side::Friendly,Side::Enemy,Side::Outcasts};
    for (int r=0;r<regionCount;++r) {
        p.home=r;
        for (Side side:sides) p.map.setMothership(side,r);
        for (Side side:sides) {
            const auto start=mothershipPoint(p,side);
            assert(regionAt(start)==r);
            for (Side other:sides)
                if (side!=other) assert(!samePoint(start,mothershipPoint(p,other)));
            TurnResult turn;
            turn.actor=side;
            turn.target={r,0};
            FleetMove move;
            move.start(p,turn);
            assert(!move.origin.valid() && samePoint(move.from,start));
            assert(!samePoint(move.from,move.to) && move.travelling());
        }
    }
}

int main() {
    playerRoutes();
    playerRoster();
    playerCapture();
    carrierOrigins();
    for (int r = 0; r < regionCount; ++r) {
        for (int a = 0; a < areasPerRegion; ++a) {
            const auto point = chartPoint({r, a});
            assert(regionAt(point) == r && chartAreaAt(point, r) == a);
            assert(chartAreaAt(point, (r + 1) % regionCount) == -1);
        }
    }
    assert(regionAt(chartPoint({})) == -1);

    Profile p;
    FleetMove move;
    for (Side actor : {Side::Enemy, Side::Outcasts}) {
        p.map.regions = {};
        TurnResult turn;
        turn.actor = actor;
        turn.target = {4, 2};
        const auto dest = chartPoint(turn.target);
        move.start(p, turn);
        assert(!move.origin.valid() && samePoint(move.from,mothershipPoint(p,actor)) && move.travelling());
        assert(samePoint(move.to, dest) && std::isfinite(move.bend.x) && std::isfinite(move.bend.y));

        p.map.regions[0].areas[1] = actor;
        move.start(p, turn);
        assert(move.origin.matches(0, 1) && samePoint(move.from, chartPoint(move.origin)));
        p.map.regions[4].areas[7] = actor;
        const Side other = actor == Side::Enemy ? Side::Outcasts : Side::Enemy;
        for (Side site : {Side::Neutral, Side::Friendly, other}) {
            p.map.regions[4].areas[2] = turn.previousSite = site;
            move.start(p, turn);
            assert(move.origin.matches(4, 7) && samePoint(move.from, chartPoint(move.origin)));
            assert(samePoint(move.to, dest));
            for (bool skip : {false, true}) arrival(move, site == other, skip);
            assert(move.update(0, true) && !move.update(0, true)); // Skip directly from launch.
        }
        // A pass clears the previous route and never emits an arrival.
        move.start(p, {});
        assert(!move.origin.valid() && !move.travelling() && !move.fighting());
        assert(!move.update(1.f, false) && !move.update(1.f, true));
    }
}
