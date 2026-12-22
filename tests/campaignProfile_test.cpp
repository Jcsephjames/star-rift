#include "campaignProfile.hpp"
#include "savePaths.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <utility>

using campaign::Flight;
using campaign::Profile;
using campaign::System;

constexpr System systems[]{System::Hull, System::Weapon, System::Engine, System::Bombs, System::Radar, System::Reactor};
static_assert(std::size(systems)==int(System::Count));

static void checkSame(const Profile& a, const Profile& b) {
    assert(a.faction == b.faction);
    assert(a.female == b.female);
    assert(a.home == b.home && a.researchTiers == b.researchTiers);
    assert(a.project == b.project && a.researchRemaining == b.researchRemaining);
    assert(a.completedProject == b.completedProject && a.researchPromptPending() == b.researchPromptPending());
    for (int i=1;i<int(campaign::Module::Count);++i)
        assert(a.inventory[campaign::Module(i)] == b.inventory[campaign::Module(i)]);
    for (int i = 0; i < campaign::berthCount; ++i) {
        assert(a.berths[i].craft == b.berths[i].craft);
        assert(a.berths[i].pilot == b.berths[i].pilot);
        assert(a.berths[i].role == b.berths[i].role);
        assert(a.berths[i].loadout.slots == b.berths[i].loadout.slots);
        for (auto system : systems)
            assert(a.berths[i].upgrades.level(system) == b.berths[i].upgrades.level(system));
    }
    for (int i = 0; i < campaign::pilotCount; ++i) {
        assert(a.pilots[i].hired == b.pilots[i].hired);
        assert(a.pilots[i].wins == b.pilots[i].wins);
        assert(a.pilots[i].recovering == b.pilots[i].recovering);
    }
    assert(a.credits == b.credits && a.aether == b.aether && a.stone == b.stone && a.scrap == b.scrap);
    assert(a.sorties == b.sorties && a.legacyMoves == b.legacyMoves);
    assert(a.recoveredWrecks == b.recoveredWrecks && a.cargoWins == b.cargoWins);
    for (auto side : {campaign::Side::Friendly, campaign::Side::Enemy, campaign::Side::Outcasts})
        assert(a.map.mothership(side) == b.map.mothership(side));
    assert(a.map.rounds == b.map.rounds && a.map.phase == b.map.phase);
    assert(a.map.pending.matches(b.map.pending.region, b.map.pending.area));
    assert(a.map.lastAction.matches(b.map.lastAction.region, b.map.lastAction.area));
    for (int i = 0; i < campaign::contractCount; ++i) assert(a.wins[i] == b.wins[i]);
    for (int i = 0; i < campaign::regionCount; ++i) {
        assert(a.map.regions[i].areas == b.map.regions[i].areas);
        assert(a.map.regions[i].held == b.map.regions[i].held);
    }
}

// Advance only as far as the next playable sortie, including an urgent defence.
static void nextFlight(Profile& p, Flight& f, int area, unsigned seed) {
    for (int i = 0; i < 2 && p.map.phase != campaign::Side::Friendly && !p.map.defending(); ++i)
        p.advanceAI();
    assert(p.map.phase == campaign::Side::Friendly || p.map.defending());
    assert(p.launch(f, 0, area, seed));
    if (p.map.defending())
        assert(f.operation.defence && p.map.pending.matches(f.operation.region, f.operation.area));
    else
        assert(f.operation.region == 0 && f.operation.area == area);
}

static void marketplace(const char* path, campaign::Faction faction) {
    using namespace campaign;
    Profile p;
    p.faction = faction;
    p.startMap(73);
    auto reject = [&](int good, Trade side, int lots = 1) {
        const Profile before = p;
        assert(!p.trade(good, side, lots));
        checkSame(before, p);
    };
    p.credits = 520;
    reject(-1, Trade::Buy);
    reject(marketGoodCount, Trade::Sell);
    reject(0, static_cast<Trade>(-1));
    for (int lots : {-1, 0, std::numeric_limits<int>::max()}) reject(0, Trade::Buy, lots);

    // Buy two lots of each with exact funds. Selling one of each returns one quarter.
    assert(p.maxTrade(0, Trade::Buy) == 8);
    assert(p.trade(0, Trade::Buy, 2) && p.trade(1, Trade::Buy, 2) && p.trade(2, Trade::Buy, 2));
    assert(!p.credits && p.scrap == 40 && p.aether == 100 && p.stone == 2);
    for (int i = 0; i < marketGoodCount; ++i) {
        assert(p.maxTrade(i, Trade::Sell) == 2);
        reject(i, Trade::Sell, 3);
        assert(p.trade(i, Trade::Sell));
    }
    assert(p.credits == 65 && p.scrap == 20 && p.aether == 50 && p.stone == 1);
    assert(!p.sorties && !p.map.rounds && !p.recoveredWrecks);
    Profile restored;
    assert(p.save(path) && restored.load(path));
    checkSame(p, restored);

    constexpr int cap = 1'000'000'000;
    for (int i = 0; i < marketGoodCount; ++i) {
        const auto& offer = marketGoods[i];
        assert(offer.sell > 0 && offer.buy == 4 * offer.sell);
        int& held = p.*offer.stock;
        p.credits = offer.buy - 1;
        held = offer.units - 1;
        reject(i, Trade::Buy);
        reject(i, Trade::Sell);
        p.credits = cap;
        held = cap - offer.units;
        assert(p.maxTrade(i, Trade::Buy) == 1);
        reject(i, Trade::Buy, 2);
        assert(p.trade(i, Trade::Buy) && held == cap);
        reject(i, Trade::Buy);
        p.credits = cap - offer.sell;
        assert(p.maxTrade(i, Trade::Sell) == 1);
        reject(i, Trade::Sell, 2);
        assert(p.trade(i, Trade::Sell) && p.credits == cap);
        reject(i, Trade::Sell);
    }

    // Every station improves both quotes, even beyond the four-station income limit.
    constexpr int discounts[] = {2, 1, 5}, bonuses[] = {1, 1, 3};
    for (int r = 0; r < regionCount; ++r) {
        for (int a = 0; a < areasPerRegion; ++a)
            if (facilityAt(r, a) == Facility::Trading) p.map.regions[r].areas[a] = Side::Friendly;
        const int stations = r + 1;
        assert(p.holdings().credits() == 25 * std::min(stations, 4));
        for (int i = 0; i < marketGoodCount; ++i) {
            const auto& offer = marketGoods[i];
            const int buy = offer.buy - stations * discounts[i];
            const int sell = offer.sell + stations * bonuses[i];
            assert(buy > sell && sell > 0);
            p.credits = 2 * buy;
            p.*offer.stock = 0;
            const auto quote = p.marketQuote(i, Trade::Buy);
            assert(quote.stations == stations && quote.price == buy && quote.maxLots == 2);
            reject(i, Trade::Buy, 3);
            assert(p.trade(i, Trade::Buy, 2) && !p.credits);
            assert(p.marketQuote(i, Trade::Sell).price == sell);
            assert(p.trade(i, Trade::Sell) && p.credits == sell);
            p.credits = cap - sell + 1;
            reject(i, Trade::Sell);
            --p.credits;
            assert(p.trade(i, Trade::Sell) && p.credits == cap);
        }
    }
    p.credits = 40;
    assert(p.save(path) && restored.load(path));
    checkSame(p, restored);
    assert(restored.maxTrade(0, Trade::Buy) == 1);
    // A rival taking a station changes the next trade without waiting for a new round.
    restored.map.regions[0].areas[1] = Side::Enemy;
    assert(!restored.trade(0, Trade::Buy) && restored.credits == 40);
    restored.credits = 42;
    assert(restored.trade(0, Trade::Buy) && !restored.credits);
    assert(restored.trade(0, Trade::Sell) && restored.credits == 24);
}

