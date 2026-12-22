#include "campaignProfile.hpp"
#include <cassert>

using namespace campaign;

static void factionRelations() {
    for (auto player : {Faction::Relay, Faction::Foundry, Faction::Outcasts}) {
        assert(relation(player,player)==Relation::Friendly);
        auto primary=primaryRival(player), secondary=secondaryRival(player);
        for (auto other : {primary,secondary}) {
            assert(relation(player,other)==relation(other,player));
            assert(relation(player,other)==(player==Faction::Outcasts || other==Faction::Outcasts ?
                                             Relation::Hostile : Relation::AtWar));
        }

        // For equal fronts both major fleets raid each other first, including
        // when both are AI-controlled and the player commands the Outcasts.
        for (Side actor : {Side::Enemy,Side::Outcasts}) {
            const auto fleet=actor==Side::Enemy ? primary : secondary;
            if (fleet==Faction::Outcasts) continue;
            const auto other=actor==Side::Enemy ? Side::Outcasts : Side::Enemy;
            WarMap map;
            map.phase=actor;
            map.rounds=3;
            map.regions[0].areas[0]=Side::Friendly;
            map.regions[0].areas[1]=other;
            const auto target=map.previewAI(primary,secondary);
            assert(target.previousSite==(player==Faction::Outcasts ? other : Side::Friendly));
            // A stronger foothold makes the Outcasts worth attacking too.
            map.regions[0].areas[player==Faction::Outcasts ? 0 : 1]=Side::Neutral;
            map.regions[1].areas[0]=actor;
            map.regions[1].areas[1]=player==Faction::Outcasts ? Side::Friendly : other;
            assert(map.previewAI(primary,secondary).target.matches(1,1));

            // Once the Outcasts control a region, each major fleet sends one
            // raid in three their way, even far from a well-established front.
            const Side raiders=player==Faction::Outcasts ? Side::Friendly : other;
            const Side warTarget=player==Faction::Outcasts ? other : Side::Friendly;
            map.regions={};
            map.regions[0].areas.fill(actor);
            map.regions[0].areas[0]=warTarget;
            auto& base=map.regions[1].areas;
            std::fill_n(base.begin(),majority-1,raiders);
            map.rounds=fleet==Faction::Relay ? 7 : 11;
            assert(map.previewAI(primary,secondary).previousSite==warTarget);
            base[majority-1]=raiders;
            map.lastAction={1,majority-1};
            for (int round=4; round<=24; round+=4) {
                map.rounds=round-1;
                const auto attack=map.previewAI(primary,secondary);
                const bool hunt=round%12==(fleet==Faction::Relay ? 8 : 0);
                assert(attack.previousSite==(hunt ? raiders : warTarget));
                if (hunt && raiders==Side::Friendly) assert(!attack.target.matches(1,majority-1));
            }
        }
    }

    // A contested front with valuable sites draws the Outcasts away from
    // their own foothold. Raids alternate targets and respect the last sortie.
    WarMap map;
    map.phase=Side::Outcasts;
    map.regions[map.mothership(Side::Outcasts)].areas[0]=Side::Outcasts;
    auto& front=map.regions[3];
    front.areas[1]=Side::Friendly;
    front.areas[2]=front.areas[3]=Side::Enemy;
    const auto move=map.outcastMove();
    assert(move.region==3 && front.areas[move.area]==Side::Neutral);
    const auto loot=facilityAt(move.region,move.area);
    assert(loot==Facility::Mine || loot==Facility::Trading || loot==Facility::Yard);
    map.rounds=2;
    assert(map.outcastMove().matches(3,2)); // Trade post over an outpost.
    map.rounds=5;
    assert(map.outcastMove().matches(3,1));
    map.lastAction={3,1};
    assert(!map.outcastMove().matches(3,1));
}

