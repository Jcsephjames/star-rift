#include "campaignProfile.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace campaign;

static Profile newCampaign(Faction faction, unsigned seed = 0) {
    Profile p;
    p.faction = faction;
    p.startMap(seed);
    return p;
}

static Tech doctrine(Faction faction, int tier) {
    return techAt(faction,sharedBranches,tier);
}

static void purchases(Faction faction) {
    constexpr int costs[][3] = {{500,1750,3500}, {3,9,17}};
    for (bool stone : {false, true}) {
        auto p = newCampaign(faction);
        p.aether = p.stone = 10000;
        for (auto tech : {Tech(-1), Tech::Count, Tech::Drive, Tech::Salvage, Tech::Drills}) {
            assert(!p.researched(tech) && !p.canResearch(tech) && !p.research(tech, stone));
            assert(p.aether == 10000 && p.stone == 10000);
        }
        for (int i = 0; i < techsPerCampaign; ++i) {
            const int row=i/tiersPerBranch, tier=i%tiersPerBranch;
            const Tech tech=techAt(faction,row,tier);
            assert(branchOf(tech)==row && tierOf(tech)==tier);
            const int cost = costs[stone][tier] * (row>=sharedBranches ? 2 : 1);
            assert(researchCost(tech,stone) == cost && p.canResearch(tech) && !p.researched(tech));
            int& chosen = stone ? p.stone : p.aether;
            const int& other = stone ? p.aether : p.stone;
            chosen = cost - 1;
            assert(!p.research(tech,stone) && p.canResearch(tech));
            assert(chosen == cost - 1 && other == 10000);
            chosen = cost;
            assert(p.research(tech,stone) && !chosen && other == 10000);
            assert(p.researched(tech) && !p.canResearch(tech));
            assert(p.researchPromptPending() && p.completedProject==tech);
            assert(p.allResearched()==(i==techsPerCampaign-1));
            assert(!p.research(tech,!stone) && other == 10000 && !p.credits);
        }
        p.dismissResearchPrompt();
        p.awardRelic({});
        assert(p.allResearched() && !p.researchPromptPending());
        assert(p.knowsBlueprint("reinforced_plating") && p.knowsBlueprint("salvage_processor"));
        assert(p.knowsBlueprint("cargo_compression") && p.hasAbility(ResearchAbility::ExtraBerth));
        assert(p.hasAbility(ResearchAbility::FreeRetrieval)==(faction==Faction::Relay));
        assert(p.hasAbility(ResearchAbility::RebuildEscort)==(faction==Faction::Outcasts));
        assert(p.recruitPrice(1)==(faction==Faction::Relay ? 37 : 75)); // Two half-price discounts stack.
        assert(!p.hasAbility(ResearchAbility::None) && !p.bonus(ResearchBonus::None));
    }
}