static void upgrades(const char* path, campaign::Faction faction) {
    using namespace campaign;
    Profile p;
    p.legacyHangar=true; // Exercise the entire pre-expansion roster.
    p.faction = faction;
    p.startMap(73);
    auto reject = [&](int berth, System system) {
        const Profile before = p;
        assert(!p.upgrade(berth, system));
        checkSame(before, p);
    };
    p.credits = p.stone = p.aether = p.scrap = 2000;
    for (int invalid : {-1, 2, campaign::berthCount}) reject(invalid, System::Hull);
    reject(0, static_cast<System>(-1));
    reject(1, System::Count);
    assert(!p.retrieve(p.missingPilot()));
    assert(p.buyShip(2, 2));
    // Keep a second hull of the lead model untouched when the roster has three models.
    assert(p.buyShip(3, craftCountFor(faction) == 4 ? 3 : 0));
    const auto cap = [faction](System system) {
        if (system == System::Reactor) return 3;
        const bool industrial = system == System::Hull || system == System::Engine || system == System::Bombs;
        return (faction == Faction::Foundry && industrial) || (faction == Faction::Relay && !industrial) ? 4 : 3;
    };
    constexpr int prices[] = {200, 350, 500, 650};
    for (int berth = 0; berth < craftCountFor(faction); ++berth) {
        assert(p.berths[berth].craft == berth && p.berths[berth].upgrades.empty());
        for (auto system : systems) {
            assert(maxUpgradeLevel(faction, system) == cap(system));
            for (int level = 1; level <= cap(system); ++level) {
                p.credits = prices[level-1];
                const bool plating = system == System::Hull || system == System::Bombs;
                p.stone = plating || system == System::Reactor ? level : 0;
                p.aether = plating ? 0 : 250*level;
                p.scrap = system == System::Reactor ? 50+50*level : system == System::Engine ? 20*level : 100*level;
                for (int* amount : {&p.credits, &p.stone, &p.aether, &p.scrap}) {
                    if (!*amount) continue;
                    --*amount;
                    reject(berth, system);
                    ++*amount;
                }
                assert(p.upgrade(berth, system));
                assert(p.berths[berth].upgrades.level(system) == level);
                assert(!p.credits && !p.stone && !p.aether && !p.scrap);
            }
            p.credits = p.aether = p.stone = p.scrap = 2000;
            reject(berth, system);
        }
    }
    if (craftCountFor(faction) == 3) assert(p.berths[3].upgrades.empty());
    Profile restored;
    assert(p.save(path));
    Profile broken = p;
    broken.berths[1].upgrades.hull = cap(System::Hull)+1;
    assert(!broken.save(path) && restored.load(path));
    checkSame(restored, p);
    Flight f;
    assert(restored.launch(f, restored.home, 0, 73));
    assert(f.player.maxHp == p.leadCraft().hull + 20*cap(System::Hull));
    assert(f.rack.capacity == p.leadCraft().bombs + cap(System::Bombs));
    assert(f.wings.size() == 1 && f.wings[0].upgrades.engine == cap(System::Engine));
    assert(f.wings[0].rack.capacity == craftFor(faction,1).bombs + cap(System::Bombs));

    // Keep the full modern save intact except for one over-limit system on the lead.
    std::ifstream file(path);
    std::string header, lead;
    std::getline(file, header);
    std::getline(file, lead);
    assert(header.find("campaign-19 ") == 0);
    const std::string rest{std::istreambuf_iterator<char>(file), {}};
    file.close();
    for (auto invalid : systems) {
        // The reactor lives with the equipment after the strategy record.
        if (invalid==System::Reactor) continue;
        std::ofstream corrupt(path);
        corrupt << header << "\n0 -2 0";
        for (auto system : systems)
            if (system!=System::Reactor) corrupt << ' ' << (system == invalid ? cap(system)+1 : 0);
        corrupt << '\n' << rest;
        corrupt.close();
        assert(!restored.load(path));
        checkSame(restored,p);
    }
}

static void moduleOwnership(const char* path, campaign::Faction faction) {
    using namespace campaign;
    Profile p;
    p.faction = faction;
    p.startMap(73);
    p.credits = p.scrap = 1000;
    assert(p.buyShip(2,0)); // An uncrewed copy of the commander's ship.
    constexpr auto laser = Module::Laser, shield = Module::Shield;
    auto reject = [&](int berth, Module module, bool buy, FitResult reason, int slot=firstFreeSlot) {
        const Profile before = p;
        assert(p.moduleAction(berth,module,buy,slot) == reason);
        assert(!p.fitModule(berth,module,buy,slot));
        checkSame(before,p);
    };
    for (int invalid : {-1,3,berthCount}) reject(invalid,laser,true,FitResult::Invalid);
    for (auto invalid : {Module::None,Module::Count,Module(-1)}) reject(0,invalid,true,FitResult::Invalid);

    // A new fleet can fill all four slots in any order with credits alone.
    auto& lead=p.berths[0].loadout;
    p.scrap=0;
    struct Purchase { Module module; int slot, price; };
    for (auto [m, slot, price] : {Purchase{Module::Drones,3,250}, {laser,0,300},
                                  {shield,2,350}, {Module::Tractor,1,250}}) {
        p.credits=price-1;
        reject(0,m,false,FitResult::Missing,slot);
        reject(0,m,true,FitResult::Unaffordable,slot);
        ++p.credits;
        assert(p.fitModule(0,m,true,slot) && lead.slots[slot]==m);
        assert(!p.credits && !p.aether && !p.scrap && !p.stone && !p.inventory[m]);
        reject(0,m,true,FitResult::Occupied,slot);
    }
    p.credits=299;
    reject(0,laser,true,FitResult::Occupied);
    for (int slot : {-2,equipmentSlotCount}) reject(0,laser,true,FitResult::Invalid,slot);
    reject(0,laser,false,FitResult::Missing,3);
    reject(0,laser,true,FitResult::Unaffordable,3);
    ++p.credits;
    assert(p.fitModule(0,laser,true,3) && !p.credits && lead.count(laser)==2);
    assert(p.inventory[Module::Drones]==1 && p.fitModule(0,Module::Drones,false,3));
    assert(!p.inventory[Module::Drones] && p.inventory[laser]==1 && lead.slots[3]==Module::Drones);
    assert(p.fitModule(2,laser,false,3) && !p.inventory[laser]); // Free even on an uncrewed ship.
    const Profile before = p;
    assert(!p.transferModule(2,0,laser) && !p.transferModule(0,0,laser));
    assert(!p.removeModule(0,laser,3) && !p.removeModule(2,laser,equipmentSlotCount));
    assert(!p.transferModule(0,3,laser) && !p.removeModule(1,laser));
    checkSame(before,p);
    assert(p.removeModule(0,shield,2) && !p.removeModule(0,shield));
    assert(p.inventory[shield] == 1 && p.transferModule(0,2,laser));
    assert(!lead.has(laser) && p.berths[2].loadout.count(laser)==2);
    Profile restored;
    assert(p.save(path) && restored.load(path));
    checkSame(restored,p);
    assert(restored.fitModule(0,shield) && restored.berths[0].loadout.slots[0]==shield);
    assert(!restored.inventory[shield]);
    assert(!restored.fitModule(1,shield) && !restored.credits && !restored.scrap);
    assert(restored.assign(2,0) && restored.takeCommand(2));
    assert(restored.save(path) && p.load(path));
    checkSame(restored,p);
    Flight f;
    assert(p.launch(f,p.home,0,7) && f.wings.size()==1);
    const int volley=resolveLoadout(p.leadCraft(),p.leadUpgrades(),{}).volley;
    assert(f.player.systems.extraDamage==(volley*40+50)/100 && f.player.systems.equipment.count(laser)==2);
    assert(!f.player.systems.shield && !f.player.systems.droneKits);
    assert(f.wings[0].berth==0 && f.wings[0].ship.systems.shield==25);
    assert(!f.wings[0].ship.systems.extraDamage && f.wings[0].ship.systems.droneKits==1);
    f.wings[0].ship.hp = 0;
    p.settle(f,true);
    assert(p.berths[0].craft==vacant && p.berths[0].loadout.empty() && !p.inventory[shield]);
    assert(!p.inventory[Module::Drones] && p.berths[2].loadout.count(laser)==2);
    assert(p.save(path) && restored.load(path));
    checkSame(restored,p);

    p.inventory[laser] = Inventory::limit-1;
    assert(!p.save(path)); // Both installed copies count towards the cap.
    --p.inventory[laser];
    reject(1,laser,true,FitResult::Full);
    assert(p.removeModule(2,laser,3) && p.berths[2].loadout.slots[0]==laser);
    assert(p.removeModule(2,laser) && p.inventory[laser]==Inventory::limit);
    assert(p.save(path) && restored.load(path));
    checkSame(restored,p);
}

static void manufacturing(const char* path, campaign::Faction faction) {
    using namespace campaign;
    constexpr auto processor = Module::Salvage;
    static_assert(moduleForBlueprint(techDef(Tech::Salvage).reward.blueprintId)==processor);
    static_assert(moduleForBlueprint("")==Module::None && moduleForBlueprint("unknown")==Module::None);
    const auto price = moduleDef(processor).price;
    Profile p;
    p.faction = faction;
    p.startMap(73);
    p.credits = p.scrap = p.aether = p.stone = 10000;
    auto reject = [&](Module module, FitResult reason) {
        const Profile before = p;
        assert(p.manufactureAction(module) == reason && !p.manufactureModule(module));
        assert(p.moduleAction(0,module,true) == reason && !p.fitModule(0,module,true));
        checkSame(before,p);
    };
    for (auto invalid : {Module::None,Module::Count,Module(-1)}) reject(invalid,FitResult::Invalid);
    for (auto standard : {Module::Laser,Module::Shield,Module::Tractor,Module::Drones,Module::Mining}) {
        assert(p.manufactureAction(standard) == FitResult::Ok);
        assert(p.manufactureModule(standard) && p.inventory[standard] == 1);
    }
    assert(p.berths[0].loadout.empty());
    reject(processor,FitResult::Locked);
    assert(p.moduleAction(0,processor,false) == FitResult::Missing);

    // An acquired unit can be fitted, transferred and saved without teaching its design.
    p.inventory[processor] = 1;
    const Profile acquired = p;
    for (int model=0; model<craftCountFor(faction); ++model) {
        p.berths[0].craft = model;
        assert(p.fitModule(0,processor) && !p.inventory[processor]);
        assert(p.transferModule(0,1,processor) && p.berths[1].loadout.has(processor));
        assert(!p.fitModule(0,processor));
        Profile copy;
        assert(p.save(path) && copy.load(path));
        checkSame(copy,p);
        assert(copy.manufactureAction(processor) == FitResult::Locked);
        assert(p.removeModule(1,processor));
    }
    p.berths[0].craft = acquired.berths[0].craft;
    checkSame(p,acquired);
    assert(p.fitModule(1,processor));
    assert(p.research(Tech::Refinery,true) && p.research(Tech::Sifting,true));
    assert(p.startResearch(Tech::Salvage));
    reject(processor,FitResult::Locked);
    assert(p.research(Tech::Salvage,true) && p.knowsBlueprint("salvage_processor"));
    assert(!p.inventory[processor] && p.berths[1].loadout.has(processor));

    p.credits = price.credits;
    p.scrap = price.scrap;
    p.aether = price.aether;
    p.stone = price.stone;
    for (int* stock : {&p.credits,&p.scrap,&p.aether,&p.stone}) {
        if (!*stock) continue;
        --*stock;
        reject(processor,FitResult::Unaffordable);
        ++*stock;
    }
    p.inventory[processor] = Inventory::limit-1; // One is already installed.
    reject(processor,FitResult::Full);
    p.inventory[processor] = 0;
    for (int model=0; model<craftCountFor(faction); ++model) {
        Profile fitted = p;
        fitted.berths[0].craft = model;
        assert(fitted.fitModule(0,processor,true) && fitted.berths[0].loadout.has(processor));
        assert(!fitted.inventory[processor] && !fitted.credits && !fitted.scrap && !fitted.aether && !fitted.stone);

        // Leave a free slot but too little power for a new processor on any model.
        Profile stored = p;
        stored.berths[0].craft = model;
        assert(stored.fitModule(0,Module::Mining));
        assert(stored.fitModule(0,Module::Laser) && stored.fitModule(0,Module::Shield));
        const Profile before = stored;
        assert(stored.moduleAction(0,processor,true)==FitResult::Power);
        assert(!stored.fitModule(0,processor,true));
        checkSame(stored,before);
        assert(stored.manufactureModule(processor) && stored.inventory[processor] == 1);
        Profile copy;
        assert(stored.save(path) && copy.load(path) && copy.knowsBlueprint("salvage_processor"));
        checkSame(stored,copy);
        assert(copy.removeModule(0,Module::Laser) && copy.removeModule(0,Module::Shield));
        assert(copy.removeModule(0,Module::Mining) && copy.fitModule(0,processor));
        checkSame(fitted,copy);
    }
}