static void seededHomes() {
    constexpr int rim[] = {0, 1, 4, 7, 9, 8, 5, 2};
    bool seen[4][regionCount]{};
    for (unsigned seed = 0; seed < 256; ++seed) {
        WarMap map;
        map.rounds = 7;
        map.phase = Side::Enemy;
        map.pending = map.lastAction = {2, 5};
        map.destroyed = Side::Enemy;
        map.regions[3].areas.fill(Side::Friendly);
        map.start(seed);
        WarMap replay;
        replay.start(seed);
        assert(map.valid(0) && !map.won());
        assert(map.count(Side::Neutral) == regionCount && map.mothership(Side::Neutral)==-1);
        bool occupied[regionCount]{};
        for (auto side : {Side::Friendly, Side::Enemy, Side::Outcasts}) {
            const int r=map.mothership(side);
            assert(r==replay.mothership(side) && !occupied[r]);
            occupied[r]=seen[int(side)][r]=true;
        }
        for (int r = 0; r < regionCount; ++r) {
            const auto& region = map.regions[r];
            assert(region.areas == replay.regions[r].areas);
            assert(region.count(Side::Neutral)==areasPerRegion);
        }
        for (unsigned i = 0; i < std::size(rim); ++i) {
            const auto stationed = [&](unsigned offset) {
                return occupied[rim[(i+offset)%std::size(rim)]];
            };
            if (stationed(0)) assert(!stationed(1) && (stationed(2) || stationed(3)));
        }
        const auto start = map.opening();
        assert(start.valid() && replay.opening().matches(start.region, start.area));
        const auto& home = map.regions[start.region];
        assert(home.owner() == Side::Neutral && start.region==map.mothership(Side::Friendly));
        auto op = map.operation(start.region, start.area);
        assert(op.mission == 0 && op.difficulty == 1 && op.credits == contracts[0].credits);
        assert(!op.defence && !op.contested && !op.defenders);
        const auto harvest=map.operation(start.region,(start.area+1)%contractCount);
        assert(harvest.mission==1 && harvest.difficulty==2 && !harvest.contested && !harvest.defenders);
        const Target raid = map.outcastMove(), move = map.rivalMove(Faction::Foundry);
        assert(raid.valid() && raid.region==map.mothership(Side::Outcasts));
        assert(move.valid() && move.region==map.mothership(Side::Enemy));
        assert(replay.outcastMove().matches(raid.region, raid.area));
        assert(replay.rivalMove(Faction::Foundry).matches(move.region, move.area));
        // Each fleet must act from an empty map. Outcasts begin expanding
        // beyond the first majority while the player protects their one site.
        for (int i = 0; i < 30 && map.count(Side::Outcasts) < 2; ++i) {
            map.resolve(map.operation(start.region, start.area), true);
            for (int turn = 0; turn < 2; ++turn) {
                const auto action=map.advanceAI(seed % 2 ? Faction::Foundry : Faction::Relay);
                assert(action.target.valid());
                if (map.defending()) map.resolve(map.operation(0, 0), true);
                for (Side side : {Side::Friendly,Side::Enemy,Side::Outcasts})
                    assert(map.mothership(side)==replay.mothership(side));
            }
        }
        assert(map.count(Side::Outcasts) >= 2);
    }
    for (auto side : {Side::Friendly, Side::Enemy, Side::Outcasts}) {
        for (int r : rim) assert(seen[int(side)][r]);
        assert(!seen[int(side)][3] && !seen[int(side)][6]);
    }
    WarMap lost;
    for (auto& region : lost.regions) region.areas.fill(Side::Enemy);
    const auto fallback = lost.opening();
    assert(fallback.valid() && lost.operation(fallback.region, fallback.area).mission == 0);
}

static void startingMap(Faction faction) {
    Profile p;
    p.faction = faction;
    p.startMap(73);
    assert(p.home == p.map.opening().region);
    assert(p.opponent() == (faction == Faction::Relay ? Faction::Foundry : Faction::Relay));
    assert(p.secondOpponent() == (faction == Faction::Outcasts ? Faction::Foundry : Faction::Outcasts));
    assert(p.factionFor(Side::Friendly) == faction && p.factionFor(Side::Enemy) == p.opponent());
    assert(p.factionFor(Side::Outcasts) == p.secondOpponent());
    assert(p.map.valid(0) && !p.map.conquered());
    assert(p.map.phase == Side::Friendly && !p.map.rounds && !p.map.defending());
    assert(p.map.count(Side::Neutral)==regionCount);

    // Include occupied ground as well as the empty opening. Check that each
    // faction is correctly represented when defending its own site.
    for (Side side : {Side::Enemy,Side::Outcasts})
        p.map.regions[p.map.mothership(side)].areas[0]=side;
    // The completed navigation branch opens all 100 areas on the player's turn.
    p.researchTiers[branchOf(Tech::Network)] = tiersPerBranch;
    Flight f;
    for (int r = 0; r < regionCount; ++r) {
        for (int a = 0; a < areasPerRegion; ++a) {
            const Operation offer = p.operation(r, a);
            assert(offer.difficulty >= 1 && offer.difficulty <= maxDifficulty && offer.credits > 0);
            assert(p.launch(f, r, a, 73));
            assert(f.operation.region == r && f.operation.area == a && f.factionId() == faction);
            assert(f.mission == offer.mission && f.operation.credits == offer.credits);
            assert(f.operation.difficulty == offer.difficulty && f.operation.defenders == offer.defenders);
            assert(!f.operation.defence && f.operation.contested == offer.contested);
            assert(f.opponent() == (offer.outcasts ? p.secondOpponent() : p.opponent()));
            assert(f.opponent() != faction);
            const auto& region = p.map.regions[r];
            const Side owner = region.areas[a];
            if (owner == Side::Enemy || owner == Side::Outcasts) {
                assert(f.opponent() == p.factionFor(owner));
                assert(offer.defenders == region.strength(owner) + (f.opponent() == Faction::Outcasts ? 2 : 0));
            }
        }
    }
    assert(!p.sorties && !p.credits && p.map.phase == Side::Friendly);
}