static void projects(Faction faction) {
    auto p = newCampaign(faction);
    assert(!validTech(Tech::Count) && !researchDuration(Tech::Count));
    assert(!p.researchRounds(Tech::Count) && !p.researchRounds(doctrine(p.opponent(),0)));
    assert(!p.startResearch(Tech::Count) && !p.startResearch(doctrine(faction,1)));
    assert(!p.startResearch(Tech::Drive) && !p.startResearch(Tech(-1)));
    assert(!p.researchBonus() && p.project == Tech::Count && !p.researchRemaining);
    assert(p.researchPromptPending() && p.completedProject==Tech::Count);
    assert(p.startResearch(Tech::Beacons));
    assert(!p.researchPromptPending() && p.researchRounds(p.project)==3);
    assert(p.project == Tech::Beacons && p.researchRemaining == 3);
    assert(!p.startResearch(Tech::Beacons) && !p.startResearch(Tech::Refinery));
    p.advanceResearch();
    assert(p.researchRemaining == 2 && !p.researched(Tech::Beacons));
    assert(rushCost(Tech::Beacons,false,p.project,p.researchRemaining) == 334);
    assert(rushCost(Tech::Beacons,true,p.project,p.researchRemaining) == 2);
    assert(rushCost(Tech::Triage,false,p.project,p.researchRemaining) == 500);
    p.aether = 333;
    p.stone = 3;
    assert(!p.research(Tech::Beacons,false) && p.aether == 333);
    assert(p.research(Tech::Triage,true) && !p.stone);
    assert(p.project == Tech::Beacons && p.researchRemaining == 2);
    assert(!p.researchPromptPending() && p.completedProject==Tech::Count);
    ++p.aether;
    assert(p.research(Tech::Beacons,false) && !p.aether);
    assert(p.project == Tech::Count && !p.researchRemaining && p.chartSize() == 5);
    assert(p.researchPromptPending() && p.completedProject==Tech::Beacons);
    assert(!p.startResearch(Tech::Beacons) && p.startResearch(Tech::Drive));
    assert(!p.researchPromptPending() && p.completedProject==Tech::Count);
    for (int left = 5; left > 0; --left) {
        assert(p.researchRemaining == left && !p.researched(Tech::Drive));
        p.advanceResearch();
    }
    assert(p.project == Tech::Count && !p.researchRemaining && p.chartSize() == 7);
    p.advanceResearch();
    assert(p.chartSize() == 7 && !p.researchRemaining);
    assert(p.researchPromptPending() && p.completedProject==Tech::Drive);
    assert(p.startResearch(Tech::Network) && p.researchRemaining == 8);
    p.stone = 3;
    assert(p.research(Tech::Refinery,true) && p.researchBonus() == 1);
    p.advanceResearch();
    assert(p.researchRemaining == 6);
    p.awardRelic({});
    assert(p.project == Tech::Count && !p.researchRemaining && p.chartSize() == regionCount);
    const int durations[] = {10,15,20};
    for (Tech tech : {doctrine(faction,0), doctrine(faction,1), doctrine(faction,2)}) {
        assert(p.startResearch(tech) && p.researchRemaining == durations[tierOf(tech)]);
        assert(*techName(tech,faction) && !*techName(tech,p.opponent()));
        assert(std::string(techName(tech,faction)) != techName(doctrine(p.opponent(),tierOf(tech)),p.opponent()));
        p.advanceResearch();
        assert(p.researchRemaining == durations[tierOf(tech)] - 2);
        p.awardRelic({});
        assert(p.researched(tech) && !p.researchRemaining && p.project == Tech::Count);
    }
}

static void roundProgress(Faction faction) {
    auto p = newCampaign(faction);
    assert(p.startResearch(doctrine(faction,0)));
    Flight flight;
    const auto target = p.map.opening();
    assert(p.launch(flight,target.region,target.area,13));
    flight.extracted = true;
    p.settle(flight);
    assert(p.researchRemaining == 10 && p.map.phase == Side::Outcasts);
    p.advanceAI();
    assert(p.researchRemaining == 10 && p.map.phase == Side::Enemy);
    p.advanceAI();
    assert(p.researchRemaining == 9 && p.map.rounds == 1);
    assert(p.launch(flight,target.region,target.area,14));
    flight.relic = true;
    auto lost = p;
    lost.settle(flight);
    assert(lost.project == doctrine(faction,0) && lost.researchRemaining == 9);
    flight.extracted = true;
    p.settle(flight);
    assert(p.researched(doctrine(faction,0)) && !p.researchRemaining && p.project == Tech::Count);
    assert(p.researchPromptPending() && p.completedProject==doctrine(faction,0));
    const char* path="campaign-relic-test.tmp";
    Profile resumed;
    assert(!std::filesystem::exists(path) && p.save(path) && resumed.load(path));
    assert(resumed.map.phase==Side::Outcasts && resumed.researchPromptPending());
    for (Side rival : {Side::Outcasts,Side::Enemy}) {
        assert(resumed.map.phase==rival);
        resumed.advanceAI();
        if (resumed.map.defending()) resumed.respond(false);
    }
    assert(resumed.map.phase==Side::Friendly && resumed.researchPromptPending());
    assert(resumed.completedProject==doctrine(faction,0));
    resumed.dismissResearchPrompt();
    assert(resumed.save(path) && p.load(path) && !p.researchPromptPending());
    std::filesystem::remove(path);
}