static void reactorLoadouts(const char* path, campaign::Faction faction) {
    using namespace campaign;
    for (int model=0; model<craftCountFor(faction); ++model) {
        Profile p;
        p.faction=faction;
        p.startMap(73);
        p.berths[0].craft=p.berths[1].craft=model;
        const auto& craft=craftFor(faction,model);
        auto& ship=p.berths[0];
        const int base=craft.baseReactor();
        static_assert(std::size(shopItems)==equipmentSlotCount && equipmentSlotCount==4);
        p.credits=1150;
        for (int i=0;i<equipmentSlotCount;++i)
            assert(p.fitModule(0,shopItems[i],true,equipmentSlotCount-1-i));
        assert(!p.credits && ship.loadout.draw()==4 && ship.loadout.valid(craft,ship.upgrades));
        for (auto m : shopItems) assert(p.removeModule(0,m));
        // Even a light hull can use four copies of any shop item.
        for (auto m : shopItems) {
            Profile stacked=p;
            stacked.credits=3*moduleDef(m).price.credits;
            assert(stacked.fitModule(0,m));
            for (int i=1;i<equipmentSlotCount;++i) assert(stacked.fitModule(0,m,true));
            assert(!stacked.credits && stacked.berths[0].loadout.count(m)==4);
            ShipSystems systems;
            systems.launch(resolveLoadout(craft,ship.upgrades,stacked.berths[0].loadout));
            if (m==Module::Laser) assert(systems.extraDamage==(resolveLoadout(craft,ship.upgrades,{}).volley*80+50)/100);
            if (m==Module::Shield) assert(systems.maxShield==100);
            if (m==Module::Drones) assert(systems.droneKits==4);
            if (m==Module::Tractor) assert(systems.tractorReach()==tractorRange+180.f);
        }

        // Two mining lasers leave zero to two power on an unmodified reactor.
        p.credits=p.stone=p.scrap=p.aether=10000;
        assert(p.upgrade(0,System::Hull) && ship.upgrades.reactorCapacity(craft)==base);
        assert(p.fitModule(0,Module::Mining,true,0) && p.fitModule(0,Module::Mining,true,3));
        p.inventory[Module::Salvage]=1;
        const Profile lowPower=p;
        assert(p.moduleAction(0,Module::Salvage,false)==FitResult::Power);
        assert(!p.fitModule(0,Module::Salvage));
        checkSame(p,lowPower);
        for (int tier=0;tier<=3;++tier) {
            const int spare=base+tier-4;
            assert(resolveLoadout(craft,ship.upgrades,ship.loadout,3).spare==spare);
            for (auto m : {Module::Tractor,Module::Mining,Module::Shield,Module::Salvage}) {
                const auto expected=moduleDef(m).draw<=spare ? FitResult::Ok : FitResult::Power;
                assert(p.moduleAction(0,m,m!=Module::Salvage)==expected);
            }
            // Replacing a mining laser frees two power before the fit is evaluated.
            assert(p.moduleAction(0,Module::Salvage,false,3)==(spare ? FitResult::Ok : FitResult::Power));
            if (tier<3) assert(p.upgrade(0,System::Reactor));
        }
        assert(!p.upgrade(0,System::Reactor) && p.berths[1].upgrades.reactor==0);
        assert(p.fitModule(0,Module::Salvage,false,3) && p.inventory[Module::Mining]==1);
        assert(p.fitModule(0,Module::Shield) && p.fitModule(0,Module::Laser));
        assert(ship.loadout.draw()==7 && ship.loadout.count(Module::None)==0);
        assert(p.fitModule(1,Module::Mining,true));
        assert(p.fitModule(1,Module::Tractor) && p.fitModule(1,Module::Drones));
        const Profile before=p;
        assert(!p.transferModule(1,0,Module::Mining));
        assert(!p.fitModule(0,Module::Tractor,true));
        checkSame(before,p);
        assert(p.takeCommand(1));
        Profile copy;
        assert(p.save(path) && copy.load(path));
        checkSame(p,copy);
        Flight f;
        assert(copy.launch(f,copy.home,0,73) && f.wings.size()==1);
        assert(f.player.systems.tractorReach()==tractorRange && f.player.systems.has(Module::Mining));
        assert(f.player.systems.droneKits==1 && !f.player.systems.maxShield);
        const auto& systems=f.wings[0].ship.systems;
        assert(systems.maxShield==25 && systems.extraDamage>0 && systems.equipment.slots==ship.loadout.slots);
        assert(systems.salvagePercent()==salvageBonusPercent && systems.has(Module::Mining));
        f.wings[0].ship.hp=0;
        copy.settle(f,true);
        assert(copy.berths[0].loadout.empty() && copy.berths[0].upgrades.empty());
        assert(copy.inventory[Module::Mining]==1 && copy.berths[1].loadout.has(Module::Tractor));
    }
}

static void independentShips(const char* path, campaign::Faction faction) {
    Profile p;
    p.legacyHangar=true; // Exercise the entire pre-expansion roster.
    p.faction = faction;
    p.credits = p.aether = 5000;
    p.stone = 15;
    p.scrap = 2000;
    // Two more ships of the same model as the commander, still uncrewed.
    assert(p.buyShip(2, 0) && p.buyShip(3, 0));
    assert(p.upgrade(0, System::Bombs) && p.upgrade(0, System::Radar));
    assert(p.upgrade(2, System::Engine) && p.upgrade(2, System::Hull));
    assert(p.upgrade(3, System::Weapon) && p.upgrade(3, System::Weapon));
    assert(p.leadUpgrades().engine == 0 && p.berths[2].upgrades.weapon == 0);
    assert(p.berths[3].upgrades.hull == 0 && p.escorts().size() == 1);
    assert(p.recruit(1) && p.assign(2, 0) && p.assign(3, 1));
    assert(p.assign(2, 1)); // Swap pilots, keeping their ships' equipment in place.
    Profile restored;
    assert(p.save(path) && restored.load(path));
    checkSame(p, restored);
    Flight f;
    assert(restored.launch(f, restored.home, 0, 73));
    assert(f.rack.capacity == p.leadCraft().bombs + 1);
    assert(f.radar.sweepSeconds == p.leadUpgrades().sweepSeconds());
    assert(f.wings.size() == 2 && f.wings[0].pilotId == 1 && f.wings[1].pilotId == 0);
    assert(f.wings[0].upgrades.engine == 1 && f.wings[0].ship.maxHp == p.leadCraft().hull + 30);
    assert(f.wings[1].upgrades.weapon == 2 && f.wings[1].ship.maxHp == p.leadCraft().hull);
    f.wings[0].ship.hp = 0;
    restored.settle(f, true);
    assert(restored.berths[2].upgrades.empty() && restored.buyShip(2, 0));
    assert(restored.berths[2].upgrades.empty() && restored.berths[3].upgrades.weapon == 2);
    assert(restored.leadUpgrades().bombs == 1 && restored.leadUpgrades().radar == 1);
}