static void controlAndRewards() {
    Region region;
    std::fill_n(region.areas.begin(), 5, Side::Friendly);
    assert(region.owner() == Side::Neutral); // A plurality alone is insufficient.
    std::fill_n(region.areas.begin() + 5, 5, Side::Enemy);
    assert(region.owner() == Side::Neutral);
    region.areas[5] = Side::Friendly;
    assert(region.owner() == Side::Friendly);
    region.areas[5] = region.areas[4] = Side::Enemy;
    assert(region.owner() == Side::Enemy);

    WarMap map;
    map.regions = {};
    map.regions.front().areas.fill(Side::Friendly);
    const auto easy = map.operation(0, 0);
    const auto harder = map.operation(0, 4);
    assert(easy.mission == harder.mission && easy.difficulty == 1 && easy.credits == 250);
    assert(harder.difficulty > easy.difficulty && harder.credits > easy.credits);

    // Keep the mission and hazard fixed while the same front grows stronger.
    auto& front = map.regions[4];
    auto previous = easy;
    int strength = 0;
    for (int held : {1, 4, 7, 10}) {
        std::fill_n(front.areas.begin(), held, Side::Enemy);
        auto offer = map.operation(4, 0);
        ++strength;
        assert(offer.defenders == strength && front.strength(Side::Enemy) == strength);
        assert(offer.difficulty >= previous.difficulty && offer.credits > previous.credits);
        previous = offer;
    }
    front.held = fortifyCycles;
    assert(map.operation(4, 0).defenders == previous.defenders + 1);

    // Local allies intercept more of an incoming raid as our foothold grows.
    front = {};
    map.phase = Side::Enemy;
    map.pending = {4, 0};
    for (int held : {1, 4, 7, 10}) {
        std::fill_n(front.areas.begin(), held, Side::Friendly);
        const auto defence = map.operation(4, 0);
        assert(defence.defence && defence.defenders == 5 - front.strength(Side::Friendly));
    }
}

static void expectSites(const WarMap& before, const WarMap& after,
                        Target changed = {}, Side owner = Side::Neutral) {
    for (int r = 0; r < regionCount; ++r)
        for (int a = 0; a < areasPerRegion; ++a)
            assert(after.regions[r].areas[a] ==
                   (changed.matches(r, a) ? owner : before.regions[r].areas[a]));
}