static void laboratories(Faction faction) {
    auto p = newCampaign(faction);
    p.stone = 3;
    assert(p.research(Tech::Refinery,true) && p.startResearch(doctrine(faction,0)));
    assert(p.researchBonus() == 1);
    for (int r = 0; r < regionCount; ++r)
        for (int a = 0; a < areasPerRegion; ++a)
            if (facilityAt(r,a) == Facility::Lab) p.map.regions[r].areas[a] = Side::Friendly;
    assert(p.researchBonus() == 2); // One facility bonus plus the mothership lab.
    assert(p.researchRounds(p.project)==4 && p.researchRounds(Tech::Sifting)==2);
    p.advanceResearch();
    assert(p.researchRemaining == 7);
    assert(p.researchRounds(p.project)==3);
    p.advanceResearch();
    p.advanceResearch();
    assert(p.researchRemaining == 1);
    p.advanceResearch(); // Extra points cannot spill into the next tier.
    assert(p.project == Tech::Count && !p.researchRemaining && p.canResearch(doctrine(faction,1)));
}

static void specialties(Faction faction) {
    auto p = newCampaign(faction);
    p.stone = 58;
    for (Tech tech : {doctrine(faction,0),doctrine(faction,1),doctrine(faction,2)})
        assert(p.research(tech,true));
    assert(!p.stone && !p.researched(Tech::Beacons));
    const auto target = p.map.opening();
    Flight f;
    if (faction == Faction::Relay) {
        assert(!p.retrievalPrice() && p.recruitPrice(1) == 75);
        assert(p.launch(f,target.region,target.area,2) && f.mission == 0 && !f.operation.retrieval);
        f.extracted = true;
        p.settle(f);
        assert(p.credits == f.operation.credits + 100);
    } else if (faction == Faction::Foundry) {
        assert(p.shipCost(2) == 300 && p.retrievalPrice() == 100);
        const int mine = (target.area+mineContract)%contractCount;
        assert(p.launch(f,target.region,mine,2) && f.mineMission());
        f.extracted = true;
        p.settle(f);
        assert(p.aether == f.aether + 100);
    } else {
        p.map.regions[target.region].areas[target.area] = Side::Enemy;
        p.inventory[Module::Shield] = 2;
        assert(p.fitModule(1,Module::Shield));
        assert(p.launch(f,target.region,target.area,2) && f.wings.size() == 1);
        f.extracted = true;
        f.salvaged = 3;
        assert(f.salvageCredits() == 3*(wreckCredits+50));
        f.wings[0].ship.hp = 0;
        p.settle(f);
        assert(p.stone == 1 && p.credits == f.operation.credits + 3*(wreckCredits+50) + 250);
        assert(p.berths[1].craft == f.wings[0].craft && p.berths[1].pilot == vacant);
        assert(p.berths[1].loadout.empty() && p.inventory[Module::Shield] == 1);
    }

    // Defence bonuses affect both the personal mission and the dispatch odds.
    auto defence = newCampaign(faction);
    defence.map.regions[target.region].areas[target.area] = Side::Friendly;
    defence.map.phase = Side::Enemy;
    defence.map.pending = target;
    const int initial = defence.operation(target.region,target.area).defenders;
    const int chance = defence.squadronChance();
    defence.researchTiers[branchOf(doctrine(faction,0))] = 2;
    const int bonus = faction == Faction::Outcasts ? 0 : faction == Faction::Foundry ? 2 : 1;
    assert(defence.operation(target.region,target.area).defenders == initial - bonus);
    assert(defence.squadronChance() == chance + 10*bonus);
    defence.stone = 3;
    assert(defence.research(Tech::Beacons,true));
    assert(defence.operation(target.region,target.area).defenders == initial - bonus - 1);
}