static void migration(const char* path) {
    Profile p;
    Profile expected{campaign::Faction::Foundry, 750, 0, 4, 7, {1,3,2}};
    expected.map.startLegacy();
    expected.map.rounds = expected.sorties;
    expected.berths[0].upgrades = {2, 1};
    expected.pilots[0] = {true, 3, true};
    for (const auto& [oldAmount, newAmount] : {
            std::pair{0,0}, {1,83}, {2,167}, {3,250}, {1'000'000'000,1'000'000'000}}) {
        const auto line = "campaign-1 foundry 750 " + std::to_string(oldAmount) + " 4 2 1 3 1 7 1 3 2";
        std::ofstream(path) << line;
        assert(p.load(path));
        expected.aether = newAmount;
        checkSame(p, expected);
        std::string original;
        std::getline(std::ifstream(path), original);
        assert(original == line); // No writes during load.
        assert(p.save(path));
        std::string version;
        std::ifstream(path) >> version;
        assert(version == "campaign-19");
        Profile reloaded;
        assert(reloaded.load(path));
        checkSame(reloaded, expected);
    }
    Flight f;
    f.extracted = true;
    f.aether = 900;
    p.settle(f);
    assert(p.aether == 1'000'000'000);
    assert(p.save(path) && p.load(path));

    // Campaign 2 already stores modern Aether. Default both new choices on load.
    p.female = true;
    p.chooseStarter(true);
    std::ofstream(path) << "campaign-2 foundry 750 125 4 2 1 3 1 7 1 3 2";
    assert(p.load(path));
    expected.aether = 125;
    checkSame(p, expected);
    assert(p.save(path) && p.load(path));
    checkSame(p, expected);

    // Campaign 3 already supported choosing the other ship. Preserve both the
    // crew member's experience and the commander's choice when splitting them.
    std::ofstream(path) << "campaign-3 foundry 750 125 4 2 1 3 1 7 1 3 2 1 1";
    assert(p.load(path));
    expected.female = true;
    expected.chooseStarter(true);
    checkSame(p, expected);
    assert(p.leadCraft().id == campaign::sootMoth.id && p.berths[1].craft == 0);
    assert(p.escorts().empty() && p.pilotBerth(0) == 1 && p.pilotLevel(0) == 1);
    assert(p.save(path) && p.load(path));
    checkSame(p, expected);

    // A legacy commander can be in any berth. Keep that hull and retire "fly solo".
    std::ofstream(path) << "campaign-5 relay 500 12 4 0 1 2 1 0 0 1 1 -1 "
                           "0 0 1 -1 2 -2 -1 -1 1 1 0 0 0 0 0 0 0";
    assert(p.load(path) && p.leadBerth() == 2 && p.leadCraft().id == campaign::boilerLance.id);
    assert(p.leadUpgrades().weapon == 1 && p.berths[0].upgrades.empty());
    assert(p.wins[campaign::mineContract] == 1 && p.escorts().size() == 1);
    assert(p.berths[0].role == campaign::Role::Wing && p.berths[1].role == campaign::Role::Escort);
    assert(!p.assign(2, 0) && !p.assign(0, campaign::commander));
    assert(p.save(path) && expected.load(path));
    checkSame(p, expected);

    // A selected wingman takes priority over earlier berths, including uncrewed ships.
    std::ofstream(path) << "campaign-4 relay 500 0 0 0 0 0 0 0 0 0 3 "
                           "0 -2 2 -1 -1 -1 1 0 1 0 0 0 0 0 0 0 0";
    assert(p.load(path) && p.berths[3].role == campaign::Role::Wing);
    assert(p.berths[1].role == campaign::Role::Escort);

    // The first ship beyond the lead may be uncrewed after a previous loss.
    std::ofstream(path) << "campaign-6 foundry 500 0 0 0 0 0 0 0 0 0 0 "
                           "0 -2 -1 -1 2 -1 1 0 1 0 0 0 0 0 0 0 0";
    assert(p.load(path) && p.berths[2].role == campaign::Role::Wing);
    assert(p.berths[1].role == campaign::Role::Escort && p.berths[3].role == campaign::Role::Escort);
    assert(p.save(path) && expected.load(path));
    checkSame(p, expected);

    std::ofstream(path) << "campaign-7 relay 1250 8647 29 3 2 13 2 3 5 2 0 "
                           "0 0 1 1 1 2 2 2 0 2 -2 0 1 12 0 1 2 0 1 4 0";
    assert(p.load(path) && p.leadBerth() == 3);
    assert(p.leadUpgrades().hull == 3 && p.leadUpgrades().weapon == 2);
    assert(p.berths[1].role == campaign::Role::Miner);
    for (const auto& escort : p.escorts()) assert(escort.upgrades.empty());
    assert(p.save(path) && expected.load(path));
    checkSame(p, expected);

    // The Foundry commander's existing level three carries over until they buy level four.
    std::ofstream(path) << "campaign-7 foundry 650 0 4 3 3 0 0 0 0 0 0 "
                           "0 0 1 -1 -1 0 -1 -1 0 2 -2 0 1 0 0 0 0 0 0 0 0";
    assert(p.load(path) && p.leadBerth() == 3 && p.leadUpgrades().hull == 3);
    assert(!p.scrap && !p.upgrade(3, System::Hull));
    p.scrap = 400;
    assert(!p.upgrade(3, System::Weapon) && p.upgrade(3, System::Hull));
    assert(p.leadUpgrades().hull == 4 && p.leadUpgrades().weapon == 3);
    assert(!p.credits && !p.stone && p.berths[0].upgrades.empty());
    assert(p.save(path) && expected.load(path));
    checkSame(p, expected);
}

static void regionalSaves(const char* path) {
    using namespace campaign;
    for (unsigned seed = 1; seed <= 12; ++seed) {
        Profile original, restored;
        original.startMap(seed);
        const Target first = original.map.opening();
        assert(original.home == first.region);
        assert(original.save(path));
        for (int preview = 0; preview < 2; ++preview) {
            restored.startMap(seed + 100);
            assert(restored.load(path));
            checkSame(original, restored);
            assert(restored.home == original.home && restored.charted(first.region));
            assert(restored.map.opening().matches(first.region, first.area));
        }
        original.map.resolve(original.operation(first.region, first.area), true);
        assert(original.map.opening(original.home).matches(first.region, first.area));
    }
    const std::string crew = " foundry 700 120 4 12 2 1 0 1 1\n"
                             "0 -2 0 1 0 0 0 0\n1 0 1 0 0 0 0 2\n"
                             "-1 -1 0 0 0 0 0 0\n-1 -1 0 0 0 0 0 0\n"
                             "1 3 0\n0 0 0\n0 0 0\n";
    std::ofstream(path) << "campaign-8" << crew;
    Profile p;
    p.map.regions[4].areas.fill(Side::Enemy);
    assert(p.load(path) && p.faction == Faction::Foundry && p.sorties == 12);
    assert(p.credits == 700 && p.leadUpgrades().hull == 1 && p.berths[1].upgrades.radar == 2);
    Profile freshMap = p;
    freshMap.map.startLegacy();
    freshMap.map.rounds = p.sorties;
    checkSame(p, freshMap);

    // All three factions, a contested region and a long-held majority survive reloading.
    auto& first = p.map.regions.front();
    first.areas.fill(Side::Enemy);
    first.areas[0] = Side::Friendly;
    first.held = 12;
    p.map.regions.back().areas.fill(Side::Friendly);
    p.map.regions.back().held = 3;
    p.map.regions[4].areas = {Side::Friendly, Side::Enemy, Side::Outcasts, Side::Enemy};
    p.map.regions[3].areas.fill(Side::Outcasts);
    p.map.regions[3].held = 5;
    Profile reloaded;
    assert(p.save(path) && reloaded.load(path));
    checkSame(reloaded, p);
    const auto before = p.operation(4, 2);
    const auto after = reloaded.operation(4, 2);
    assert(before.outcasts && after.outcasts);
    assert(before.defenders == after.defenders && before.credits == after.credits &&
           before.difficulty == after.difficulty);
    Profile invalid = p;
    invalid.map.regions[4].held = 1;
    assert(!invalid.save(path) && reloaded.load(path));
    invalid = p;
    invalid.faction = Faction::Count;
    assert(!invalid.save(path) && reloaded.load(path));
    checkSame(reloaded, p);

    std::string prefix = "campaign-9" + crew;
    for (int i = 1; i < regionCount; ++i) prefix += "0 0000000000\n";
    for (const char* lastRegion : {
            "", "0 000000000", "0 00000000000", "0 0000000003", "0 X000000000",
            "0 0000000000 extra", "-1 1111111111", "13 2222222222", "1 1111122222"}) {
        std::ofstream(path) << prefix << lastRegion;
        assert(!reloaded.load(path));
        checkSame(reloaded, p);
    }
    std::ofstream(path) << prefix << "3 1111112222";
    assert(reloaded.load(path) && reloaded.map.regions.back().held == 3);
    assert(reloaded.map.regions.back().owner() == Side::Friendly);
    assert(reloaded.chartSize() == regionCount && reloaded.researched(Tech::Network));
    // Version 9 starts a fresh player turn, preserving all existing territory.
    assert(reloaded.map.rounds == reloaded.sorties && reloaded.map.phase == Side::Friendly);
    assert(reloaded.map.count(Side::Outcasts) == 0);
    Flight f;
    reloaded.launch(f, 0, 0, 10);
    reloaded.settle(f, true);
    reloaded.advanceAI();
    reloaded.advanceAI();
    int occupied = 0;
    for (const auto& region : reloaded.map.regions) occupied += region.count(Side::Outcasts);
    assert(occupied == 1);
    assert(reloaded.save(path) && p.load(path));
    checkSame(reloaded,p);

    prefix.replace(0,10,"campaign-10");
    std::ofstream(path) << prefix << "0 0000000004";
    assert(!reloaded.load(path));
    checkSame(reloaded,p);
    std::ofstream(path) << prefix << "8 3333330123";
    assert(reloaded.load(path));
    assert(reloaded.map.rounds == 12 && reloaded.map.phase == Side::Friendly);
    assert(reloaded.map.regions.back().held == 8 && reloaded.map.regions.back().owner() == Side::Outcasts);
    assert(reloaded.chartSize() == regionCount && reloaded.researched(Tech::Network));
    assert(reloaded.save(path) && p.load(path));
    checkSame(reloaded,p);

    prefix.replace(0,11,"campaign-11");
    prefix += "3 1111112222\n";
    for (const char* turn : {
            "", "11 1 -1 -1 -1", "11 1 -1 -1 -1 -1 extra", // Truncated or trailing data.
            "11 0 -1 -1 -1 -1", "11 4 -1 -1 1 1", // Unknown active faction.
            "-1 1 -1 -1 -1 -1", "13 1 -1 -1 -1 -1", // Impossible round counts.
            "12 2 -1 -1 1 1", "1 2 -1 -1 1 1", // No player action or impossible tenure.
            "11 1 9 0 -1 -1", "11 1 -1 -1 1 1", // Player turn with stale targets.
            "11 2 -1 -1 -1 -1", "11 3 -1 -1 10 1", // Missing or invalid last action.
            "11 2 9 -1 1 1", "11 3 -1 2 1 1", "11 2 0 0 1 1", // Partial or neutral defence.
            "11 3 10 0 1 1", "11 2 9 10 1 1"}) { // Out-of-bounds defence.
        std::ofstream(path) << prefix << turn;
        assert(!reloaded.load(path));
        checkSame(reloaded,p);
    }
}

static void scrapSaves(const char* path) {
    using namespace campaign;
    // Campaign 13 could be saved while the rivals responded to a relocation.
    std::string body = " outcasts 800 0 0 0 0 0 0 0 0\n"
                       "0 -2 0 0 0 0 0 0\n1 0 1 0 0 0 0 0\n"
                       "-1 -1 0 0 0 0 0 0\n-1 -1 0 0 0 0 0 0\n"
                       "1 0 0\n0 0 0\n0 0 0\n";
    for (int i=0; i<regionCount; ++i) body += "0 0000000000\n";
    body += "1 3 -1 -1 4 -1\n4 0 0 0 0\n1 9 0 2 0 0 0 12 0";
    std::ofstream(path) << "campaign-13" << body;
    Profile p;
    p.scrap = 7;
    assert(p.load(path) && p.faction == Faction::Outcasts && p.scrap == 0);
    assert(p.home == 4 && p.map.mothership(Side::Friendly) == 4);
    assert(p.map.mothership(Side::Enemy) == 1 && p.map.mothership(Side::Outcasts) == 9);
    assert(p.legacyMoves == 2 && !p.sorties && p.map.lastAction.matches(4,-1));
    assert(p.advanceAI().actor == Side::Outcasts && p.advanceAI().actor == Side::Enemy);
    assert(p.map.phase == Side::Friendly && p.map.rounds == 2);
    p.scrap = 1'000'000'000;
    Profile copy;
    assert(p.save(path) && copy.load(path));
    checkSame(p, copy);
    for (const char* version : {"campaign-14", "campaign-15"}) {
        for (const char* invalid : {"", "-1", "1000000001", "4 0", "scrap"}) {
            std::ofstream(path) << version << body << ' ' << invalid;
            assert(!copy.load(path));
            checkSame(p, copy);
        }
    }
    for (auto [old, converted] : {std::pair{0,0}, {17,340}, {1'000'000'000,1'000'000'000}}) {
        std::ofstream(path) << "campaign-14" << body << ' ' << old;
        assert(p.load(path) && p.scrap == converted);
        assert(p.save(path) && copy.load(path));
        checkSame(p,copy); // Converting a second time would multiply by another twenty.
    }
    std::ofstream(path) << "campaign-15" << body << " 764";
    p.inventory[Module::Shield] = 4;
    p.berths[0].loadout.slots[0] = Module::Laser;
    assert(p.load(path) && p.scrap == 764 && !p.inventory[Module::Shield]);
    for (const auto& bay : p.berths) assert(bay.loadout.empty());
    assert(p.save(path) && copy.load(path));
    checkSame(p,copy);
    for (const char* bad : {
        "0 0 0 0 0 0 0 0 0",      // Truncated.
        "-1 0 0 0 0 0 0 0 0 0",   // Negative inventory.
        "0 0 3 0 0 0 0 0 0 0",    // Unknown module.
        "0 0 2 0 0 0 0 0 0 0",    // Shield in a weapon socket.
        "0 0 1 2 0 0 0 0 0 0",    // More than the base reactor can supply.
        "0 0 0 0 0 0 1 0 0 0",    // Module on an empty berth.
        "1000000000 0 1 0 0 0 0 0 0 0"}) {
        std::ofstream(path) << "campaign-16" << body << " 764\n" << bad;
        assert(!copy.load(path));
        checkSame(p,copy);
    }
    // Existing weapons, shields and loose spares retain their positions.
    std::ofstream(path) << "campaign-16" << body << " 764\n2 1 1 0 0 2 0 0 0 0";
    assert(p.load(path) && p.berths[0].loadout.has(Module::Laser) && p.berths[1].loadout.has(Module::Shield));
    assert(p.inventory[Module::Laser]==2 && p.inventory[Module::Shield]==1);
    assert(!p.inventory[Module::Tractor] && !p.inventory[Module::Mining]);
    assert(p.berths[0].loadout.slots[0]==Module::Laser && p.berths[1].loadout.slots[1]==Module::Shield);
    for (auto& bay:p.berths)
        assert(!bay.upgrades.reactor && bay.loadout.slots[2]==Module::None && bay.loadout.slots[3]==Module::None);
    assert(p.save(path) && copy.load(path));
    checkSame(p,copy);
    std::ifstream file(path);
    std::string prefix{std::istreambuf_iterator<char>(file),{}};
    prefix.resize(prefix.rfind('\n',prefix.size()-2)+1);
    file.close();
    const std::string currentPrefix=prefix;
    // The original campaign-17 catalogue ended at the mining laser. New stock starts empty.
    prefix.replace(0,11,"campaign-17");
    prefix.resize(prefix.rfind(" 0 -1\n"));
    prefix += '\n'; // No research prompt fields.
    std::ofstream(path) << prefix << "4 2 1 3 4 1 0 4 1 0 2 0 0 0 0 0 0 0 0 0 0\n";
    Profile original = p, migrated;
    original.inventory[Module::Tractor] = 3;
    original.inventory[Module::Mining] = 4;
    original.berths[0].loadout.slots[2] = Module::Mining;
    original.berths[0].upgrades.reactor = 1;
    migrated.inventory[Module::Salvage] = 8;
    assert(migrated.load(path));
    checkSame(original,migrated);
    for (const char* bad : {
        "3 2 1 0 0 1 0 0 0",       // Missing a catalogue entry.
        "4 2 1 -1 0 1 0 0 0",      // Negative tractor stock.
        "4 2 1 0 0 1 0 0 4",       // Reactor exceeds tier three.
        "4 2 1 0 0 1 0 0 -1",      // Negative reactor.
        "4 2 1 0 0 1 0 2 1",       // Shield in the utility socket.
        "4 2 1 0 0 1 0 5 1",       // Design beyond this save's catalogue.
        "5 2 1 0 0 -1 1 0 0 1",    // Negative processor stock.
        "5 2 1 0 0 0 1 0 6 1",     // Unknown utility.
        "4 2 1 0 0 1 2 4 3"}) {    // Eight power on a fully upgraded medium hull.
        std::ofstream(path) << prefix << bad << " 0 2 0 0 0 0 0 0 0 0 0 0\n";
        assert(!copy.load(path));
        checkSame(p,copy);
    }
    // The last typed format supported salvage and the research prompt.
    std::ofstream(path) << "campaign-18" << currentPrefix.substr(11)
                        << "5 2 1 3 4 5 1 0 5 1 0 2 0 0 0 0 0 0 0 0 0 0\n";
    original.inventory[Module::Salvage]=5;
    original.berths[0].loadout.slots[2]=Module::Salvage;
    migrated.inventory[Module::Drones]=3;
    assert(migrated.load(path));
    checkSame(original,migrated);

    // Preserve arbitrary positions, duplicate items and drone inventory on disk.
    original.berths[0].loadout.slots={Module::Shield,Module::Drones,Module::Laser,Module::Drones};
    original.berths[1].loadout.slots={Module::None,Module::None,Module::None,Module::Tractor};
    original.inventory[Module::Drones]=7;
    assert(original.save(path) && migrated.load(path));
    checkSame(original,migrated);
    for (const char* bad : {
        "6 2 1 3 4 5 7 2 6 1 7 1",    // Unknown ID in slot four.
        "6 2 1 3 4 5 7 2 6 1 -1 1",   // Negative ID.
        "6 2 1 3 4 5 7 2 6 1 6 4",    // Invalid reactor.
        "6 2 1 3 4 5 999999999 2 6 1 6 1", // Both installed copies count towards the limit.
        "6 2 1 3 4 5 7 2 6 1 6"}) {   // Truncated record.
        std::ofstream(path) << currentPrefix << bad << " 0 0 0 3 0 0 0 0 0 0 0 0 0 0 0\n";
        assert(!migrated.load(path));
        checkSame(original,migrated);
    }
}

static void extraction(campaign::Faction faction) {
    Profile p;
    p.faction = faction;
    p.startMap(27);
    const auto first = p.map.opening();
    Flight f;
    assert(p.launch(f, first.region, first.area, 41));
    f.scrap = 164;
    auto failed = p;
    failed.settle(f);
    assert(!failed.scrap);
    f.extracted = true;
    auto aborted = p;
    aborted.settle(f, true);
    assert(!aborted.scrap);
    p.settle(f);
    assert(p.scrap == 164 && !p.recoveredWrecks);
    assert(p.settle(f).actor == campaign::Side::Neutral && p.scrap == 164);
    if (faction != campaign::Faction::Outcasts) {
        assert(p.credits >= 200 && p.buyShip(2,1) && p.scrap == 4);
    }
}

static void turnSaves(const char* path, campaign::Faction faction) {
    using namespace campaign;
    for (Side attacker : {Side::Outcasts, Side::Enemy}) {
        Profile p;
        p.faction = faction;
        p.startMap(3);
        p.sorties = 6;
        p.map.rounds = 5;
        p.map.phase = attacker;
        p.map.lastAction = {8, 4};
        p.map.regions[0].areas.fill(Side::Friendly);
        p.map.regions[0].held = 6; // Includes the current player's completed action.
        Profile restored;
        assert(p.save(path) && restored.load(path));
        checkSame(p, restored);
        p.map.pending = {0, 9};
        assert(p.save(path) && restored.load(path));
        checkSame(p, restored);

        // Loading mid-raid must resume the same defence, even if a different
        // area was highlighted before loading.
        Flight f;
        restored.launch(f, 2, 1, 29);
        assert(f.operation.defence && p.map.pending.matches(f.operation.region, f.operation.area));
        assert(f.operation.outcasts == (attacker == Side::Outcasts));
        assert(f.opponent() == p.factionFor(attacker) && f.opponent() != p.faction);
        restored.settle(f, true);
        assert(restored.map.regions[0].areas[9] == attacker);
        assert(restored.map.pending.matches(-1, -1) && restored.map.phase != attacker);
        assert(restored.save(path) && p.load(path));
        checkSame(p, restored);
    }
}

static void roleSelection(const char* path, campaign::Faction faction) {
    using namespace campaign;
    Profile p;
    p.legacyHangar=true; // Exercise the entire pre-expansion roster.
    p.faction = faction;
    assert(p.berths[1].role == Role::Wing && p.escorts()[0].role == Role::Wing);
    const Profile before = p;
    for (int index : {-1, 0, 2, berthCount}) assert(!p.setRole(index, Role::Miner));
    assert(!p.setRole(1, Role::Wing) && !p.setRole(1, static_cast<Role>(99)));
    checkSame(p, before);

    p.credits = 2000;
    p.scrap = 1000;
    p.stone = 10;
    assert(p.buyShip(2, 2) && p.buyShip(3, 2));
    assert(p.berths[2].role == Role::Escort && p.berths[3].role == Role::Escort);
    assert(p.setRole(2, Role::Wing) && p.berths[1].role == Role::Escort);
    assert(p.setRole(3, Role::Miner) && p.assign(3, 0));
    assert(p.recruit(1) && p.assign(2,1) && p.assign(2,0));
    Flight f;
    assert(p.launch(f, p.home, 1, 13));
    assert(f.wings.size() == 2);
    assert(f.wings[0].role == Role::Wing && f.wings[0].pilotId == 0);
    assert(f.wings[1].role == Role::Miner && f.wings[1].pilotId == 1);
    Profile restored;
    assert(p.save(path) && restored.load(path));
    checkSame(restored, p);
    // Zero wingmen and several miners are valid, even with identical models.
    assert(p.setRole(2, Role::Miner) && p.save(path) && restored.load(path));
    checkSame(restored, p);
    assert(p.launch(f, p.home, 1, 14));
    f.wings[0].ship.hp = 0;
    p.settle(f);
    assert(p.buyShip(2, 2) && p.berths[2].role == Role::Escort && p.berths[3].role == Role::Miner);
}

static void pricing(campaign::Faction faction) {
    using namespace campaign;
    const int count = craftCountFor(faction);
    assert(count == (faction == Faction::Outcasts ? 4 : 3));
    for (int i = 0; i < count; ++i) {
        Profile p;
        p.faction = faction;
        const auto& craft = craftFor(faction, i);
        if (faction == Faction::Outcasts) {
            const int prices[] = {250, 175, 325, 400}, scrap[] = {140, 100, 200, 240};
            assert(craft.price == prices[i] && craft.scrapPrice == scrap[i]);
        } else {
            assert(craft.price == (i == 0 ? 250 : i == 1 ? 200 : 400));
            assert(craft.scrapPrice == (i == 0 ? 220 : i == 1 ? 160 : 320));
        }
        auto reject = [&](int berth, int model) {
            const Profile before = p;
            assert(!p.buyShip(berth, model));
            checkSame(p, before);
        };
        p.credits = craft.price - 1;
        p.scrap = craft.scrapPrice;
        p.stone = 100; // Veilstone cannot substitute for scrap.
        reject(2, i);
        ++p.credits;
        --p.scrap;
        reject(2, i);
        ++p.scrap;
        reject(-1, i);
        reject(berthCount, i);
        reject(0, i);
        reject(1, i);
        reject(2, -1);
        reject(2, count);
        assert(p.buyShip(2, i) && !p.credits && !p.scrap && p.stone == 100);
        assert(p.berths[2].craft == i && p.berths[2].pilot == vacant);
        Flight f;
        assert(p.launch(f, p.home, 0, 73));
        assert(f.wings.size() == 1 && f.wings[0].berth == 1);
        assert(p.assign(2, 0));
        assert(p.launch(f, p.home, 0, 73));
        assert(f.wings.size() == 1 && f.wings[0].pilotId == 0);
        assert(f.wings[0].berth == 2 && f.wings[0].craft == i && f.wings[0].ship.hp == craft.hull);
    }
}

static void rosterTransactions(const char* path, campaign::Faction faction) {
    using namespace campaign;
    pricing(faction);
    Profile p;
    p.legacyHangar=true; // Exercise the entire pre-expansion roster.
    p.faction = faction;
    p.home = 0; // Scripted sorties in the Shallows.
    p.map.restoreMotherships(p.home);
    assert(p.leadBerth() == 0 && p.escorts().size() == 1 && p.pilotBerth(0) == 1);
    assert(p.berths[2].craft == vacant && p.berths[3].craft == vacant);
    assert(!p.buyShip(2, 2) && !p.recruit(1));
    p.credits = 2000;
    p.scrap = 1000;
    p.stone = 10;
    const Profile before = p;
    assert(!p.recruit(-1) && !p.recruit(pilotCount) && !p.recruit(0));
    assert(!p.assign(1, commander) && !p.assign(1, 1) && !p.assign(0, vacant));
    assert(!p.assign(berthCount, 0) && !p.assign(1, pilotCount) && !p.assign(1, -3));
    assert(!p.assign(0, 0) && !p.assign(2, 0)); // Neither the lead nor an empty berth can take a pilot.
    checkSame(p, before);

    const int heavy = craftCountFor(faction) - 1;
    assert(p.buyShip(2, heavy) && p.buyShip(3, heavy)); // Same model, distinct berths.
    assert(!p.assign(2, 1) && !p.buyShip(2, 0) && p.stone == 10 && p.credits == 1200);
    assert(p.scrap == 1000 - 2*craftFor(faction,heavy).scrapPrice);
    assert(p.recruit(1) && p.recruit(2) && !p.recruit(2) && p.credits == 750);
    assert(!p.assign(0, 1) && p.assign(2, 1) && p.assign(3, 2));
    assert(p.assign(1, 1) && p.pilotBerth(0) == 2 && p.pilotBerth(1) == 1);
    assert(p.assign(1, vacant) && p.pilotBerth(1) == vacant && p.escorts().size() == 2);
    assert(p.assign(1, 1) && !p.assign(1, 1));

    Flight f;
    assert(p.launch(f, 0, 0, 73));
    assert(f.liveWings() == 3 && f.wings[0].training == pilotFor(faction, 1).level);
    f.extracted = true;
    p.settle(f);
    for (const auto& pilot : p.pilots) assert(pilot.wins == 1);
    Profile restored;
    assert(p.save(path) && restored.load(path)); // Three pilot victories for one completed sortie.
    checkSame(restored, p);

    nextFlight(p, f, 0, 74);
    f.extracted = true;
    f.wings[1].ship.hp = f.wings[2].ship.hp = 0;
    f.wings[1].rescued = true;
    p.settle(f);
    assert(p.pilots[0].wins == 2 && !p.pilots[0].recovering && p.pilotBerth(0) == vacant);
    assert(p.pilots[1].wins == 2 && p.pilotLevel(1) == 2 && p.pilotBerth(1) == 1);
    assert(p.pilots[2].wins == 1 && p.pilots[2].recovering && p.missingPilot() == 2);
    assert(p.berths[2].craft == vacant && p.berths[3].craft == vacant && p.escorts().size() == 1);
    assert(p.save(path) && restored.load(path));
    checkSame(restored, p);
    const int credits = p.credits;
    assert(!restored.retrieve(1) && restored.retrieve(2));
    assert(restored.credits == credits - 100 && restored.missingPilot() == vacant);

    // An uncrewed purchase stays in the Hangar through a sortie and abort.
    assert(p.buyShip(2, 0) && !p.assign(2, 2));
    nextFlight(p, f, 1, 75);
    assert(f.liveWings() == 1 && f.wings[0].berth == 1);
    p.settle(f, true);
    assert(p.missingPilot() == 2 && p.berths[2].craft == 0 && p.berths[2].pilot == vacant && p.completed() == 2);
    assert(p.berths[1].craft == 1 && p.leadBerth() == 0 && p.credits == credits - craftFor(faction, 0).price);
    nextFlight(p, f, 2, 76);
    assert(f.liveWings() == 1);
    p.settle(f);
    assert(p.missingPilot() == vacant && p.pilots[1].wins == 2);
    assert(p.save(path) && restored.load(path));
    checkSame(restored, p);
}

static void outcastFleet(const char* path) {
    using namespace campaign;
    Profile p;
    p.faction = Faction::Outcasts;
    p.startMap(29);
    assert(p.berthLimit() == 4 && !p.researched(Tech::Drills));
    p.scrap = jackdaw.scrapPrice + rook.scrapPrice;
    p.credits = 2000;
    p.stone = 8;
    assert(p.buyShip(2, 2) && p.buyShip(3, 3));
    assert(p.recruit(1) && p.recruit(2) && p.assign(2, 1) && p.assign(3, 2));
    for (bool swapped : {false, true}) {
        p.chooseStarter(swapped);
        Profile restored;
        assert(p.save(path) && restored.load(path));
        checkSame(p, restored);
        assert(restored.leadCraft().id == (swapped ? shrike.id : magpie.id));
        const Target first = p.map.opening();
        Flight f;
        assert(restored.launch(f, first.region, first.area, 7) && f.liveWings() == 3);
        assert(f.factionId() == Faction::Outcasts && f.opponent() != f.factionId());
        assert(craftFor(f.factionId(), f.wings[1].craft).id == jackdaw.id);
        assert(craftFor(f.factionId(), f.wings[2].craft).id == rook.id);
        f.salvaged = 2;
        f.scrap = 120;
        for (bool abort : {false, true}) {
            Profile failed = restored;
            failed.settle(f, abort);
            assert(failed.credits == p.credits && !failed.scrap && !failed.recoveredWrecks);
        }
        f.extracted = true;
        Profile full = restored;
        full.scrap = 999'999'999;
        full.settle(f);
        assert(full.scrap == 1'000'000'000);
        restored.settle(f);
        assert(restored.credits == p.credits + f.operation.credits + 2 * wreckCredits);
        assert(restored.scrap == 120 && restored.factionProgress() == 2);
        assert(restored.settle(f).actor == Side::Neutral && restored.scrap == 120);
        assert(restored.upgrade(0, System::Hull));
        assert(restored.scrap == 20 && restored.factionProgress() == 2);
        Profile fitted;
        assert(restored.save(path) && fitted.load(path));
        checkSame(fitted, restored);
    }
    // A fourth model cannot leak into the three-ship rosters.
    for (auto faction : {Faction::Relay, Faction::Foundry}) {
        p.faction = faction;
        assert(!p.save(path));
    }
}

static void corruptRoster(const char* path) {
    const std::string header = "campaign-4 relay 300 0 0 0 0 1 1 0 0 0 ";
    const std::string berths = "1 0 -2 1 0 -1 -1 -1 -1 ";
    const std::string pilots = "1 1 0 0 0 0 0 0 0";
    Profile original;
    original.credits = 127;
    Profile p = original;
    for (const auto& invalid : {
        berths + pilots + " extra", berths + "1 1 0", // Trailing or truncated fields.
        "1 0 -2 1 0 2 0 -1 -1 " + pilots, // Same pilot in multiple ships.
        "1 0 -2 1 0 2 2 -1 -1 " + pilots, // Unhired pilot.
        "1 0 -2 1 0 2 -2 -1 -1 " + pilots, // Multiple commanders.
        "1 0 -1 1 0 -1 -1 -1 -1 " + pilots, // No commander.
        "1 0 -2 -1 0 -1 -1 -1 -1 " + pilots, // Missing ship.
        "1 0 -2 3 0 -1 -1 -1 -1 " + pilots, // Unknown model.
        "0 0 -2 1 0 -1 -1 -1 -1 " + pilots, // Commander as wing.
        "4 0 -2 1 0 -1 -1 -1 -1 " + pilots, // Out-of-bounds wing.
        berths + "1 1 0 1 1 0 0 0 0", // More pilot wins than successful sorties.
        berths + "1 1 0 0 0 1 0 0 0", // Recovery on an unhired pilot.
        berths + "1 1 0 2 0 0 0 0 0"}) {
        std::ofstream(path) << header << invalid;
        assert(!p.load(path));
        checkSame(original, p);
    }
    std::ofstream(path) << header << berths << pilots;
    Profile invalid = original;
    invalid.berths[1].pilot = campaign::commander;
    assert(!invalid.save(path)); // Do not replace an existing valid save.
    assert(p.load(path) && p.credits == 300 && p.pilots[0].wins == 1);
    assert(p.wins[campaign::mineContract] == 0); // Campaign 4 predates the mine.
    const std::string rolesHeader = "campaign-7 relay 300 0 0 0 0 1 1 0 0 0 0 ";
    for (const char* invalidBerths : {
        "0 -2 1 1 0 0 -1 -1 0 -1 -1 0 ", // Wing on the lead.
        "0 -2 0 1 0 1 2 -1 1 -1 -1 0 ", // Two wings.
        "0 -2 0 1 0 1 -1 -1 2 -1 -1 0 ", // Miner on an empty berth.
        "0 -2 0 1 0 3 -1 -1 0 -1 -1 0 "}) { // Unknown role.
        const Profile before = p;
        std::ofstream(path) << rolesHeader << invalidBerths << pilots;
        assert(!p.load(path));
        checkSame(p, before);
    }
    const std::string upgraded = "campaign-8 relay 300 0 0 1 1 0 0 0 0 "
                                 "0 -2 0 3 2 1 0 0 1 0 1 0 0 0 1 2 -1 -1 0 0 0 0 0 0 ";
    for (const char* lastBerth : {
        "2 -1 0 0 0 0 0 ",    // Truncated.
        "2 -1 0 0 0 0 0 5 ",  // Above the Relay radar level cap.
        "2 -1 0 0 0 -1 0 0 ", // Negative engine level.
        "-1 -1 0 1 0 0 0 0 "}) { // Equipment on an empty berth.
        const Profile before = p;
        std::ofstream(path) << upgraded << lastBerth << pilots;
        assert(!p.load(path));
        checkSame(p, before);
    }
    std::ofstream(path) << upgraded << "2 -1 0 0 0 0 0 0 " << pilots;
    assert(p.load(path) && p.leadUpgrades().engine == 1 && p.berths[1].upgrades.radar == 2);
    invalid = p;
    invalid.berths[1].upgrades.bombs = 4;
    assert(!invalid.save(path));
    invalid = p;
    invalid.berths[2].upgrades.engine = 1;
    assert(!invalid.save(path));
    assert(invalid.load(path));
    checkSame(p, invalid);
}

static void mineSettlement(const char* path) {
    using namespace campaign;
    Profile p;
    p.map.regions[0].areas.fill(Side::Friendly);
    Flight flight;
    p.launch(flight, 0, mineContract, 73);
    flight.progress = flight.goal = mine::shipments;
    flight.aether = mine::reward;
    flight.wings[0].ship.hp = 25;
    p.settle(flight, true);
    assert(p.sorties == 1 && !p.completed() && !p.credits && !p.aether);
    nextFlight(p, flight, mineContract, 74);
    assert(flight.mineMission());
    flight.progress = flight.goal;
    flight.aether = mine::reward;
    flight.extracted = true;
    p.settle(flight);
    assert(p.credits == 600 + p.holdings().credits() && p.aether == 500 + p.holdings().aether() && p.sorties == 2);
    assert(p.wins[mineContract] == 1 && p.completed() == 1 && p.pilots[0].wins == 1);
    Profile loaded;
    assert(p.save(path) && loaded.load(path));
    checkSame(loaded, p);
    for (int invalid : {-1, 3}) {
        loaded.wins[mineContract] = invalid;
        assert(!loaded.save(path));
    }
    assert(loaded.load(path));
    checkSame(loaded, p);
}

static void campaignSlots() {
    using namespace campaign;
    Profile p;
    for (int i = 0; i < slotCount; ++i) assert(loadSlot(i, p) == SlotState::Empty);
    for (int i : {-1,slotCount}) {
        assert(loadSlot(i, p) == SlotState::Unreadable);
        assert(!saveSlot(i, p));
        assert(!slotRevision(i) && !deleteSlot(i, 1));
    }

    const char* legacy = "relay-1 600 21 7 0 1 2 0 2 0 1 1";
    std::ofstream("relay_save.txt") << legacy;
    assert(loadSlot(0, p) == SlotState::Occupied);
    assert(!std::filesystem::exists("campaign_1.txt"));
    assert(p.aether == 1750 && !p.female && p.berths[0].craft == 0);
    assert(p.faction == Faction::Relay && p.credits == 600 && p.leadUpgrades().weapon == 1 && p.completed() == 2);
    p.scrap = 100;
    assert(p.upgrade(0, System::Hull) && saveSlot(0, p));
    std::string original;
    std::getline(std::ifstream("relay_save.txt"), original);
    assert(original == legacy);

    Profile slots[slotCount];
    slots[0] = p;
    for (int i = 1; i < slotCount; ++i) {
        slots[i].faction = static_cast<Faction>(i % playableFactionCount);
        slots[i].credits = i*100;
        slots[i].female = i%2 != 0;
        slots[i].map.regions[i].areas[i] = Side::Friendly;
        slots[i].chooseStarter(i >= 3);
        assert(saveSlot(i, slots[i]));
    }
    assert(!saveSlot(1, slots[0]));
    for (int i = 0; i < slotCount; ++i) {
        assert(loadSlot(i, p) == SlotState::Occupied);
        checkSame(p, slots[i]);
    }

    slots[0].female = true;
    assert(saveSlot(0, slots[0]));
    Profile changedLead = slots[0];
    changedLead.chooseStarter(true);
    assert(!saveSlot(0, changedLead));
    changedLead = slots[0];
    std::swap(changedLead.berths[0], changedLead.berths[1]);
    assert(!saveSlot(0, changedLead));
    for (int i = 0; i < slotCount; ++i) {
        assert(loadSlot(i, p) == SlotState::Occupied);
        checkSame(p, slots[i]);
    }

    // Never fall back to an older save or overwrite an unreadable new slot.
    std::ofstream("campaign_1.txt") << "campaign-1 unknown 1 1 1 0 0 0 0 0 0 0 0";
    assert(loadSlot(0, p) == SlotState::Unreadable);
    checkSame(p, slots[slotCount-1]);
    assert(!saveSlot(0, slots[0]));
    assert(loadSlot(0, p) == SlotState::Unreadable);

    // An explicitly deleted damaged save cannot reveal the old import.
    const auto damaged=slotRevision(0);
    assert(damaged && !deleteSlot(1,damaged) && !deleteSlot(0,0));
    std::ofstream("campaign_1.txt.tmp") << "unfinished write";
    assert(deleteSlot(0,damaged));
    assert(!std::filesystem::exists("campaign_1.txt.tmp"));
    assert(!slotRevision(0) && !deleteSlot(0,damaged));
    assert(loadSlot(0,p)==SlotState::Empty);
    assert(loadSlot(1,p)==SlotState::Occupied);
    checkSame(p,slots[1]);
    assert(saveSlot(0,slots[1]) && loadSlot(0,p)==SlotState::Occupied);
    checkSame(p,slots[1]);
    assert(deleteSlot(0,slotRevision(0)) && loadSlot(0,p)==SlotState::Empty);

    // Start again with only the original file. Dismissing the import
    // leaves its bytes untouched and the freed slot reusable.
    assert(std::filesystem::remove(savePaths::legacyDismissed));
    assert(loadSlot(0,p)==SlotState::Occupied && p.credits==600);
    assert(deleteSlot(0,slotRevision(0)) && loadSlot(0,p)==SlotState::Empty);
    std::getline(std::ifstream(savePaths::legacy),original);
    assert(original==legacy);

    // Never remove a directory at either a save or a temporary file path.
    assert(std::filesystem::create_directory("campaign_1.txt"));
    assert(!slotRevision(0) && !deleteSlot(0,1));
    assert(std::filesystem::is_directory("campaign_1.txt"));
    assert(std::filesystem::create_directory("campaign_2.txt.tmp"));
    assert(!deleteSlot(1,slotRevision(1)));
    assert(std::filesystem::is_directory("campaign_2.txt.tmp"));
    assert(loadSlot(1,p)==SlotState::Occupied);
}

int main() {
    const char* dir = "campaign-profile-test.tmp";
    if (!std::filesystem::create_directory(dir)) return 1;
    const std::string filename = std::string(dir) + "/profile";
    const char* path = filename.c_str();

    Profile p;
    assert(p.load(path));
    checkSame(p, Profile{});
    // Keep the introductory payout fixture independent of the seeded map.
    p.map.regions[0].areas.fill(campaign::Side::Friendly);
    Flight f;
    int earned = 0, supply = 0;
    int expectedWins[campaign::contractCount]{};
    for (int i = 0; i < 8; ++i) {
        const int before=p.map.rounds;
        nextFlight(p, f, i % 3, 73+i);
        if (i < 3) assert(f.mission == i % 3 && f.operation.credits == campaign::contracts[i].credits);
        ++expectedWins[f.mission];
        earned += f.operation.credits; // A rival foothold can raise later payouts.
        f.extracted = true;
        f.wings[0].ship.hp = 1;
        f.stone = 2;
        f.scrap = 40;
        f.aether = 900;
        p.settle(f);
        if (p.map.rounds!=before) {
            earned+=p.holdings().credits();
            supply+=p.holdings().aether();
        }
        assert(p.pilotLevel(0) == (i < 6 ? (i + 1)/2 : 3));
    }
    assert(p.sorties == 8 && p.completed() == 8 && p.pilots[0].wins == 8);
    for (int mission = 0; mission < campaign::contractCount; ++mission)
        assert(p.wins[mission] == expectedWins[mission]);
    assert(p.credits == earned && p.stone == 16 && p.scrap == 320 && p.aether == 7200+supply);
    assert(p.upgrade(0, System::Hull) && p.upgrade(0, System::Weapon));
    assert(p.save(path));

    const int prior=p.map.rounds;
    nextFlight(p, f, 0, 81);
    if (p.map.rounds!=prior) {
        earned+=p.holdings().credits();
        supply+=p.holdings().aether();
    }
    f.stone = 2;
    f.aether = 900;
    f.scrap = 260;
    f.failed = true;
    // Returning early with both ships intact forfeits the unbanked cargo,
    // mission pay and win. The current turn still ends.
    Profile early = p;
    f.player.hp = 100;
    early.settle(f);
    Profile expectedEarly = p;
    expectedEarly.map.resolve(f.operation, false);
    ++expectedEarly.sorties;
    if (expectedEarly.map.rounds!=p.map.rounds) {
        earned+=expectedEarly.holdings().credits();
        supply+=expectedEarly.holdings().aether();
        expectedEarly.credits+=expectedEarly.holdings().credits();
        expectedEarly.aether+=expectedEarly.holdings().aether();
    }
    checkSame(early, expectedEarly);

    f.player.hp = 0;
    f.wings[0].ship.hp = 0;
    p.settle(f);
    assert(p.pilots[0].recovering && p.sorties == 9 && p.completed() == 8);
    assert(p.berths[1].craft == campaign::vacant && p.escorts().empty() && p.leadBerth() == 0);
    assert(p.credits == earned - 400 && p.stone == 15 && p.scrap == 120 && p.aether == 6950+supply);
    assert(p.save(path)); // Replace an existing save.
    Profile restored;
    assert(restored.load(path));
    checkSame(restored, p);

    // One solo assignment clears recovery, even without a successful extraction.
    nextFlight(restored, f, 1, 82);
    restored.settle(f, true);
    assert(restored.pilots[0].recovering);
    nextFlight(restored, f, 1, 83);
    restored.settle(f);
    assert(!restored.pilots[0].recovering && restored.sorties == 11 && restored.pilots[0].wins == 8);
    restored = p;
    restored.credits = 99;
    assert(!restored.retrieve(restored.missingPilot()) && restored.pilots[0].recovering && restored.credits == 99);
    restored.credits = 100;
    assert(restored.retrieve(restored.missingPilot()) && !restored.pilots[0].recovering && restored.credits == 0);

    assert(restored.escorts().empty()); // Retrieving a pilot does not replace a lost hull.

    migration(path);
    regionalSaves(path);
    scrapSaves(path);
    for (int i = 0; i < campaign::playableFactionCount; ++i) {
        const auto faction = static_cast<campaign::Faction>(i);
        extraction(faction);
        marketplace(path, faction);
        upgrades(path, faction);
        moduleOwnership(path, faction);
        manufacturing(path, faction);
        reactorLoadouts(path, faction);
        turnSaves(path, faction);
        independentShips(path, faction);
        roleSelection(path, faction);
        rosterTransactions(path, faction);
    }
    outcastFleet(path);
    corruptRoster(path);
    mineSettlement(path);
    const Profile expected = restored;
    for (const char* bad : {
          "", "relay-1 12", "relay-2 0 0 0 0 0 0 0 0 0 0 0",
          "campaign-3 relay 0 0 0 0 0 0 0 0 0 0 0",
          "campaign-3 relay 0 0 0 0 0 0 0 0 0 0 0 1",
          "campaign-3 relay 0 0 0 0 0 0 0 0 0 0 0 2 1",
          "campaign-3 relay 0 0 0 0 0 0 0 0 0 0 0 0 -1",
          "campaign-3 relay 0 0 0 0 0 0 0 0 0 0 0 1 0 extra",
          "campaign-2 relay 0 0 0 0 0 0 0 0 0 0 0 1 0",
          "campaign-2 relay 0 1000000001 0 0 0 0 0 0 0 0 0",
          "campaign-1 relay 0 -1 0 0 0 0 0 0 0 0 0",
          "relay-1 -1 0 0 0 0 0 0 0 0 0 0", "relay-1 0 0 0 4 0 0 0 0 0 0 0",
          "relay-1 0 0 0 0 0 0 0 1 1 1 0", "relay-1 0 0 0 0 0 2 0 1 1 0 0",
          "relay-1 0 0 0 0 0 0 0 0 0 0 0 extra"}) {
        std::ofstream(path) << bad;
        assert(!restored.load(path));
        checkSame(restored, expected);
    }
    std::filesystem::remove(path);
    // Isolate the fixed campaign filenames even when run from the game directory.
    const auto original = std::filesystem::current_path();
    std::filesystem::current_path(dir);
    campaignSlots();
    std::filesystem::current_path(original);
    std::filesystem::remove_all(dir);
}