static void mothershipsAndWarnings() {
    WarMap legacy;
    legacy.startLegacy();
    for (Side side : {Side::Friendly,Side::Enemy,Side::Outcasts}) {
        const int home=legacy.mothership(side);
        assert(legacy.regions[home].count(side)==(side==Side::Outcasts ? majority : 8));
    }
    // Existing charts keep their saved home, and use each rival's strongest base.
    WarMap old;
    old.regions[2].areas.fill(Side::Enemy);
    old.regions[3].areas.fill(Side::Friendly);
    old.regions[7].areas.fill(Side::Outcasts);
    old.restoreMotherships(6);
    assert(old.mothership(Side::Friendly)==6 && old.mothership(Side::Enemy)==2);
    assert(old.mothership(Side::Outcasts)==7 && old.valid(0));
    old.restoreMotherships();
    assert(old.mothership(Side::Friendly)==3);
    old.setMothership(Side::Enemy,regionCount);
    assert(!old.valid(0));

    WarMap map;
    const int home=map.mothership(Side::Friendly);
    map.regions[home].areas.fill(Side::Friendly);
    const auto before=map;
    assert(!map.attackWarning(Faction::Foundry).target.valid());
    map.resolve(map.operation(home,0),true);
    assert(map.phase==Side::Outcasts && map.lastAction.matches(home,0));
    assert(map.opening().region==home && map.regions[home].held==1 && !map.rounds);
    expectSites(before,map);
    // A legacy save can be between rival turns after the old move action.
    map.lastAction={home,-1};
    assert(map.valid(1) && !map.valid(0));
    auto badMove=map;
    badMove.lastAction={(home+1)%regionCount,-1};
    assert(!badMove.valid(1));
    map.advanceAI(Faction::Foundry);
    map.advanceAI(Faction::Foundry);
    assert(map.rounds==1 && map.phase==Side::Friendly && map.valid(1));
    assert(map.mothership(Side::Friendly)==home && map.lastAction.matches(-1,-1));

    // A fourth-round raid follows an intervening expansion. The forecast
    // must report that attack without committing either faction's move.
    WarMap raid;
    raid.rounds=3;
    raid.regions[4].areas[0]=Side::Friendly;
    const auto original=raid;
    const auto alert=raid.attackWarning(Faction::Foundry);
    assert(alert.actor==Side::Enemy && alert.target.matches(4,0) && alert.round==4);
    assert(raid.phase==Side::Friendly && raid.rounds==3 && !raid.defending());
    expectSites(original,raid);
    raid.resolve(raid.operation(0,0),true);
    raid.advanceAI(Faction::Foundry);
    const auto incoming=raid.advanceAI(Faction::Foundry);
    assert(raid.defending() && incoming.target.matches(alert.target.region,alert.target.area));
    assert(raid.attackWarning(Faction::Foundry).target.matches(4,0));
    // Ceding a site transfers ownership without moving the attacking carrier.
    raid.resolve(raid.operation(4,0),false);
    assert(raid.rounds==4 && raid.valid(4) && raid.regions[4].areas[0]==Side::Enemy);
    assert(raid.mothership(Side::Enemy)==original.mothership(Side::Enemy));
}

static void assaultVictory() {
    for (bool success : {false,true}) {
        WarMap map;
        auto op=map.operation(map.mothership(Side::Enemy),0);
        op.finale=true;
        op.contested=true; // A failed assault never gives the enemy a free site.
        op.difficulty=mothershipThreat;
        assert(map.resolve(op,true).actor==Side::Neutral);
        for (int i=0; i<assaultMinRegions; ++i) map.regions[i].areas.fill(Side::Friendly);
        auto invalid=op;
        invalid.difficulty=maxDifficulty;
        assert(map.resolve(invalid,true).actor==Side::Neutral);
        invalid=op;
        invalid.region=map.mothership(Side::Outcasts);
        assert(map.resolve(invalid,true).actor==Side::Neutral);
        assert(!map.won() && !map.rounds && map.phase==Side::Friendly);
        const auto before=map;
        const auto result=map.resolve(op,success);
        assert(result.victory==success && map.won()==success && map.finaleWon()==success);
        assert(!map.conquered() && map.valid(1));
        expectSites(before,map);
        assert(map.resolve(op,true).actor==Side::Neutral);
        if (success) {
            assert(map.phase==Side::Friendly && map.rounds==1);
            assert(!map.attackWarning(Faction::Foundry).target.valid());
            assert(!map.rivalMove(Faction::Relay).valid() && !map.outcastMove().valid());
            assert(!map.resolve(map.operation(2,4),true).victory);
            assert(map.phase==Side::Friendly && map.rounds==2 && map.won());
            map.regions[2].areas[0]=map.destroyed;
            auto site=map.operation(2,1);
            assert(!site.contested);
            site.contested=true;
            const auto finished=map;
            map.resolve(site,false);
            expectSites(finished,map);
            assert(map.mothership(map.destroyed)==finished.mothership(map.destroyed));
        } else assert(map.phase==Side::Outcasts && !map.rounds);
    }
}