static void specialisations(Faction faction) {
    auto p=newCampaign(faction);
    p.stone=500;
    const Tech first=techAt(faction,sharedBranches+1,0);
    const Tech signature=techAt(faction,sharedBranches+1,1);
    const Tech last=techAt(faction,sharedBranches+1,2);
    constexpr const char* designs[]={"arc_cannon","directional_shield","repair_drones"};
    const auto id=designs[int(faction)];
    assert(!p.knowsBlueprint(id) && !p.knowsBlueprint("") && !p.knowsBlueprint("unknown"));
    assert(!p.startResearch(first) && !p.research(first,true) && p.stone==500);
    assert(p.research(Tech::Engineering,true) && p.knowsBlueprint("reinforced_plating"));
    assert(p.research(first,true));
    assert(!p.startResearch(signature) && !p.research(signature,true));
    if (faction==Faction::Outcasts) assert(p.research(Tech::Triage,true));
    else {
        assert(p.research(Tech::Refinery,true));
        if (faction==Faction::Foundry) assert(p.research(Tech::Sifting,true));
    }
    assert(p.startResearch(signature));
    p.advanceResearch();
    assert(!p.knowsBlueprint(id));
    const char* path="campaign-design-test.tmp";
    assert(!std::filesystem::exists(path) && p.save(path));
    Profile loaded;
    assert(loaded.load(path) && loaded.project==signature && loaded.researchRemaining==p.researchRemaining);
    loaded.awardRelic({});
    assert(loaded.knowsBlueprint(id) && loaded.researched(signature));
    assert(!loaded.canResearch(last));
    assert(loaded.research(doctrine(faction,0),true) && loaded.research(doctrine(faction,1),true));
    assert(loaded.startResearch(last));
    for (int i=0; i<researchDuration(last); ++i) loaded.advanceResearch();
    assert(loaded.knowsBlueprint(techDef(last).reward.blueprintId));
    assert(loaded.save(path) && p.load(path) && p.knowsBlueprint(id));
    assert(p.project==Tech::Count && !p.researchRemaining);
    // A locked project must not be accepted through a crafted save.
    auto invalidProject=p;
    invalidProject.researchTiers[sharedBranches+1]=1;
    invalidProject.researchTiers[branchOf(techDef(signature).prerequisites[1])]=0;
    invalidProject.project=signature;
    invalidProject.researchRemaining=1;
    assert(!invalidProject.save(path));
    for (const auto& bay:p.berths) assert(bay.loadout.empty());
    for (int i=1; i<int(Module::Count); ++i) assert(!p.inventory[Module(i)]);
    for (int i=0; i<playableFactionCount; ++i) {
        if (i==int(faction)) continue;
        assert(!p.knowsBlueprint(designs[i]));
        for (int row=sharedBranches; row<researchBranches; ++row) for (int tier=0; tier<tiersPerBranch; ++tier) {
            const auto rival=techAt(Faction(i),row,tier);
            assert(!p.researched(rival) && !p.canResearch(rival));
            assert(!p.startResearch(rival) && !p.research(rival,true));
        }
        auto invalid=p;
        invalid.project=doctrine(Faction(i),2);
        invalid.researchRemaining=1;
        assert(!invalid.save(path));
    }
    assert(loaded.load(path) && loaded.researchTiers==p.researchTiers);
    std::filesystem::remove(path);
}

static void engineeringRewards(Faction faction) {
    auto p=newCampaign(faction);
    p.stone=100;
    assert(p.research(Tech::Engineering,true) && p.research(Tech::Mining,true));
    assert(p.research(doctrine(faction,0),true));
    auto before=p;
    assert(p.research(techAt(faction,sharedBranches+1,0),true));
    if (faction==Faction::Relay) {
        auto chance=[](Profile state) {
            state.map.pending=state.map.opening();
            state.map.phase=Side::Enemy;
            state.map.regions[state.home].areas[state.map.pending.area]=Side::Friendly;
            return state.squadronChance();
        };
        assert(chance(p)==chance(before)+5);
    }
    Flight flight;
    const int area=(p.map.opening().area+mineContract)%contractCount;
    assert(p.launch(flight,p.home,area,3) && flight.mineMission());
    flight.aether=mine::reward;
    flight.scrap=2*wreckScrap;
    flight.salvaged=2;
    const auto stone=p.stone;
    Profile failed=p;
    failed.settle(flight);
    assert(!failed.aether && !failed.scrap && failed.stone==stone);
    flight.extracted=true;
    p.settle(flight);
    assert(p.aether==mine::reward+50+(faction==Faction::Foundry ? 100 : 0));
    assert(p.stone==stone+(faction==Faction::Foundry ? 1 : 0));
    assert(p.scrap==2*wreckScrap+(faction==Faction::Outcasts ? 40 : 0));
}

