#include "campaignProfile.hpp"
#include <cassert>
#include <filesystem>
#include <random>

using namespace campaign;

namespace {
Profile campaignFor(Faction faction) {
    Profile p;
    p.faction = faction;
    p.startMap(17);
    return p;
}

Profile reload(const Profile& p) {
    assert(p.save("strategy.tmp"));
    Profile copy;
    assert(copy.load("strategy.tmp"));
    return copy;
}

void fixedBasesAndDefence(Faction faction) {
    auto p = campaignFor(faction);
    // A trade post, mine and lab produce once, after both rival turns.
    auto& areas = p.map.regions[0].areas;
    for (int a : {1,3,6,8}) areas[a] = Side::Friendly;
    areas[7] = areas[9] = Side::Enemy;
    p.map.regions[9].areas[9] = Side::Outcasts;
    p.map.regions[9].areas[8] = Side::Enemy; // A nearer target for a second Foundry rival.
    p.sorties = p.map.rounds = 3; // The primary rival raids on round four.
    assert(p.startResearch(Tech::Beacons) && p.researchRemaining == 3);
    const auto start = p.map;
    auto checkBases = [&] {
        for (Side side : {Side::Friendly, Side::Enemy, Side::Outcasts})
            assert(p.map.mothership(side) == start.mothership(side));
        assert(p.home == start.mothership(Side::Friendly));
    };
    Flight sortie;
    assert(p.launch(sortie,0,1,5));
    assert(p.settle(sortie,true).actor == Side::Friendly);
    assert(!p.takeCommand(1) && !p.credits && !p.aether && p.researchRemaining == 3);
    p = reload(p);
    checkBases();
    assert(p.map.lastAction.matches(0,1));
    assert(p.map.phase == Side::Outcasts && p.map.rounds == 3 && !p.legacyMoves);
    assert(p.advanceAI().actor == Side::Outcasts && p.map.phase == Side::Enemy);
    assert(p.advanceAI().actor == Side::Enemy && p.map.defending());
    const Target target = p.map.pending;
    assert(target.matches(0,8));
    p = reload(p);
    assert(p.map.defending() && p.map.pending.matches(target.region,target.area));
    assert(p.project == Tech::Beacons && p.researchRemaining == 3);
    assert(p.advanceAI().target.matches(target.region,target.area)); // No duplicate arrival.
    assert(!p.credits && !p.aether && p.map.rounds == 3);

    auto station = p;
    station.map.regions[1].areas[3]=Side::Friendly;
    assert(station.squadronChance()==p.squadronChance());
    station.map.regions[0].areas[0]=Side::Friendly;
    assert(station.squadronChance()==p.squadronChance()+5);
    auto noCrew = p;
    assert(noCrew.assign(1,vacant) && !noCrew.squadronChance());
    assert(noCrew.respond(true).actor == Side::Neutral && noCrew.map.defending());
    assert(noCrew.researchRemaining == 3 && noCrew.map.rounds == 3);

    auto defend = p;
    Flight flight;
    assert(defend.launch(flight,-1,-1,12) && flight.operation.defence);
    assert(flight.operation.retrieval && flight.operation.region == 0 && flight.operation.area == 8);
    flight.extracted = true;
    assert(defend.settle(flight).actor == Side::Enemy && defend.map.rounds == 4);
    assert(defend.map.regions[0].areas[8] == Side::Friendly && defend.cargoWins == 1);
    assert(defend.credits == flight.operation.credits+25 && defend.aether == 35);
    assert(defend.researchRemaining == 1 && reload(defend).cargoWins == 1);

    const auto conceded = p.respond(false);
    assert(conceded.actor == Side::Enemy && conceded.previousSite == Side::Friendly);
    assert(p.map.regions[0].areas[8] == Side::Enemy);
    checkBases();
    assert(p.map.phase == Side::Friendly && !p.map.defending() && p.map.rounds == 4);
    assert(p.sorties == 4 && p.escorts().size() == 1 && p.missingPilot() == vacant);
    p = reload(p);
    assert(p.respond(false).actor == Side::Neutral && p.advanceAI().actor == Side::Neutral);
    assert(p.credits == 25 && p.aether == 35 && p.researchRemaining == 1);
    // A repeat contract advances research without shifting the survey origin.
    assert(p.launch(sortie,0,1,6));
    assert(p.settle(sortie,true).actor == Side::Friendly);
    p.advanceAI();
    p.advanceAI();
    assert(p.map.rounds == 5 && p.credits == 50 && p.aether == 70);
    assert(p.completedProject == Tech::Beacons && p.researched(Tech::Beacons));
    assert(p.project == Tech::Count && !p.researchRemaining);
    checkBases();
}

void consecutiveDefences(Faction faction) {
    auto p = campaignFor(faction);
    // Both rivals have a foothold near a different friendly trading station.
    const int round = faction == Faction::Outcasts ? 4 : 12;
    p.sorties = round;
    p.map.rounds = round-1;
    p.map.lastAction = {2,0};
    p.map.phase = Side::Outcasts;
    for (int a : {0,2,4}) p.map.regions[0].areas[a] = Side::Outcasts;
    p.map.regions[1].areas[1] = Side::Enemy;
    p.map.regions[0].areas[1] = p.map.regions[1].areas[0] = Side::Friendly;
    assert(p.startResearch(Tech::Beacons));

    int pay = 0;
    for (Side actor : {Side::Outcasts, Side::Enemy}) {
        const auto raid = p.advanceAI();
        const int region = actor == Side::Outcasts ? 0 : 1;
        assert(raid.actor == actor && raid.round == round && raid.target.matches(region,1-region));
        p = reload(p);
        assert(p.map.defending() && p.map.pending.matches(region,1-region));
        assert(p.credits == pay && p.researchRemaining == 3);
        Flight flight;
        assert(p.launch(flight,-1,-1,12) && flight.operation.defence);
        assert(flight.opponent() == p.factionFor(actor));
        flight.extracted = true;
        pay += flight.operation.credits;
        assert(p.settle(flight).actor == actor);
    }
    assert(p.map.phase == Side::Friendly && p.map.rounds == round && !p.map.defending());
    assert(p.sorties == round+2 && p.credits == pay+50 && p.researchRemaining == 2);
}

void dispatch(Faction faction) {
    bool win = false, loss = false;
    // Exercise both outcomes without assuming a platform's exact RNG sequence.
    for (int round=0; round<100 && !(win && loss); ++round) {
        auto p = campaignFor(faction);
        p.map.rounds = round;
        p.sorties = round+1;
        p.map.lastAction = {1,0};
        p.map.phase = Side::Outcasts;
        p.map.pending = {0,0};
        p.map.regions[0].areas[0] = Side::Friendly;
        assert(p.startResearch(Tech::Beacons));
        const int baseChance = p.squadronChance();
        p.inventory[Module::Laser] = 2;
        assert(p.fitModule(1,Module::Laser) && p.squadronChance() == baseChance+2);
        auto copy = reload(p);
        const int odds = p.squadronChance();
        assert(odds > 0 && odds < 100 && copy.squadronChance() == odds);
        assert(p.respond(true).actor == Side::Outcasts && copy.respond(true).actor == Side::Outcasts);
        assert(p.map.phase == Side::Enemy && !p.map.defending() && p.map.rounds == round);
        assert(p.sorties == round+1 && !p.completed() && !p.credits && p.researchRemaining == 3);
        const auto owner = p.map.regions[0].areas[0];
        assert(copy.map.regions[0].areas[0] == owner && copy.missingPilot() == p.missingPilot());
        assert(p.inventory[Module::Laser] == 1);
        assert(p.berths[1].loadout.has(Module::Laser) == (owner == Side::Friendly));
        if (owner == Side::Friendly) {
            win = true;
            assert(p.escorts().size() == 1 && p.missingPilot() == vacant);
        } else {
            loss = true;
            assert(owner == Side::Outcasts && p.berths[1].craft == vacant && p.missingPilot() == 0);
            assert(p.leadBerth() == 0 && reload(p).missingPilot() == 0);
        }
    }
    assert(win && loss);
}

void transfer(Faction faction) {
    auto p = campaignFor(faction);
    constexpr int slot = 4;
    p.credits = p.aether = 2000;
    p.scrap = 600;
    p.stone = 20;
    assert(p.upgrade(0,System::Hull) && p.upgrade(1,System::Bombs));
    assert(saveSlot(slot,p));
    assert(!p.takeCommand(-1) && !p.takeCommand(0) && !p.takeCommand(2));
    assert(p.takeCommand(1) && saveSlot(slot,p));
    Profile restored;
    assert(loadSlot(slot,restored) == SlotState::Occupied && restored.leadBerth() == 1);
    assert(restored.leadUpgrades().bombs == 1 && restored.berths[0].upgrades.hull == 1);
    assert(restored.berths[0].role == Role::Wing && restored.pilotBerth(0) == 0);
    assert(restored.buyShip(2,2) && restored.setRole(2,Role::Miner));
    assert(restored.takeCommand(2) && saveSlot(slot,restored));
    assert(loadSlot(slot,p) == SlotState::Occupied && p.leadBerth() == 2);
    assert(p.berths[1].pilot == vacant && p.berths[1].role == Role::Miner);
    Flight flight;
    assert(p.launch(flight,p.home,0,11) && flight.leadCraft().id == craftFor(faction,2).id);
    assert(flight.wings.size() == 1 && flight.wings[0].berth == 0);
    std::filesystem::remove("campaign_5.txt");
}

void secure(Profile& p, int first, int end) {
    // Leave all faction objective sites untouched for the threshold checks.
    for (int r=first; r<end; ++r) {
        auto& region = p.map.regions[r];
        for (int a=0; a<areasPerRegion && region.owner()!=Side::Friendly; ++a) {
            const auto facility = facilityAt(r,a);
            if (facility!=Facility::Rescue && facility!=Facility::Mine) region.areas[a]=Side::Friendly;
        }
        assert(region.owner() == Side::Friendly);
    }
}

void victory(Faction faction) {
    auto p = campaignFor(faction);
    Flight flight;
    assert(!p.launchFinale(flight,9) && !p.factionProgress());
    assert(p.finalOperation().difficulty == 10);
    flight.operation = p.finalOperation();
    flight.extracted = true;
    assert(p.settle(flight).actor == Side::Neutral && !p.map.won() && !p.sorties);
    secure(p,0,4);
    assert(!p.assaultReady());
    auto conquest = p;
    secure(conquest,4,5);
    assert(!conquest.assaultReady() && !conquest.factionProgress());
    secure(conquest,5,6);
    assert(conquest.assaultReady() && conquest.launchFinale(flight,9));
    assert(flight.operation.difficulty == 10 && flight.operation.finale);
    // Four regions plus the faction's own objective is the alternative route.
    p.sorties = p.map.rounds = 30;
    const int goal = faction == Faction::Relay ? 5 : faction == Faction::Foundry ? 10 : 75;
    assert(p.factionGoal() == goal);
    if (faction == Faction::Outcasts) {
        p.recoveredWrecks = goal-1;
        assert(!p.assaultReady());
        ++p.recoveredWrecks;
    } else {
        const auto type = faction == Faction::Relay ? Facility::Rescue : Facility::Mine;
        for (int r=0; r<regionCount; ++r) for (int a=0; a<areasPerRegion; ++a) {
            if (facilityAt(r,a)!=type || p.factionProgress()>=goal) continue;
            assert(!p.assaultReady());
            p.map.regions[r].areas[a] = Side::Friendly;
        }
    }
    assert(p.factionProgress() == goal && p.assaultReady());
    p.map.regions[9].areas.fill(Side::Outcasts);
    p.map.setMothership(Side::Outcasts,9);
    // Taking sites around the fixed base weakens the guards, even if the
    // player has already unlocked Last Stand. The assault remains Threat 10.
    auto siege = p;
    for (int i=0; i<=4; ++i) {
        const auto assault=siege.finalOperation();
        assert(assault.region == 9 && assault.difficulty == 10);
        assert(assault.defenders == (i==0 ? 4 : i<4 ? 3 : 2));
        siege.map.regions[9].areas[i]=Side::Friendly;
    }
    p = reload(p);
    assert(p.assaultReady() && p.leadingRival() == Side::Outcasts);
    assert(p.launchFinale(flight,9) && flight.operation.finale && flight.operation.region == 9);
    assert(flight.operation.difficulty == 10 && contractFor(flight.operation).difficulty == 10);
    assert(flight.opponent() == p.secondOpponent() && !hasRelic(flight.operation,p.map.rounds));
    auto aborted = p;
    assert(!aborted.settle(flight,true).victory && !aborted.map.won());
    assert(!aborted.launchFinale(flight,10) && aborted.map.phase == Side::Outcasts);
    flight.extracted = true;
    assert(p.settle(flight).victory && p.map.finaleWon() && p.map.won() && !p.map.conquered());
    assert(p.map.regions[9].areas[0] == Side::Outcasts && p.map.rounds == 31);
    assert(p.credits == lastStand.credits + p.holdings().credits());
    p = reload(p);
    assert(p.map.destroyed==Side::Outcasts);
    assert(p.map.finaleWon() && p.map.won() && !p.assaultReady() && !p.launchFinale(flight,11));
    assert(p.settle(flight).actor == Side::Neutral && p.map.rounds == 31);
    assert(p.launch(flight,p.home,0,12) && !flight.operation.finale);
}
}

int main() {
    // Isolate real slot saves even if the binary is launched in the project directory.
    namespace fs = std::filesystem;
    const auto original = fs::current_path();
    const auto tmp = fs::temp_directory_path()/("rift-strategy-"+std::to_string(std::random_device{}()));
    if (!fs::create_directory(tmp)) return 1;
    fs::current_path(tmp);
    for (int i=0; i<playableFactionCount; ++i) {
        const auto faction = Faction(i);
        fixedBasesAndDefence(faction);
        consecutiveDefences(faction);
        dispatch(faction);
        transfer(faction);
        victory(faction);
    }
    fs::current_path(original);
    fs::remove_all(tmp);
}