static void turnPreviews(Faction commander) {
    const auto rival = primaryRival(commander), second = secondaryRival(commander);
    auto advance = [rival, second](WarMap& map) {
        const WarMap before = map;
        const WarMap& chart = map;
        const TurnResult previews[] = {chart.previewAI(rival, second), chart.previewAI(rival, second)};
        expectSites(before, map);
        for (int r = 0; r < regionCount; ++r)
            assert(before.regions[r].held == map.regions[r].held);
        assert(before.phase == map.phase && before.rounds == map.rounds);
        assert(before.pending.matches(map.pending.region, map.pending.area));
        assert(before.lastAction.matches(map.lastAction.region, map.lastAction.area));

        const auto turn = map.advanceAI(rival, second);
        for (const auto& preview : previews) {
            assert(!preview.attackPower && !preview.defencePower && !preview.victory);
            assert(preview.actor == turn.actor && preview.round == turn.round);
            assert(preview.target.matches(turn.target.region, turn.target.area));
            assert(preview.previousOwner == turn.previousOwner && preview.previousSite == turn.previousSite);
            if (preview.target.valid()) {
                const auto& region = before.regions[preview.target.region];
                assert(preview.previousOwner == region.owner());
                assert(preview.previousSite == region.areas[preview.target.area]);
            }
        }
        return turn;
    };

    WarMap map;
    map.start(73, second);
    const auto idle = advance(map);
    assert(idle.actor == Side::Neutral && !idle.target.valid());
    assert(map.phase == Side::Friendly && !map.rounds);
    for (int round = 0; round < 12; ++round) {
        const auto start = map.opening();
        map.resolve(map.operation(start.region, start.area, second), true);
        for (Side actor : {Side::Outcasts, Side::Enemy}) {
            const auto target = actor==Side::Enemy ? map.rivalMove(rival,actor,second) :
                                                     map.rivalMove(second,actor,rival);
            const auto turn = advance(map);
            assert(turn.actor == actor && turn.round == round + 1);
            assert(turn.target.matches(target.region, target.area));
            if (map.defending()) map.resolve(map.operation(0, 0, second), true);
        }
    }

    for (Side actor : {Side::Outcasts, Side::Enemy}) {
        const Side victim = actor == Side::Enemy ? Side::Outcasts : Side::Enemy;
        WarMap board;
        board.phase = actor;
        board.lastAction = {0, 0};
        for (auto& region : board.regions) region.areas.fill(victim);
        const auto battle = advance(board);
        assert(battle.previousSite == victim && battle.previousOwner == victim);
        assert(battle.attackPower > 0 && battle.defencePower > 0);

        // A saved defence overrides the usual target, even on a non-raid round.
        board.phase = actor;
        board.lastAction = {0, 0};
        board.regions[2].areas[4] = Side::Friendly;
        board.pending = {2, 4};
        const auto pending = advance(board);
        assert(pending.actor == actor && pending.target.matches(2, 4));
        assert(pending.previousSite == Side::Friendly && board.pending.matches(2, 4));
        assert(board.phase == actor);

        // With no opponent or open site, only resolving the turn may pass play.
        board.pending = {};
        for (auto& region : board.regions) region.areas.fill(actor);
        const auto pass = advance(board);
        assert(pass.actor == actor && !pass.target.valid() && board.phase != actor);
    }
}

static void turnOrder() {
    Profile p;
    Flight f;
    const WarMap start = p.map;
    const Target first = start.opening();
    p.launch(f, first.region, first.area, 73);
    f.extracted = true;
    const auto won = p.settle(f);
    assert(won.actor == Side::Friendly && won.target.matches(first.region, first.area));
    assert(won.previousSite == Side::Neutral && won.previousOwner == Side::Neutral);
    assert(p.map.lastAction.matches(first.region, first.area));
    assert(p.map.phase == Side::Outcasts && !p.map.rounds && p.sorties == 1);
    assert(p.credits == f.operation.credits && p.wins[f.mission] == 1);
    expectSites(start, p.map, first, Side::Friendly);

    const WarMap afterPlayer = p.map;
    assert(!p.launch(f, first.region, first.area, 74)); // Wait for the Outcasts' move.
    // Replaying the report cannot earn the reward again or skip an AI turn.
    const auto duplicate = p.settle(f);
    assert(duplicate.actor == Side::Neutral && p.map.phase == Side::Outcasts);
    assert(p.credits == f.operation.credits && p.sorties == 1);
    expectSites(afterPlayer, p.map);
    const Target raid = p.map.outcastMove();
    assert(raid.region >= 0 && p.map.outcastMove().matches(raid.region, raid.area));
    p.advanceAI();
    assert(p.map.phase == Side::Enemy && !p.map.rounds && !p.map.defending());
    assert(p.map.lastAction.matches(first.region, first.area));
    expectSites(afterPlayer, p.map, raid, Side::Outcasts);

    const WarMap afterOutcasts = p.map;
    assert(!p.launch(f, first.region, first.area, 74)); // The main rival still has a turn.
    const Target move = p.map.rivalMove(p.opponent());
    assert(move.region >= 0 && p.map.rivalMove(p.opponent()).matches(move.region, move.area));
    p.advanceAI();
    assert(p.map.phase == Side::Friendly && p.map.rounds == 1 && !p.map.defending());
    assert(p.map.lastAction.region < 0);
    expectSites(afterOutcasts, p.map, move, Side::Enemy);
    assert(p.sorties == 1 && p.credits == f.operation.credits && p.map.valid(p.sorties));

    const WarMap afterRound = p.map;
    // The previous operation has expired even though it is our turn again.
    assert(p.settle(f).actor == Side::Neutral && p.sorties == 1);
    expectSites(afterRound, p.map);
    p.launch(f, first.region, first.area, 73);
    const int balance = p.credits;
    p.settle(f, true);
    expectSites(afterRound, p.map);
    assert(p.map.phase == Side::Outcasts && p.map.rounds == 1);
    assert(p.sorties == 2 && p.completed() == 1 && p.credits == balance);
}