static void navigation(Faction faction) {
    for (unsigned seed = 0; seed < 60; ++seed) {
        auto p = newCampaign(faction,seed);
        assert(p.home == p.map.opening().region && !p.charted(-1) && !p.charted(regionCount));
        p.stone = 29;
        const auto home = regionCentres[p.home];
        Flight f;
        constexpr int sizes[] = {3, 5, 7, 10};
        for (int tier = 0; tier <= 3; ++tier) {
            int found = 0, furthest = 0, nearestLocked = 1000000;
            for (int i = 0; i < regionCount; ++i) {
                assert(p.charted(i) == (p.chartTier(i) <= tier));
                assert(p.launch(f, i, 0, 42) == p.charted(i));
                const int x = regionCentres[i].x-home.x, y = regionCentres[i].y-home.y;
                if (p.charted(i)) {
                    ++found;
                    furthest = std::max(furthest,x*x + y*y);
                } else nearestLocked = std::min(nearestLocked,x*x + y*y);
            }
            assert(found == sizes[tier] && p.chartSize() == sizes[tier] && furthest <= nearestLocked);
            if (tier < 3) assert(p.research(Tech(tier), true));
        }
    }
    auto p = newCampaign(faction);
    int far = 0;
    while (p.charted(far)) ++far;
    Flight f;
    assert(p.launch(f, p.home, 1, 42));
    f.aether = 123;
    f.player.hp = 12;
    for (const auto target : {Target{far,0}, Target{-1,0}, Target{regionCount,0},
                              Target{p.home,-1}, Target{p.home,areasPerRegion}}) {
        assert(!p.launch(f, target.region, target.area, 43));
        assert(f.operation.region == p.home && f.operation.area == 1);
        assert(f.aether == 123 && f.player.hp == 12);
    }
    p.map.regions[far].areas[0] = Side::Friendly;
    assert(p.charted(far) && p.chartTier(far) > 0); // Owned ground remains accessible.
    assert(p.launch(f, far, 0, 42) && f.operation.region == far);
    p.map.phase = Side::Enemy;
    p.map.pending = {far,0};
    p.map.rounds = 17;
    assert(p.launch(f, p.home, 0, 42));
    assert(f.operation.defence && f.operation.region == far && f.operation.round == 17);
    assert(p.launch(f, -1, -1, 42));
    assert(f.operation.defence && p.map.pending.matches(f.operation.region,f.operation.area));
}

static void personnel(Faction faction) {
    auto p = newCampaign(faction);
    assert(p.berthLimit() == (faction==Faction::Outcasts ? 4 : 3));
    assert(p.retrievalPrice() == 100 && p.recruitPrice(1) == 150 && !p.pilotLevel(0));
    p.stone = 29;
    assert(p.research(Tech::Triage,true));
    p.pilots[0].recovering = true;
    p.credits = 49;
    assert(!p.retrieve(0) && p.credits == 49 && p.retrievalPrice() == 50);
    ++p.credits;
    assert(p.retrieve(0) && !p.credits && p.research(Tech::Drills,true));
    assert(p.berthLimit() == 4);
    Flight f;
    assert(p.launch(f, p.home, 0, 42));
    assert(f.wings[0].training == 1 && p.pilotLevel(0) == 1 && !p.pilots[0].wins);
    p.pilots[0].wins = 6;
    assert(p.pilotLevel(0) == 3);
    assert(p.research(Tech::Academy,true) && p.recruitPrice(1) == 75 && p.recruitPrice(2) == 150);
    p.credits = 74;
    assert(!p.recruit(1) && p.credits == 74);
    ++p.credits;
    assert(p.recruit(1) && !p.credits && p.pilotLevel(1) == 2);
}

static void payout(Faction faction) {
    for (auto owner : {Side::Neutral, Side::Friendly, Side::Enemy, Side::Outcasts}) {
        auto p = newCampaign(faction);
        p.aether = 5750;
        for (auto tech : {Tech::Refinery, Tech::Sifting, Tech::Salvage}) assert(p.research(tech,false));
        p.map.regions[p.home].areas[0] = owner;
        Flight f;
        assert(p.launch(f, p.home, 0, 42));
        f.aether = 403;
        f.stone = owner == Side::Friendly ? 0 : 2;
        f.extracted = true;
        p.settle(f);
        assert(p.credits == f.operation.credits + (owner == Side::Friendly ? 0 : 150));
        assert(p.aether == 503 && p.stone == (f.stone ? 3 : 0));
    }
}

