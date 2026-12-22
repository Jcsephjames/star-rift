#include "campaignProfile.hpp"
#include "savePaths.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <random>
#include <string>

namespace campaign {
namespace {
constexpr int maxStock = Inventory::limit;
constexpr int chartSizes[] = {3, 5, 7, regionCount};
static_assert(std::size(chartSizes) == tiersPerBranch + 1);
int cappedStock(long long amount) {
    return static_cast<int>(std::min<long long>(maxStock, amount));
}
bool validBerth(int index) { return index >= 0 && index < berthCount; }
bool validPilot(int index) { return index >= 0 && index < pilotCount; }
bool validRole(Role role) {
    return role == Role::Escort || role == Role::Wing || role == Role::Miner;
}

bool canAfford(const Profile& p, const UpgradePrice& cost) {
    return p.credits >= cost.credits && p.stone >= cost.stone &&
           p.aether >= cost.aether && p.scrap >= cost.scrap;
}

void pay(Profile& p, const UpgradePrice& cost) {
    p.credits -= cost.credits;
    p.stone -= cost.stone;
    p.aether -= cost.aether;
    p.scrap -= cost.scrap;
}

// Count installed copies too, so there is always room to return them to stores.
long long ownedModules(const Profile& p, Module module) {
    long long count = p.inventory[module];
    for (const auto& bay : p.berths) count += bay.loadout.count(module);
    return count;
}

// Catch a mistyped catalogue key before shipping an unreachable design.
constexpr bool validBlueprints() {
    for (const auto& item : modules) {
        if (!item.blueprintId) continue;
        bool found=false;
        for (int i=0;i<playableFactionCount;++i)
            if (blueprintResearch(Faction(i),item.blueprintId)!=Tech::Count) found=true;
        if (!found) return false;
    }
    return true;
}
static_assert(validBlueprints());

FitResult checkFit(const Profile& p, int berth, Module module, int slot=firstFreeSlot) {
    if (!validBerth(berth) || !validModule(module)) return FitResult::Invalid;
    const auto& bay = p.berths[berth];
    if (bay.craft < 0 || bay.craft >= craftCountFor(p.faction)) return FitResult::Invalid;
    return validateFit(craftFor(p.faction,bay.craft),bay.upgrades,bay.loadout,module,slot);
}

}

#include "researchLogic.inl"

Holdings Profile::holdings(int region) const {
    Holdings result;
    for (int r=0; r<regionCount; ++r) {
        if (region!=-1 && region!=r) continue;
        for (int a=0; a<areasPerRegion; ++a)
            if (map.regions[r].areas[a]==Side::Friendly)
                ++result.sites[int(facilityAt(r,a))];
    }
    return result;
}

int Profile::researchBonus() const {
    return int(hasAbility(ResearchAbility::MothershipLab)) + (holdings().count(Facility::Lab)>0);
}

int Profile::defenceBonus(int region) const {
    return holdings(region).count(Facility::Outpost) + bonus(ResearchBonus::Garrison);
}

Operation Profile::operation(int region, int area) const {
    auto op=map.operation(region,area,secondOpponent());
    if (facilityAt(op.region,op.area)==Facility::Comms) {
        op.retrieval=true;
        op.credits+=salvageRun.credits-contracts[0].credits;
        op.difficulty=std::min(maxDifficulty,op.difficulty+1);
    }
    if (op.defence) op.defenders=std::max(1,op.defenders-defenceBonus(op.region));
    return op;
}

void Profile::finishRound(int previous) {
    if (map.rounds==previous) return;
    const auto held=holdings();
    credits=cappedStock(credits+held.credits());
    aether=cappedStock(aether+held.aether());
    advanceResearch();
}

TurnResult Profile::advanceAI() {
    const int previous=map.rounds;
    const auto result=map.advanceAI(opponent(),secondOpponent());
    finishRound(previous);
    return result;
}

int Profile::squadronChance() const {
    if (!map.defending()) return 0;
    const auto available=escorts();
    if (available.empty()) return 0;
    const auto target=map.pending;
    const auto op=operation(target.region,target.area);
    int chance=48-5*op.defenders+5*defenceBonus(target.region)+bonus(ResearchBonus::DispatchChance)
        +5*holdings(target.region).count(Facility::Rescue);
    for (const auto& wing:available) {
        chance+=12+3*wing.training+wing.upgrades.hull+wing.upgrades.weapon;
        chance+=wing.loadout.defenceBonus();
    }
    return std::clamp(chance,15,95);
}

TurnResult Profile::respond(bool sendSquadron) {
    if (!map.defending()) return {};
    const Target target=map.pending;
    const int chance=squadronChance();
    if (sendSquadron && !chance) return {};
    // Save/reload cannot reroll a dispatch. No personal mission rewards apply.
    const int previous=map.rounds;
    std::mt19937 rng((unsigned(previous)*regionCount+target.region)*areasPerRegion
                     +target.area+1009u*int(map.phase));
    const bool held=sendSquadron && std::uniform_int_distribution<int>(0,99)(rng)<chance;
    auto result=map.resolve(operation(target.region,target.area),held);
    if (result.actor==Side::Neutral) return result;
    if (sendSquadron && !held) {
        const auto available=escorts();
        const auto& lost=available[std::uniform_int_distribution<int>(0,int(available.size())-1)(rng)];
        berths[lost.berth]={};
        pilots[lost.pilotId].recovering=true;
    }
    finishRound(previous);
    return result;
}

int Profile::factionProgress() const {
    if (faction==Faction::Outcasts) return recoveredWrecks;
    return holdings().count(faction==Faction::Relay ? Facility::Rescue : Facility::Mine);
}

bool Profile::assaultReady() const {
    const int held=map.count(Side::Friendly);
    return map.phase==Side::Friendly && !map.defending() && !map.won() &&
        (held>=assaultRegions || (held>=assaultMinRegions && factionProgress()>=factionGoal()));
}

Side Profile::leadingRival() const {
    auto strength=[&](Side side) {
        int total=map.count(side)*(regionCount*areasPerRegion+1);
        for (const auto& region:map.regions) total+=region.count(side);
        return total;
    };
    return strength(Side::Outcasts)>strength(Side::Enemy) ? Side::Outcasts : Side::Enemy;
}

Operation Profile::finalOperation() const {
    const Side rival=leadingRival();
    const int region=map.mothership(rival);
    const auto& sites=map.regions[region].areas;
    const auto it=std::find(sites.begin(),sites.end(),rival);
    const int area=it==sites.end() ? 0 : int(it-sites.begin());
    return {region,area,2,lastStand.difficulty,lastStand.credits,
            std::clamp(map.regions[region].strength(rival),2,4),false,
            rival==Side::Outcasts,false,map.rounds,true};
}

bool Profile::launchFinale(Flight& flight, unsigned seed) const {
    if (!assaultReady()) return false;
    startFlight(flight,finalOperation(),seed);
    return true;
}

void Profile::startFlight(Flight& flight, const Operation& op, unsigned seed) const {
    const auto& lead=berths[leadBerth()];
    flight.start(op.mission,seed,lead.upgrades,faction,lead.craft,escorts(),op,lead.loadout);
    flight.salvageRate+=bonus(ResearchBonus::WreckCredits);
}

int Profile::shipCost(int craft) const {
    if (craft<0 || craft>=craftCountFor(faction)) return 0;
    const int discount=holdings().shipDiscount()+bonus(ResearchBonus::ShipDiscount);
    return (craftFor(faction,craft).price*(100-discount)+99)/100;
}

bool Profile::takeCommand(int berth) {
    if (map.phase!=Side::Friendly || !validBerth(berth) || berths[berth].craft==vacant) return false;
    const int lead=leadBerth();
    if (lead==berth || !validBerth(lead)) return false;
    // Hulls and all installed systems stay in their berths. The former lead
    // assumes the other ship's duty, even if it now has no pilot.
    std::swap(berths[lead].pilot,berths[berth].pilot);
    std::swap(berths[lead].role,berths[berth].role);
    return true;
}

int Profile::chartSize() const {
    return chartSizes[researchTiers[branchOf(Tech::Beacons)]];
}

int Profile::chartTier(int region) const {
    static_assert(std::size(regionCentres) == regionCount);
    if (region < 0 || region >= regionCount || home < 0 || home >= regionCount) return -1;
    auto distanceSquared = [&](int i) {
        const int dx = regionCentres[i].x - regionCentres[home].x;
        const int dy = regionCentres[i].y - regionCentres[home].y;
        return dx*dx + dy*dy;
    };
    const int distance = distanceSquared(region);
    int rank = 0;
    for (int i = 0; i < regionCount; ++i) {
        const int other = distanceSquared(i);
        if (other < distance || (other == distance && i < region)) ++rank;
    }
    for (int tier = 0; tier < tiersPerBranch; ++tier)
        if (rank < chartSizes[tier]) return tier;
    return tiersPerBranch;
}

bool Profile::charted(int region) const {
    const int tier = chartTier(region);
    return tier >= 0 && (tier <= researchTiers[branchOf(Tech::Beacons)] ||
           map.pending.region == region || map.regions[region].count(Side::Friendly) > 0);
}

void Profile::chooseStarter(bool swapped) {
    berths[0].craft = swapped ? 1 : 0;
    berths[1].craft = swapped ? 0 : 1;
}

int Profile::pilotBerth(int pilot) const {
    if (pilot != commander && !validPilot(pilot)) return vacant;
    for (int i = 0; i < berthCount; ++i)
        if (berths[i].pilot == pilot) return i;
    return vacant;
}

int Profile::pilotLevel(int pilot) const {
    if (!validPilot(pilot)) return 0;
    // Recruitment previews show the grade this pilot would fly with.
    return std::min(3, pilotFor(faction, pilot).level + pilots[pilot].wins/2 + bonus(ResearchBonus::PilotGrade));
}

std::vector<Escort> Profile::escorts() const {
    std::vector<Escort> result;
    result.reserve(berthCount - 1);
    for (int i = 0; i < berthCount; ++i) {
        const auto& bay = berths[i];
        if (bay.craft == vacant || !validPilot(bay.pilot)) continue;
        if (pilots[bay.pilot].recovering) continue;
        result.push_back({{}, i, bay.craft, bay.pilot, pilotLevel(bay.pilot)});
        result.back().role = bay.role;
        result.back().upgrades = bay.upgrades;
        result.back().loadout = bay.loadout;
    }
    return result;
}

MarketQuote Profile::marketQuote(int good, Trade side) const {
    if (good < 0 || good >= marketGoodCount) return {};
    const auto& offer = marketGoods[good];
    const int held = this->*offer.stock;
    if (credits < 0 || credits > maxStock || held < 0 || held > maxStock) return {};
    const int stations = holdings().count(Facility::Trading);
    const int price = offer.price(side, stations);
    if (price <= 0) return {};
    // Limit both sides before multiplying, so a trade never loses cargo or pay to the cap.
    const int limit = side == Trade::Buy ? std::min(credits / price, (maxStock - held) / offer.units)
                                         : std::min(held / offer.units, (maxStock - credits) / price);
    return {stations, price, limit};
}

bool Profile::trade(int good, Trade side, int lots) {
    const auto quote = marketQuote(good, side);
    if (lots <= 0 || lots > quote.maxLots) return false;
    const auto& offer = marketGoods[good];
    int& held = this->*offer.stock;
    if (side == Trade::Buy) {
        credits -= lots * quote.price;
        held += lots * offer.units;
    } else {
        held -= lots * offer.units;
        credits += lots * quote.price;
    }
    return true;
}

bool Profile::buyShip(int berth, int craft) {
    if (!validBerth(berth) || berth>=berthLimit() || berths[berth].craft != vacant ||
        craft < 0 || craft >= craftCountFor(faction)) return false;
    const auto& model = craftFor(faction, craft);
    const int price=shipCost(craft);
    if (credits < price || scrap < model.scrapPrice) return false;
    credits -= price;
    scrap -= model.scrapPrice;
    berths[berth] = {craft, vacant};
    return true;
}

bool Profile::upgrade(int berth, System system) {
    if (!validBerth(berth) || berths[berth].craft == vacant ||
        system < System::Hull || system >= System::Count) return false;
    auto& upgrades = berths[berth].upgrades;
    const auto price = upgradePrice(faction, system, upgrades.level(system));
    if (!canAfford(*this,price) || !upgrades.improve(faction, system)) return false;
    pay(*this,price);
    return true;
}

FitResult Profile::manufactureAction(Module module) const {
    if (!validModule(module)) return FitResult::Invalid;
    const auto& design=moduleDef(module);
    if (design.blueprintId && !knowsBlueprint(design.blueprintId)) return FitResult::Locked;
    if (ownedModules(*this,module) >= maxStock) return FitResult::Full;
    return canAfford(*this,design.price) ? FitResult::Ok : FitResult::Unaffordable;
}

bool Profile::manufactureModule(Module module) {
    if (manufactureAction(module)!=FitResult::Ok) return false;
    pay(*this,moduleDef(module).price);
    ++inventory[module];
    return true;
}

FitResult Profile::moduleAction(int berth, Module module, bool buy, int slot) const {
    const FitResult result = checkFit(*this,berth,module,slot);
    if (result != FitResult::Ok) return result;
    if (slot!=firstFreeSlot && inventory[berths[berth].loadout.slots[slot]]>=maxStock)
        return FitResult::Full;
    if (buy) return manufactureAction(module);
    return inventory[module] > 0 ? FitResult::Ok : FitResult::Missing;
}

bool Profile::fitModule(int berth, Module module, bool buy, int slot) {
    if (moduleAction(berth,module,buy,slot) != FitResult::Ok) return false;
    auto& fitted=berths[berth].loadout;
    if (slot==firstFreeSlot) slot=fitted.find(Module::None);
    if (buy) pay(*this,moduleDef(module).price);
    else --inventory[module];
    if (fitted.slots[slot]!=Module::None) ++inventory[fitted.slots[slot]];
    fitted.slots[slot]=module;
    return true;
}

bool Profile::removeModule(int berth, Module module, int slot) {
    if (!validBerth(berth) || !validModule(module) || inventory[module]>=maxStock) return false;
    auto& fitted=berths[berth].loadout;
    if (slot==firstFreeSlot) slot=fitted.find(module);
    if (slot<0 || slot>=equipmentSlotCount || fitted.slots[slot]!=module) return false;
    fitted.slots[slot]=Module::None;
    ++inventory[module];
    return true;
}

bool Profile::transferModule(int from, int to, Module module) {
    if (from == to || !validBerth(from) || checkFit(*this,to,module) != FitResult::Ok ||
        !berths[from].loadout.has(module)) return false;
    auto& source=berths[from].loadout;
    auto& target=berths[to].loadout;
    source.slots[source.find(module)]=Module::None;
    target.slots[target.find(Module::None)]=module;
    return true;
}

bool Profile::setRole(int berth, Role role) {
    if (!validBerth(berth) || !validRole(role)) return false;
    auto& bay = berths[berth];
    if (bay.craft == vacant || bay.pilot == commander || bay.role == role) return false;
    if (role == Role::Wing) {
        for (auto& other : berths)
            if (other.role == Role::Wing) other.role = Role::Escort;
    }
    bay.role = role;
    return true;
}

int Profile::recruitPrice(int pilot) const {
    if (!validPilot(pilot)) return 0;
    const int price = pilotFor(faction, pilot).price;
    return price*(100-bonus(ResearchBonus::RecruitmentDiscount))/100;
}

bool Profile::recruit(int pilot) {
    if (!validPilot(pilot) || pilots[pilot].hired) return false;
    const int price = recruitPrice(pilot);
    if (credits < price) return false;
    credits -= price;
    pilots[pilot].hired = true;
    return true;
}

bool Profile::assign(int berth, int pilot) {
    if (!validBerth(berth) || berths[berth].craft == vacant) return false;
    if (pilot != vacant && (!validPilot(pilot) || !pilots[pilot].hired || pilots[pilot].recovering))
        return false;
    const int previous = pilotBerth(pilot);
    const int occupant = berths[berth].pilot;
    if (occupant == pilot || occupant == commander) return false;

    // Assigned pilots swap berths. A displaced pilot without a new seat stays in reserve.
    if (previous != vacant) berths[previous].pilot = occupant;
    berths[berth].pilot = pilot;
    return true;
}

int Profile::missingPilot() const {
    for (int i = 0; i < pilotCount; ++i)
        if (pilots[i].recovering) return i;
    return vacant;
}

bool Profile::retrieve(int pilot) {
    if (!validPilot(pilot) || !pilots[pilot].recovering || credits < retrievalPrice()) return false;
    credits -= retrievalPrice();
    pilots[pilot].recovering = false;
    return true;
}

void Profile::bankRaiderHunt(const HuntResult& result) {
    credits=cappedStock(static_cast<long long>(credits)+result.credits());
    scrap=cappedStock(static_cast<long long>(scrap)+result.bankedScrap());
}

TurnResult Profile::settle(const Flight& flight, bool aborted) {
    const int previous=map.rounds;
    if (flight.operation.finale && (!assaultReady() ||
        flight.operation.outcasts!=(leadingRival()==Side::Outcasts))) return {};
    const bool won = !aborted && flight.extracted;
    const auto result = map.resolve(flight.operation, won);
    if (result.actor == Side::Neutral) return result;
    ++sorties;
    // A missing pilot sits out one sortie, even if a replacement flies it.
    if (!aborted)
        for (auto& pilot : pilots) pilot.recovering = false;
    bool rebuild=won && flight.salvaged>=salvageLimit && hasAbility(ResearchAbility::RebuildEscort);
    for (const auto& wing : flight.wings) {
        if (!validBerth(wing.berth)) continue;
        auto& bay = berths[wing.berth];
        if (bay.pilot == commander || bay.craft != wing.craft || bay.pilot != wing.pilotId) continue;
        // Recovering a pod saves the pilot, never the destroyed hull.
        const bool destroyed = wing.ship.hp <= 0;
        if (destroyed) {
            bay = {};
            if (rebuild) {
                bay.craft=wing.craft;
                rebuild=false;
            }
        }
        if (!validPilot(wing.pilotId)) continue;
        auto& pilot = pilots[wing.pilotId];
        pilot.recovering = destroyed && !wing.rescued;
        if (won && !pilot.recovering) ++pilot.wins;
    }
    if (!won) {
        finishRound(previous);
        return result;
    }
    ++wins[flight.mission];
    if (flight.operation.retrieval) ++cargoWins;
    const bool captured = !flight.operation.finale && result.actor == Side::Friendly && result.previousSite != Side::Friendly;
    const bool hostile = captured && result.previousSite != Side::Neutral;
    const bool rescue = flight.mission==0 && !flight.operation.retrieval;
    const int sorted=bonus(ResearchBonus::WreckScrap)*flight.salvaged;
    scrap=cappedStock(static_cast<long long>(scrap)+flight.scrap+sorted);
    if (faction==Faction::Outcasts)
        recoveredWrecks=cappedStock(recoveredWrecks+flight.salvaged);
    const int extraCredits=rescue*bonus(ResearchBonus::RescueCredits) + hostile*bonus(ResearchBonus::RaidCredits);
    const int extraOre=hostile*bonus(ResearchBonus::RaidStone) + flight.mineMission()*bonus(ResearchBonus::MineStone);
    const int extraAether=flight.mineMission() ? bonus(ResearchBonus::MineAether) : 0;
    const int salvage = captured ? bonus(ResearchBonus::CaptureCredits) : 0;
    const int sifted = flight.stone > 0 ? bonus(ResearchBonus::SiftedStone) : 0;
    const auto refined = 1LL*flight.aether*bonus(ResearchBonus::RefinePercent)/100;
    credits = cappedStock(static_cast<long long>(credits) + flight.operation.credits + salvage
                          + flight.salvageCredits() + extraCredits);
    stone = cappedStock(static_cast<long long>(stone) + flight.stone + sifted + extraOre);
    aether = cappedStock(static_cast<long long>(aether) + flight.aether + refined + extraAether);
    if (flight.relic) awardRelic(flight.operation);
    finishRound(previous);
    return result;
}

namespace {
// Retain the original three shared rows and faction doctrine in their
// on-disk positions. Campaign 17 appends engineering and specialisations.
constexpr int savedBranches[]{0,1,2,sharedBranches,3,sharedBranches+1};
static_assert(std::size(savedBranches)==researchBranches);

bool validProfile(const Profile& p) {
    if (static_cast<int>(p.faction) < 0 || static_cast<int>(p.faction) >= playableFactionCount) return false;
    if (p.home < 0 || p.home >= regionCount) return false;
    for (int row=0; row<researchBranches; ++row) {
        const int done=p.researchTiers[row];
        if (done<0 || done>tiersPerBranch) return false;
        for (int tier=0; tier<done; ++tier)
            if (!p.prerequisitesMet(techAt(p.faction,row,tier))) return false;
    }
    for (int value : {p.credits, p.aether, p.stone, p.scrap, p.sorties})
        if (value < 0 || value > maxStock) return false;
    if (p.sorties > 2'000'000 || !p.pilots[0].hired) return false;
    for (int count : p.wins) if (count < 0 || count > p.sorties) return false;
    if (p.legacyMoves<0 || p.legacyMoves>2'000'000 || p.recoveredWrecks<0 ||
        p.recoveredWrecks>salvageLimit*p.sorties || p.cargoWins<0 || p.cargoWins>p.wins[0]) return false;
    if (p.project==Tech::Count) {
        if (p.researchRemaining!=0) return false;
    } else if (!p.canResearch(p.project) || p.researchRemaining<1 ||
               p.researchRemaining>researchDuration(p.project)) return false;
    if (p.completedProject!=Tech::Count &&
        (p.project!=Tech::Count || !p.researched(p.completedProject))) return false;
    if (p.completed() > p.sorties || !p.map.valid(p.sorties+p.legacyMoves)) return false;
    if (p.map.finaleWon() && !p.wins[2]) return false;
    if (p.berthLimit()<berthCount && p.berths[berthCount-1].craft!=vacant) return false;

    for (const auto& pilot : p.pilots) {
        if (pilot.wins < 0 || pilot.wins > p.completed() ||
            (!pilot.hired && (pilot.wins || pilot.recovering))) return false;
    }
    bool assigned[pilotCount]{};
    int commanders = 0, wings = 0;
    for (const auto& berth : p.berths) {
        if (berth.craft < vacant || berth.craft >= craftCountFor(p.faction)) return false;
        if (!berth.upgrades.valid(p.faction) || (berth.craft == vacant && !berth.upgrades.empty())) return false;
        if (berth.craft == vacant ? !berth.loadout.empty() :
            !berth.loadout.valid(craftFor(p.faction,berth.craft),berth.upgrades)) return false;
        if (!validRole(berth.role)) return false;
        if ((berth.craft == vacant || berth.pilot == commander) && berth.role != Role::Escort)
            return false;
        if (berth.role == Role::Wing && ++wings > 1) return false;
        if (berth.pilot == vacant) continue;
        if (berth.craft == vacant) return false;
        if (berth.pilot == commander) {
            ++commanders;
            continue;
        }
        if (!validPilot(berth.pilot) || !p.pilots[berth.pilot].hired || assigned[berth.pilot])
            return false;
        assigned[berth.pilot] = true;
    }
    if (!p.inventory.valid()) return false;
    for (int i = 1; i < int(Module::Count); ++i)
        if (ownedModules(p,Module(i)) > maxStock) return false;
    return commanders == 1;
}

bool readFlag(std::istream& file, bool& result) {
    std::string token;
    if (!(file >> token) || (token != "0" && token != "1")) return false;
    result = token == "1";
    return true;
}

// Versions 16–18 used typed sockets and a smaller reactor. Validate against
// those rules before accepting the same items in their original positions.
bool validLegacyEquipment(const Profile& p) {
    for (const auto& bay : p.berths) {
        if (bay.craft==vacant) continue;
        const auto& slots=bay.loadout.slots;
        if ((slots[0]!=Module::None && slots[0]!=Module::Laser) ||
            (slots[1]!=Module::None && slots[1]!=Module::Shield) ||
            (slots[2]!=Module::None && slots[2]!=Module::Tractor &&
             slots[2]!=Module::Mining && slots[2]!=Module::Salvage)) return false;
        const int draw=3*(slots[0]!=Module::None) + 3*(slots[1]!=Module::None) +
                       (slots[2]==Module::None ? 0 : slots[2]==Module::Tractor ? 1 : 2);
        const auto& craft=craftFor(p.faction,bay.craft);
        if (draw>3+int(craft.hullClass())+bay.upgrades.reactor) return false;
    }
    return true;
}

SlotState readProfile(const char* path, Profile& result) {
    if (!savePaths::recover(path)) return SlotState::Unreadable;
    errno = 0;
    std::ifstream file(path);
    if (!file) return errno == ENOENT ? SlotState::Empty : SlotState::Unreadable;
    Profile p;
    std::string version, faction, extra;
    file >> version;
    const bool hasUniversalSlots = version == "campaign-19";
    const bool hasResearchPrompt = hasUniversalSlots || version == "campaign-18";
    const bool hasTrees = hasResearchPrompt || version == "campaign-17";
    const bool hasReactors = hasTrees;
    const bool hasEquipment = hasReactors || version == "campaign-16";
    const bool hasScrap = hasEquipment || version == "campaign-15" || version == "campaign-14";
    const bool hasStrategy = hasScrap || version == "campaign-13";
    const bool hasResearch = hasStrategy || version == "campaign-12";
    p.legacyHangar=!hasStrategy;
    const bool hasTurns = hasResearch || version == "campaign-11";
    const bool hasOutcasts = hasTurns || version == "campaign-10";
    const bool hasMap = hasOutcasts || version == "campaign-9";
    const bool hasUpgrades = hasMap || version == "campaign-8";
    const bool hasRoles = hasUpgrades || version == "campaign-7";
    const bool hasFleet = hasRoles || version == "campaign-6";
    const bool hasMine = hasFleet || version == "campaign-5";
    const bool hasRoster = hasMine || version == "campaign-4";
    if (hasRoster || version == "campaign-3" || version == "campaign-2" || version == "campaign-1") {
        file >> faction;
        int index = 0;
        while (index < playableFactionCount && faction != rosters[index].saveKey) ++index;
        if (index == playableFactionCount) return SlotState::Unreadable;
        p.faction = static_cast<Faction>(index);
    } else if (version != "relay-1") {
        return SlotState::Unreadable;
    }
    ShipUpgrades legacyLead;
    if (!(file >> p.credits >> p.aether >> p.stone) ||
        (!hasUpgrades && !(file >> legacyLead.hull >> legacyLead.weapon)))
        return SlotState::Unreadable;
    // Legacy saves track only the original pilot. Their wins and recovery
    // follow that pilot, independently of the commander's starting ship.
    if (!hasRoster && (!(file >> p.pilots[0].wins) || !readFlag(file, p.pilots[0].recovering)))
        return SlotState::Unreadable;
    if (!(file >> p.sorties >> p.wins[0] >> p.wins[1] >> p.wins[2])) return SlotState::Unreadable;
    if (hasMine && !(file >> p.wins[mineContract])) return SlotState::Unreadable;
    if (hasRoster) {
        int legacyWing = vacant;
        if (!readFlag(file, p.female) || (!hasFleet && !(file >> legacyWing))) return SlotState::Unreadable;
        for (auto& berth : p.berths) {
            if (!(file >> berth.craft >> berth.pilot)) return SlotState::Unreadable;
            int role = static_cast<int>(Role::Escort);
            if (hasRoles && !(file >> role)) return SlotState::Unreadable;
            berth.role = static_cast<Role>(role);
            auto& u = berth.upgrades;
            if (hasUpgrades && !(file >> u.hull >> u.weapon >> u.engine >> u.bombs >> u.radar))
                return SlotState::Unreadable;
        }
        // Honour the old chosen wingman. Saves without a selection use the first occupied escort.
        if (legacyWing != vacant && (!validBerth(legacyWing) || !validPilot(p.berths[legacyWing].pilot)))
            return SlotState::Unreadable;
        if (!hasRoles) {
            if (legacyWing != vacant) p.berths[legacyWing].role = Role::Wing;
            else for (auto& bay : p.berths) {
                if (bay.craft == vacant || bay.pilot == commander) continue;
                bay.role = Role::Wing;
                break;
            }
        }
        for (auto& pilot : p.pilots)
            if (!readFlag(file, pilot.hired) || !(file >> pilot.wins) || !readFlag(file, pilot.recovering))
                return SlotState::Unreadable;
    } else if (version == "campaign-3") {
        bool swapped;
        if (!readFlag(file, p.female) || !readFlag(file, swapped)) return SlotState::Unreadable;
        p.chooseStarter(swapped);
    }
    if (!hasUpgrades) {
        // Before campaign-8 only the commander's ship could be upgraded.
        const int lead = p.leadBerth();
        if (!validBerth(lead)) return SlotState::Unreadable;
        p.berths[lead].upgrades = legacyLead;
    }
    // Preserve pre-map campaign holdings and existing hangar capacity.
    if (!hasMap) p.map.startLegacy(p.secondOpponent());
    if (hasMap) {
        for (auto& region : p.map.regions) {
            std::string areas;
            if (!(file >> region.held >> areas) || areas.size() != region.areas.size())
                return SlotState::Unreadable;
            for (std::size_t i = 0; i < areas.size(); ++i) {
                if (areas[i] < '0' || areas[i] > (hasOutcasts ? '3' : '2')) return SlotState::Unreadable;
                region.areas[i] = static_cast<Side>(areas[i] - '0');
            }
        }
    }
    if (hasTurns) {
        auto& map = p.map;
        int phase;
        if (!(file >> map.rounds >> phase >> map.pending.region >> map.pending.area
                   >> map.lastAction.region >> map.lastAction.area))
            return SlotState::Unreadable;
        map.phase = static_cast<Side>(phase);
    } else {
        // Previous campaigns resolved both computer turns with each sortie.
        p.map.rounds = p.sorties;
    }
    if (hasResearch) {
        if (!(file >> p.home)) return SlotState::Unreadable;
        const int rows=hasTrees ? researchBranches : hasStrategy ? 4 : 3;
        for (int i=0; i<rows; ++i)
            if (!(file >> p.researchTiers[savedBranches[i]])) return SlotState::Unreadable;
    } else if (hasMap) {
        // Regional campaigns already had access to all ten regions.
        p.map.restoreMotherships();
        p.home = p.map.mothership(Side::Friendly);
        p.researchTiers[branchOf(Tech::Network)] = tiersPerBranch;
    }
    if (hasStrategy) {
        int rival, second, destroyed, project;
        if (!(file >> rival >> second >> destroyed) ||
            !(file >> p.legacyMoves >> p.recoveredWrecks >> p.cargoWins) ||
            !readFlag(file,p.legacyHangar) || !(file >> project >> p.researchRemaining))
            return SlotState::Unreadable;
        if (hasScrap && !(file >> p.scrap)) return SlotState::Unreadable;
        if (hasResearchPrompt) {
            int completed;
            if (!readFlag(file,p.firstResearchDismissed) || !(file >> completed) ||
                (completed!=-1 && !validTech(Tech(completed)))) return SlotState::Unreadable;
            if (completed!=-1) p.completedProject=Tech(completed);
        }
        p.map.destroyed=Side(destroyed);
        p.map.setMothership(Side::Friendly,p.home);
        p.map.setMothership(Side::Enemy,rival);
        p.map.setMothership(Side::Outcasts,second);
        if (hasTrees) {
            if (project!=-1 && !validTech(Tech(project))) return SlotState::Unreadable;
            p.project=project==-1 ? Tech::Count : Tech(project);
        } else {
            // Versions 13–16 used 9–11 for the current faction and 12 for idle.
            if (project<0 || project>12) return SlotState::Unreadable;
            if (project<12) p.project=project<9 ? Tech(project) : techAt(p.faction,sharedBranches,project-9);
        }
    } else if (hasResearch) p.map.restoreMotherships(p.home);
    if (hasEquipment) {
        // Version 16 had exactly two modules. Store the catalogue size from
        // version 17 onwards so newly appended module IDs default to no spares.
        int known=int(Module::Shield);
        if (hasReactors) {
            const int first=hasUniversalSlots ? int(Module::Drones) : int(Module::Mining);
            const int last=hasUniversalSlots ? int(Module::Count)-1 : int(Module::Salvage);
            if (!(file >> known) || known<first || known>last) return SlotState::Unreadable;
        }
        for (int i=1;i<=known;++i)
            if (!(file >> p.inventory[Module(i)])) return SlotState::Unreadable;
        const int slotTotal=hasUniversalSlots ? equipmentSlotCount : hasReactors ? 3 : 2;
        for (auto& bay : p.berths) {
            for (int i=0;i<slotTotal;++i) {
                int id;
                if (!(file >> id) || id<0 || id>known) return SlotState::Unreadable;
                bay.loadout.slots[i]=Module(id);
            }
            if (hasReactors && !(file >> bay.upgrades.reactor)) return SlotState::Unreadable;
        }
    }
    if (file >> extra || file.bad() || !validProfile(p)) return SlotState::Unreadable;
    if (hasEquipment && !hasUniversalSlots && !validLegacyEquipment(p)) return SlotState::Unreadable;
    // In campaign-14 a fighter paid one scrap. Keep the conversion fixed even
    // if the shared drop values change later. Validate before multiplying.
    if (version == "campaign-14") p.scrap = cappedStock(20LL * p.scrap);
    if (!hasFleet) {
        int victories = 0;
        for (const auto& pilot : p.pilots) victories += pilot.wins;
        if (victories > p.completed()) return SlotState::Unreadable;
    }
    if (version == "relay-1" || version == "campaign-1") {
        // The fixed campaign-2 conversion is 3 old units to 250 new, rounded to the nearest unit.
        p.aether = cappedStock((p.aether*250LL + 1)/3);
    }
    result = p;
    return SlotState::Occupied;
}
}

namespace {
bool absent(const std::string& path) {
    struct stat info{};
    return stat(path.c_str(),&info)!=0 && errno==ENOENT;
}

bool removeSaveFile(const std::string& path) {
    struct stat info{};
    if (stat(path.c_str(),&info)!=0) return errno==ENOENT;
    // std::remove can also remove directories on the desktop.
    return S_ISREG(info.st_mode) && std::remove(path.c_str())==0;
}
}

SlotState loadSlot(int index, Profile& result) {
    if (index < 0 || index >= slotCount) return SlotState::Unreadable;
    const SlotState state = readProfile(savePaths::slot(index).c_str(), result);
    // Offer the legacy campaign as slot 1 until its first successful new save.
    if (index == 0 && state == SlotState::Empty && absent(savePaths::legacyDismissed))
        return readProfile(savePaths::legacy.c_str(), result);
    return state;
}

std::uint64_t slotRevision(int index) {
    if (index<0 || index>=slotCount) return 0;
    auto path=savePaths::slot(index);
    if (!savePaths::recover(path.c_str())) return 0;
    if (index==0 && absent(path) && absent(savePaths::legacyDismissed)) {
        path=savePaths::legacy;
        if (!savePaths::recover(path.c_str())) return 0;
    }
    struct stat info{};
    if (stat(path.c_str(),&info)!=0 || !S_ISREG(info.st_mode)) return 0;
    std::ifstream file(path,std::ios::binary);
    if (!file) return 0;
    // A cloud sync or another running game can replace the save during the
    // dialog, including with a same-size file in the same second. Hash both
    // the source path and its bytes, even for a damaged profile.
    std::uint64_t hash=14695981039346656037ULL;
    auto add=[&](unsigned char byte) { hash=(hash^byte)*1099511628211ULL; };
    for (char byte : path) add(byte);
    char buffer[4096];
    while (file.read(buffer,sizeof(buffer)) || file.gcount()) {
        for (std::streamsize i=0;i<file.gcount();++i) add(buffer[i]);
    }
    if (file.bad() || !file.eof()) return 0;
    return hash ? hash : 1;
}

bool deleteSlot(int index, std::uint64_t confirmedRevision) {
    if (!confirmedRevision || slotRevision(index)!=confirmedRevision) return false;
    const auto path=savePaths::slot(index);
    // Clear recovery files before the live save. Vita automatically restores a
    // missing primary from its backup, including after a clean restart.
    if (!removeSaveFile(path+".tmp")) return false;
#if defined(STAR_RIFT_VITA) || defined(__vita__)
    if (!removeSaveFile(path+".bak")) return false;
#endif
    if (index==0 && (!absent(savePaths::legacy) || !absent(savePaths::legacy+".bak"))) {
        // Keep the original import intact. Record the player's choice before
        // removing the numbered copy so failure cannot expose the old save.
        std::ofstream marker(savePaths::legacyDismissed,std::ios::app);
        marker.close();
        if (!marker) return false;
    }
    return removeSaveFile(path);
}

bool saveSlot(int index, const Profile& profile) {
    Profile existing;
    const SlotState state = loadSlot(index, existing);
    if (state == SlotState::Unreadable || !validProfile(profile)) return false;
    if (state == SlotState::Occupied) {
        // A command transfer changes seats, never hull IDs. A sortie may
        // subsequently destroy a former lead if an earlier save failed.
        const int lead = existing.leadBerth();
        if (profile.faction != existing.faction || (profile.sorties==existing.sorties &&
            profile.leadBerth()==lead && profile.berths[lead].craft!=existing.berths[lead].craft)) return false;
        if (profile.leadBerth()!=lead && profile.sorties==existing.sorties &&
            existing.berths[profile.leadBerth()].craft!=vacant &&
            profile.berths[profile.leadBerth()].craft!=existing.berths[profile.leadBerth()].craft) return false;
    }
    return profile.save(savePaths::slot(index).c_str());
}

bool Profile::load(const char* path) {
    return readProfile(path, *this) != SlotState::Unreadable;
}

bool Profile::save(const char* path) const {
    if (!validProfile(*this)) return false;
    const std::string pending = std::string(path)+".tmp";
    std::ofstream file(pending);
    if (!file) return false;
    file << "campaign-19 " << roster(faction).saveKey << ' '
         << credits << ' ' << aether << ' ' << stone << ' ' << sorties;
    for (int count : wins) file << ' ' << count;
    file << ' ' << female << '\n';
    for (const auto& berth : berths) {
        const auto& u = berth.upgrades;
        file << berth.craft << ' ' << berth.pilot << ' ' << static_cast<int>(berth.role) << ' '
             << u.hull << ' ' << u.weapon << ' ' << u.engine << ' ' << u.bombs << ' ' << u.radar << '\n';
    }
    for (const auto& pilot : pilots)
        file << pilot.hired << ' ' << pilot.wins << ' ' << pilot.recovering << '\n';
    for (const auto& region : map.regions) {
        file << region.held << ' ';
        for (Side area : region.areas) file << static_cast<int>(area);
        file << '\n';
    }
    file << map.rounds << ' ' << static_cast<int>(map.phase) << ' '
         << map.pending.region << ' ' << map.pending.area << ' '
         << map.lastAction.region << ' ' << map.lastAction.area << '\n';
    file << home;
    for (int row : savedBranches) file << ' ' << researchTiers[row];
    file << '\n';
    file << map.mothership(Side::Enemy) << ' ' << map.mothership(Side::Outcasts)
         << ' ' << int(map.destroyed) << ' ' << legacyMoves << ' ' << recoveredWrecks << ' ' << cargoWins
         << ' ' << legacyHangar << ' ' << (project==Tech::Count ? -1 : int(project))
         << ' ' << researchRemaining << ' ' << scrap << ' ' << firstResearchDismissed
         << ' ' << (completedProject==Tech::Count ? -1 : int(completedProject)) << '\n';
    file << int(Module::Count)-1;
    for (int i=1;i<int(Module::Count);++i) file << ' ' << inventory[Module(i)];
    for (const auto& bay : berths) {
        for (Module module : bay.loadout.slots) file << ' ' << int(module);
        file << ' ' << bay.upgrades.reactor;
    }
    file << '\n';
    file.close();
    return file && savePaths::replace(pending.c_str(), path);
}
}