static void defence(Profile& p, Side attacker, Target target) {
    assert(p.map.defending() && p.map.pending.matches(target.region, target.area));
    assert(p.map.phase == attacker && p.map.regions[target.region].areas[target.area] == Side::Friendly);
    assert(p.map.opening().matches(target.region, target.area));
    const auto before = p.map;
    assert(!before.lastAction.matches(target.region, target.area));
    p.advanceAI(); // An unresolved attack must not be skipped or rerolled.
    assert(p.map.phase == attacker && p.map.pending.matches(target.region, target.area));
    expectSites(before, p.map);

    Flight flight;
    // Request an unrelated launch to verify the pending defence takes priority.
    p.launch(flight, (target.region + 1) % regionCount, (target.area + 1) % areasPerRegion, 73);
    const auto& op = flight.operation;
    assert(target.matches(op.region, op.area) && op.defence && op.defenders > 0);
    assert(op.outcasts == (attacker == Side::Outcasts));
    assert(flight.opponent() == p.factionFor(attacker) && flight.opponent() != p.faction);
    const auto next = attacker == Side::Outcasts ? Side::Enemy : Side::Friendly;
    const int rounds = before.rounds + (attacker == Side::Enemy);
    for (bool abort : {false, true}) {
        Profile lost = p;
        lost.settle(flight, abort);
        expectSites(before, lost.map, target, attacker);
        assert(!lost.map.defending() && lost.map.phase == next && lost.map.rounds == rounds);
        const int income=attacker==Side::Enemy ? lost.holdings().credits() : 0;
        assert(lost.credits == p.credits+income && lost.completed() == p.completed() && lost.sorties == p.sorties + 1);
    }
    const int balance = p.credits;
    flight.extracted = true;
    const auto result = p.settle(flight);
    assert(result.actor == attacker && result.target.matches(target.region, target.area));
    expectSites(before, p.map);
    for (int r = 0; r < regionCount; ++r) assert(before.regions[r].held == p.map.regions[r].held);
    assert(p.map.phase == next && p.map.rounds == rounds && !p.map.defending());
    const int income=attacker==Side::Enemy ? p.holdings().credits() : 0;
    assert(p.credits == balance + op.credits + income && p.map.valid(p.sorties));
}

static void unclaimedSites() {
    Profile p;
    Flight flight;
    const auto first = p.map.opening();
    p.launch(flight, first.region, first.area, 73);
    assert(!flight.operation.contested && !flight.operation.defenders);
    p.settle(flight);
    assert(p.map.regions[first.region].areas[first.area] == Side::Neutral && !p.credits);

    // A challenger can take an unclaimed site even on the player's turn.
    for (Side challenger : {Side::Enemy, Side::Outcasts}) {
        Profile fresh;
        fresh.home = 4;
        auto& region = fresh.map.regions[4];
        region = {};
        region.areas[1] = challenger;
        assert(fresh.launch(flight, 4, 0, 73));
        assert(flight.operation.contested && !flight.operation.defence && flight.operation.defenders > 0);
        assert(flight.operation.outcasts == (challenger == Side::Outcasts));
        for (bool abort : {false, true}) {
            Profile lost = fresh;
            lost.settle(flight, abort);
            expectSites(fresh.map, lost.map, {4, 0}, challenger);
            assert(lost.map.phase == Side::Outcasts && !lost.credits);
        }
        flight.extracted = true;
        fresh.settle(flight);
        assert(region.areas[0] == Side::Friendly && fresh.credits == flight.operation.credits);
        assert(!fresh.operation(4, 1).contested);
    }

    // Even without a local foothold, some sites attract opposition.
    WarMap open;
    open.regions = {};
    bool challenged = false, quiet = false;
    for (int a = 0; a < areasPerRegion; ++a) {
        const auto op = open.operation(4, a);
        if (op.mission == mineContract) assert(op.contested);
        else if (op.contested) challenged = true;
        else quiet = true;
    }
    assert(challenged && quiet);
}