static void relics(Faction faction) {
    auto p = newCampaign(faction);
    Flight f;
    for (int acquired = 0; acquired <= techsPerCampaign; ++acquired) {
        // Resolve each discovery from an identical fresh map so that site
        // income and changing rival turns cannot mask a duplicate reward.
        const auto tiers = p.researchTiers;
        p = newCampaign(faction);
        p.researchTiers = tiers;
        assert(p.launch(f, p.home, p.map.opening().area, 42));
        f.relic = true;
        f.aether = 100;
        f.stone = 1;
        const auto before = p;
        for (bool abort : {false, true}) {
            Profile lost = before;
            f.extracted = abort; // An explicit abort also discards a marked extraction.
            lost.settle(f,abort);
            assert(lost.researchTiers == before.researchTiers && lost.credits == before.credits);
            assert(lost.aether == before.aether && lost.stone == before.stone);
        }
        f.extracted = true;
        p.settle(f);
        int newTech = 0;
        for (int i = 0; i < techCount; ++i) {
            if (before.researched(Tech(i))) assert(p.researched(Tech(i)));
            else if (p.researched(Tech(i))) {
                assert(before.canResearch(Tech(i)));
                ++newTech;
            }
        }
        assert(newTech == (acquired < techsPerCampaign));
        assert(p.researchPromptPending()==bool(newTech));
        if (newTech) assert(p.researched(p.completedProject) && !before.researched(p.completedProject));
        const int cargo = before.researched(Tech::Refinery) ? 125 : 100;
        assert(p.aether == before.aether + cargo + (acquired == techsPerCampaign ? 500 : 0));
        Profile replay = before;
        replay.settle(f);
        assert(replay.researchTiers == p.researchTiers && replay.aether == p.aether);
    }
}