static void fortifications() {
    Profile p;
    // Keep this front independent of the initial draw of home regions.
    p.map.regions = {};
    p.map.regions[0].areas.fill(Side::Friendly);
    std::fill_n(p.map.regions[3].areas.begin(), majority, Side::Outcasts);
    std::fill_n(p.map.regions[9].areas.begin(), 8, Side::Enemy);
    auto& front = p.map.regions[4];
    front.areas.fill(Side::Friendly);
    std::fill_n(front.areas.begin(), majority, Side::Enemy);
    const auto initial = p.operation(4, 0);
    for (int i = 0; i < fortifyCycles; ++i) {
        assert(front.held == i && p.operation(4, 0).defenders == initial.defenders);
        Flight f;
        p.launch(f, 0, 0, 73);
        f.extracted = true;
        p.settle(f);
        assert(front.held == i + 1);
        for (Side side : {Side::Outcasts, Side::Enemy}) {
            assert(p.map.phase == side);
            p.advanceAI();
            if (p.map.defending()) {
                p.launch(f, 0, 0, 73);
                f.extracted = true;
                p.settle(f);
            }
            assert(front.held == i + 1);
        }
    }
    const auto fortified = p.operation(4, 0);
    assert(front.held == fortifyCycles && fortified.defenders == initial.defenders + 1);
    assert(fortified.credits > initial.credits);
    auto result = p.map.resolve(fortified, true);
    assert(result.previousOwner == Side::Enemy);
    assert(front.owner() == Side::Neutral && !front.held);
    assert(p.operation(4, 1).defenders < fortified.defenders);
}

static void consolidation() {
    WarMap map;
    map.startLegacy(); // Set up an established base with two unclaimed sites.
    map.phase = Side::Enemy;
    const int home = map.rivalMove(Faction::Foundry).region;
    assert(home >= 0 && map.regions[home].owner() == Side::Enemy);
    for (int i = 0; i < 2; ++i) {
        const Target move = map.rivalMove(Faction::Foundry);
        assert(move.region == home && map.regions[home].areas[move.area] == Side::Neutral);
        map.advanceAI(Faction::Foundry);
        assert(map.regions[home].areas[move.area] == Side::Enemy);
        map.phase = Side::Enemy;
    }
    assert(map.regions[home].count(Side::Enemy) == areasPerRegion);
    assert(map.rivalMove(Faction::Foundry).region != home);
    map.regions[home].areas[0] = Side::Outcasts;
    assert(map.rivalMove(Faction::Foundry).matches(home, 0));
    map.rounds = 4;
    assert(map.rivalMove(Faction::Foundry).region != home);

    // Give the Foundry two footholds. It should usually consolidate the
    // stronger one, with occasional scouting trips to the other.
    map.regions = {};
    std::fill_n(map.regions[4].areas.begin(), 7, Side::Enemy);
    std::fill_n(map.regions[2].areas.begin(), 2, Side::Enemy);
    int mainFront = 0, scouts = 0;
    for (map.rounds = 0; map.rounds < 20; ++map.rounds) {
        const auto target = map.rivalMove(Faction::Foundry);
        mainFront += target.region == 4;
        scouts += target.region == 2;
    }
    assert(scouts > 0 && mainFront > scouts);

    // Outcasts secure a sixth site, then leave the rest of the region behind.
    map.regions = {};
    map.phase = Side::Outcasts;
    map.rounds = 0;
    map.lastAction = {0, 0};
    std::fill_n(map.regions[2].areas.begin(), majority - 1, Side::Outcasts);
    const auto capture = map.advanceAI(Faction::Foundry);
    assert(capture.target.region == 2 && capture.previousOwner == Side::Neutral);
    assert(map.regions[2].owner() == Side::Outcasts && !map.regions[2].held);
    assert(map.outcastMove().valid() && map.outcastMove().region != 2);
}

static void outcastCommander() {
    Profile p;
    p.faction = Faction::Outcasts;
    p.startMap(42);
    const auto home = p.map.opening();
    assert(p.operation(home.region, home.area).difficulty == 1);
    // Foundry and Relay both take their first two sites at their own carriers.
    for (int round = 0; round < 2; ++round) {
        Flight f;
        assert(p.launch(f, home.region, home.area, 102));
        f.extracted = true;
        p.settle(f);
        for (const auto rival : {Faction::Foundry, Faction::Relay}) {
            const int port=p.map.mothership(p.map.phase);
            const auto turn = p.advanceAI();
            assert(turn.target.valid() && p.factionFor(turn.actor) == rival);
            assert(turn.previousOwner == Side::Neutral && turn.previousSite == Side::Neutral);
            assert(turn.target.region==port && p.map.regions[port].count(turn.actor) == 1 + round);
        }
    }
}

static void fleetBattles() {
    // With all sites occupied by the two rival fleets, both sides should
    // fight for territory without ever demanding a flight from the player.
    for (Side actor : {Side::Enemy, Side::Outcasts}) {
        const Side victim = actor == Side::Enemy ? Side::Outcasts : Side::Enemy;
        bool captured = false, repelled = false;
        for (int foothold : {1, 5}) {
            for (int round = 0; round < 24; ++round) {
                WarMap map;
                map.phase = actor;
                map.rounds = round;
                map.lastAction = {0, 0};
                for (auto& region : map.regions) region.areas.fill(victim);
                std::fill_n(map.regions[2].areas.begin(), foothold, actor);
                const WarMap before = map;
                const auto turn = map.advanceAI(Faction::Foundry);
                assert(turn.actor == actor && !map.defending());
                assert(map.phase == (actor == Side::Outcasts ? Side::Enemy : Side::Friendly));
                if (!turn.target.valid()) continue;
                assert(turn.previousSite == victim && turn.attackPower > 0 && turn.defencePower > 0);
                const Side owner = map.regions[turn.target.region].areas[turn.target.area];
                assert(owner == victim || owner == actor);
                expectSites(before, map, turn.target, owner);
                assert(owner == (turn.attackPower > turn.defencePower ? actor : victim));
                captured |= owner == actor;
                repelled |= owner == victim;
            }
        }
        assert(captured && repelled);
    }
}

static void conquest(Faction faction, unsigned seed) {
    Profile p;
    p.faction = faction;
    p.startMap(seed);
    p.researchTiers[branchOf(Tech::Network)] = tiersPerBranch;
    Flight f;
    bool defendedRival = false, defendedSecond = false;
    // Secure a majority in each region in order. Combat outcomes are scripted,
    // but every launch, payment and intervening AI turn is real.
    while (!p.map.conquered()) {
        assert(p.map.phase == Side::Friendly && p.map.rounds < regionCount * areasPerRegion);
        int r = 0;
        while (p.map.regions[r].owner() == Side::Friendly) ++r;
        const auto& region = p.map.regions[r];
        int a = 0;
        while (region.areas[a] == Side::Friendly) ++a;
        const int round = p.map.rounds;
        assert(p.launch(f, r, a, 73));
        f.extracted = true;
        const auto result = p.settle(f);
        assert(result.previousSite != Side::Friendly && result.previousOwner != Side::Friendly);
        assert(result.victory == p.map.conquered());
        assert(region.areas[a] == Side::Friendly && p.map.valid(p.sorties));
        if (result.victory) break;
        for (Side actor : {Side::Outcasts, Side::Enemy}) {
            assert(p.map.phase == actor && p.map.rounds == round);
            const WarMap before = p.map;
            const Side other = actor==Side::Enemy ? Side::Outcasts : Side::Enemy;
            const Target target = before.rivalMove(p.factionFor(actor),actor,p.factionFor(other));
            const auto turn = p.advanceAI();
            assert(turn.actor == actor && turn.target.matches(target.region, target.area));
            if (target.valid() && before.regions[target.region].areas[target.area] == Side::Friendly) {
                expectSites(before, p.map);
                defence(p, actor, target);
                if (actor == Side::Outcasts) defendedSecond = true;
                else defendedRival = true;
            }
            assert(!p.map.defending() && p.map.valid(p.sorties));
        }
        assert(p.map.rounds == round + 1);
    }
    assert(defendedRival && defendedSecond && p.map.count(Side::Friendly) == regionCount);
    assert(p.map.won() && !p.map.finaleWon());
    assert(p.map.phase == Side::Friendly && !p.map.defending());
    const int balance = p.credits;
    p.launch(f, 0, 0, 73);
    f.extracted = true;
    assert(!p.settle(f).victory);
    assert(p.map.conquered() && p.credits > balance && p.completed() == p.sorties);
}

int main() {
    factionRelations();
    seededHomes();
    mothershipsAndWarnings();
    assaultVictory();
    for (auto faction : {Faction::Relay, Faction::Foundry, Faction::Outcasts}) {
        startingMap(faction);
        turnPreviews(faction);
        for (unsigned seed = 0; seed < 12; ++seed) conquest(faction, seed);
    }
    controlAndRewards();
    turnOrder();
    unclaimedSites();
    fortifications();
    consolidation();
    outcastCommander();
    fleetBattles();
}