static void persistence(Faction faction) {
    const char* path = "campaign-research-test.tmp";
    assert(!std::filesystem::exists(path));
    auto p = newCampaign(faction,191);
    Profile restored;
    assert(p.save(path) && restored.load(path) && restored.researchPromptPending());
    // A saved opening flight from before the introduction can still offer research.
    const Target opening=p.map.opening(p.home);
    Flight first;
    assert(p.launch(first,opening.region,opening.area,19));
    p.settle(first,true);
    assert(!p.researchPromptPending());
    p.advanceAI();
    assert(!p.researchPromptPending());
    p.advanceAI();
    assert(p.map.rounds==1 && p.researchPromptPending());
    assert(p.save(path) && restored.load(path) && restored.researchPromptPending());
    restored.dismissResearchPrompt();
    assert(restored.save(path) && p.load(path) && !p.researchPromptPending());
    Profile invalid=p;
    invalid.completedProject=Tech::Beacons;
    assert(!invalid.save(path)); // Only completed research can be announced.
    p.researchTiers = {1,3,2,1,1,1};
    assert(p.startResearch(doctrine(faction,1)));
    p.advanceResearch();
    assert(p.save(path) && restored.load(path));
    assert(restored.faction == faction);
    assert(restored.home == p.home && restored.researchTiers == p.researchTiers);
    assert(restored.project == doctrine(faction,1) && restored.researchRemaining == p.researchRemaining);
    std::ifstream file(path);
    std::string data{std::istreambuf_iterator<char>(file), {}};
    file.close();
    const auto modulesStart = data.rfind('\n',data.size()-2)+1;
    const auto modules = data.substr(modulesStart);
    data.resize(modulesStart);
    const auto projectStart = data.rfind('\n',data.size()-2)+1;
    const auto tierStart = data.rfind('\n',projectStart-2)+1;
    const auto tail = data.substr(projectStart);
    data.resize(projectStart);
    // The same active project from a campaign-17 save must resume without a prompt.
    const auto projectRecord = tail.substr(0,tail.rfind(" 1 -1\n"));
    std::ofstream(path) << "campaign-17" << data.substr(11) << projectRecord
                        << "\n4 0 0 0 0  0 0 0 0  0 0 0 0  0 0 0 0  0 0 0 0\n";
    assert(restored.load(path) && restored.project==p.project && !restored.researchPromptPending());
    assert(restored.researchRemaining==p.researchRemaining && restored.researchTiers==p.researchTiers);
    for (const char* bad : {"", "2 -1", "0 -2", "1 30", "1 0"}) {
        std::ofstream(path) << data << projectRecord << ' ' << bad << '\n' << modules;
        assert(!restored.load(path)); // Includes a valid completion ID alongside an active project.
    }
    for (const char* bad : {"", "2 1 2", "2 3 0 0 0 0 0 -1 1", "2 3 0 0 0 0 0 10 0",
                            "2 3 0 0 0 0 0 10 6", "2 3 0 0 0 0 0 11 8", "2 3 0 0 0 0 0 9 1",
                            "2 3 0 0 0 0 0 -2 0", "2 3 0 0 0 0 0 30 0"}) {
        // Keep scrap and modules so invalid project values reach validation.
        std::ofstream(path) << data << bad << " 0 1 -1\n" << modules;
        assert(!restored.load(path));
        assert(restored.home == p.home && restored.researchTiers == p.researchTiers);
    }
    data.resize(tierStart);
    for (const char* bad : {"-1 1 3 2 1 1 1", "10 1 3 2 1 1 1", "2 4 3 2 1 1 1",
                            "2 2 -1 3 1 1 1", "2 0 0 0 4 1 1", "2 1 3 2 1 4 1",
                            "2 1 3 2 1 1 4", "2 1 3 2 1 0 1", "2 1 3 2 1 1 3"}) {
        std::ofstream(path) << data << bad << '\n' << tail << modules;
        assert(!restored.load(path));
        assert(restored.home == p.home && restored.researchTiers == p.researchTiers);
    }
    // Old faction slots 9–11 and idle 12 overlap real shared and Relay
    // project IDs today. Migrate by version, including partially finished work.
    for (int version=13; version<=16; ++version) {
        data.replace(0,11,"campaign-"+std::to_string(version));
        for (int project : {1,9,10,11,12,13}) {
            const int completed=project==1 ? 0 : std::min(3,project-9);
            std::ofstream old(path);
            old << data << p.home << " 1 3 2 " << completed << '\n'
                << p.map.mothership(Side::Enemy) << ' ' << p.map.mothership(Side::Outcasts)
                << " 0 0 0 0 0 " << project << ' ' << (project==12 ? 0 : 2);
            if (version>=14) old << " 5";
            if (version==16) old << "\n1 0 0 2 0 0 0 0 0 0";
            old.close();
            if (project>12) { assert(!restored.load(path)); continue; }
            assert(restored.load(path));
            const Tech expected=project==12 ? Tech::Count : project==1 ? Tech::Drive : doctrine(faction,completed);
            assert(restored.project==expected && restored.researchRemaining==(project==12 ? 0 : 2));
            assert(restored.researchTiers[sharedBranches]==completed);
            assert(!restored.researched(Tech::Engineering) && !restored.researched(Tech::Mining));
            assert(restored.knowsBlueprint("salvage_processor") && !restored.knowsBlueprint("reinforced_plating"));
            assert(restored.scrap==(version==13 ? 0 : version==14 ? 100 : 5));
            Profile migrated;
            assert(restored.save(path) && migrated.load(path) && migrated.project==expected);
            assert(migrated.researchTiers==restored.researchTiers && migrated.scrap==restored.scrap);
            if (version==16) assert(migrated.inventory[Module::Laser]==1 && migrated.berths[0].loadout.has(Module::Shield));
        }
    }
    data.replace(0,11,"campaign-12");
    std::ofstream(path) << data << p.home << " 1 3 2\n";
    assert(restored.load(path) && restored.chartSize() == 5 && restored.berthLimit() == 4);
    assert(restored.researched(Tech::Salvage) && restored.researched(Tech::Drills));
    assert(!restored.researched(doctrine(faction,0)) && restored.project == Tech::Count);
    data.replace(0,11,"campaign-11");
    std::ofstream(path) << data;
    assert(restored.load(path) && restored.chartSize() == regionCount);
    assert(restored.researched(Tech::Network) && !restored.researched(Tech::Refinery));
    assert(!restored.researched(Tech::Triage) && restored.berthLimit() == 4);
    std::filesystem::remove(path);
}

int main() {
    for (int i = 0; i < playableFactionCount; ++i) {
        const auto faction = static_cast<Faction>(i);
        purchases(faction);
        projects(faction);
        roundProgress(faction);
        laboratories(faction);
        specialties(faction);
        specialisations(faction);
        engineeringRewards(faction);
        navigation(faction);
        personnel(faction);
        payout(faction);
        relics(faction);
        persistence(faction);
    }
}
