#pragma once
#include "campaignFlight.hpp"
#include "equipment.hpp"
#include "research.hpp"
#include "shipUpgrades.hpp"
#include "warMap.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace campaign {
struct Contract {
    const char *name, *type, *instruction;
    int difficulty, credits;
};
inline constexpr Contract contracts[] = {
    {"Broken Signal", "Rescue", "Circle the distress beacon to rescue the crew.", 1, 250},
    {"Violet Harvest", "Harvest", "Harvest 900 Aether from Veil Tears.", 2, 350},
    {"Unwanted Guests", "Patrol", "Destroy 12 hostiles from the patrol zone.", 3, 450},
    {"Contested Ground", "Control", "Hold two rings at each 12s pulse. Win five shipments.", 4, 600}
};
inline constexpr int contractCount = std::size(contracts);
static_assert(mineContract == contractCount-1);
inline constexpr Contract salvageRun{"Lost Cargo", "Retrieval", "Fly through three cargo pods, then extract.", 2, 375};
inline constexpr Contract lastStand{"Last Stand", "Assault", "Destroy three shield pylons, then the core. Extract.", mothershipThreat, 2000};
inline constexpr const Contract& contractFor(const Operation& op) {
    return op.finale ? lastStand : op.retrieval ? salvageRun : contracts[op.mission];
}

// Each block of four sites has one of each contract. Give repeat contracts
// different strategic rewards while keeping the first rescue in every region.
enum class Facility { Rescue, Trading, Outpost, Mine, Comms, Yard, Lab, Count };
constexpr Facility facilityAt(int region, int area) {
    switch ((region+area)%contractCount) {
    case 0: return area<4 ? Facility::Rescue : Facility::Comms;
    case 1: return area<4 ? Facility::Trading : Facility::Yard;
    case 2: return area<4 ? Facility::Outpost : Facility::Lab;
    default: return Facility::Mine;
    }
}
struct Holdings {
    std::array<int, int(Facility::Count)> sites{};
    int count(Facility type) const { return sites[int(type)]; }
    int credits() const { return 25*std::min(4,count(Facility::Trading)); }
    int aether() const { return 35*std::min(4,count(Facility::Mine)); }
    int shipDiscount() const { return 10*std::min(3,count(Facility::Yard)); }
};

enum class SlotState { Empty, Occupied, Unreadable };
enum class Trade { Buy, Sell };
struct MarketQuote {
    int stations, price, maxLots;
};
inline constexpr int slotCount = 5;
inline constexpr int berthCount = 4;
inline constexpr int vacant = -1, commander = -2;
inline constexpr int retrievalCost = 100;
constexpr int factionGoal(Faction faction) {
    // One station in each of five regions, about four regions of mines, or
    // 25 full salvage hauls. The six-region route remains open to any build.
    return faction == Faction::Relay ? 5 : faction == Faction::Foundry ? 10 : 75;
}

struct Berth {
    int craft = vacant; // Faction-local model index. Uncrewed ships stay in the Hangar.
    int pilot = vacant; // Pilot index, commander or vacant.
    Role role = Role::Escort; // The duty stays with the hull when pilots transfer.
    ShipUpgrades upgrades{};
    Loadout loadout{};
};
struct Pilot {
    bool hired = false;
    int wins = 0;
    bool recovering = false;
};

// An optional Bridge contract. It never resolves a site or advances a war turn.
inline constexpr int huntCredits = 500;
struct HuntResult {
    bool won = false, aborted = false;
    int kills = 0, scrap = 0, disabled = 0, wave = 0, drafts = 0;
    float seconds = 0;
    int dronesDestroyed = 0, captainRepaired = 0;
    int credits() const { return won && !aborted ? huntCredits : 0; }
    int bankedScrap() const { return aborted ? 0 : std::max(0,scrap)/(won ? 1 : 2); }
};

struct Profile {
    Faction faction = Faction::Relay;
    int credits = 0, aether = 0, stone = 0;
    int sorties = 0, wins[contractCount]{};
    bool female = false;
    Berth berths[berthCount]{{0, commander}, {1, 0, Role::Wing}};
    Pilot pilots[pilotCount]{{true}};
    WarMap map{};
    int home = map.opening().region;
    std::array<int, researchBranches> researchTiers{};
    Tech project = Tech::Count;
    int researchRemaining = 0, recoveredWrecks = 0;
    int cargoWins = 0, scrap = 0;
    Inventory inventory{}; // Spares only. Installed modules belong to a berth.
    int legacyMoves = 0; // Pre-14 campaigns could spend a round relocating the mothership.
    bool legacyHangar = false;
    bool firstResearchDismissed = false;
    Tech completedProject = Tech::Count; // Pending notification, never used to compute rewards.

    void startMap(unsigned seed) {
        map.start(seed, secondOpponent());
        home = map.opening().region;
        legacyMoves = 0;
    }

    bool researched(Tech tech) const {
        return availableTo(tech,faction) && researchTiers[branchOf(tech)] > tierOf(tech);
    }
    bool prerequisitesMet(Tech tech) const {
        if (!availableTo(tech,faction)) return false;
        for (auto req : techDef(tech).prerequisites)
            if (req!=Tech::Count && !researched(req)) return false;
        return true;
    }
    bool canResearch(Tech tech) const {
        return prerequisitesMet(tech) && researchTiers[branchOf(tech)] == tierOf(tech);
    }
    bool researchPromptPending() const;
    void dismissResearchPrompt() {
        firstResearchDismissed = true;
        completedProject = Tech::Count;
    }
    bool allResearched() const;
    int researchRounds(Tech tech) const;
    bool knowsBlueprint(std::string_view id) const;
    int bonus(ResearchBonus stat) const;
    bool hasAbility(ResearchAbility ability) const;
    bool research(Tech tech, bool useStone);
    bool startResearch(Tech tech);
    void advanceResearch();
    void awardRelic(const Operation& op);
    int researchBonus() const;
    Holdings holdings(int region = -1) const;
    int berthLimit() const {
        return faction == Faction::Outcasts || legacyHangar || hasAbility(ResearchAbility::ExtraBerth) ? berthCount : berthCount-1;
    }
    int shipCost(int craft) const;
    bool takeCommand(int berth);
    int squadronChance() const;
    TurnResult respond(bool sendSquadron);
    int factionProgress() const;
    int factionGoal() const { return campaign::factionGoal(faction); }
    bool assaultReady() const;
    Side leadingRival() const;
    Operation finalOperation() const;
    bool launchFinale(Flight& flight, unsigned seed) const;
    bool charted(int region) const;
    int chartTier(int region) const;
    int chartSize() const;
    int retrievalPrice() const {
        if (hasAbility(ResearchAbility::FreeRetrieval)) return 0;
        return retrievalCost*(100-bonus(ResearchBonus::RetrievalDiscount))/100;
    }
    int recruitPrice(int pilot) const;

    void chooseStarter(bool swapped);
    int leadBerth() const { return pilotBerth(commander); }
    int pilotBerth(int pilot) const;
    int pilotLevel(int pilot) const;
    const CampaignCraft& leadCraft() const { return craftFor(faction, berths[leadBerth()].craft); }
    const ShipUpgrades& leadUpgrades() const { return berths[leadBerth()].upgrades; }
    std::vector<Escort> escorts() const;
    Faction opponent() const { return primaryRival(faction); }
    Faction secondOpponent() const { return secondaryRival(faction); }
    Faction factionFor(Side side) const {
        return side == Side::Friendly ? faction : side == Side::Enemy ? opponent() : secondOpponent();
    }
    TurnResult previewAI() const { return map.previewAI(opponent(), secondOpponent()); }
    TurnResult advanceAI();
    Operation operation(int region, int area) const;
    bool launch(Flight& flight, int region, int area, unsigned seed) const {
        // A pending defence overrides the requested coordinates in map.operation().
        if (!map.defending() && (map.phase != Side::Friendly ||
            !Target{region, area}.valid() || !charted(region))) return false;
        startFlight(flight,operation(region,area),seed);
        return true;
    }
    MarketQuote marketQuote(int good, Trade side) const;
    int maxTrade(int good, Trade side) const { return marketQuote(good, side).maxLots; }
    bool trade(int good, Trade side, int lots = 1);
    bool buyShip(int berth, int craft);
    bool upgrade(int berth, System system);
    FitResult manufactureAction(Module module) const;
    bool manufactureModule(Module module);
    // An explicit destination swaps the old item into fleet storage. By
    // default only a vacant slot can be used.
    FitResult moduleAction(int berth, Module module, bool buy, int slot=firstFreeSlot) const;
    bool fitModule(int berth, Module module, bool buy=false, int slot=firstFreeSlot);
    bool removeModule(int berth, Module module, int slot=firstFreeSlot);
    bool transferModule(int from, int to, Module module);
    bool setRole(int berth, Role role);
    bool recruit(int pilot);
    bool assign(int berth, int pilot);
    bool retrieve(int pilot);
    int missingPilot() const;

    int completed() const {
        int total = 0;
        for (int count : wins) total += count;
        return total;
    }
    TurnResult settle(const Flight& flight, bool aborted = false);
    void bankRaiderHunt(const HuntResult& result);
    bool load(const char* path);
    bool save(const char* path) const;
private:
    void startFlight(Flight& flight, const Operation& op, unsigned seed) const;
    void finishRound(int previous);
    int defenceBonus(int region) const;
};

// Both credit prices apply to one whole lot of the listed resource.
struct MarketGood {
    const char* name;
    int Profile::*stock;
    int units, buy, sell;
    int buyDiscount, sellBonus;

    constexpr int price(Trade side, int stations) const {
        // Each region has one trading station. All count, even after income caps out.
        const int count = std::clamp(stations, 0, regionCount);
        if (side == Trade::Buy) return buy - count * buyDiscount;
        if (side == Trade::Sell) return sell + count * sellBonus;
        return 0;
    }
};
inline constexpr MarketGood marketGoods[] = {
    {"Scrap", &Profile::scrap, 20, 60, 15, 2, 1},
    {"Aether", &Profile::aether, 50, 40, 10, 1, 1},
    {"Veilstone", &Profile::stone, 1, 160, 40, 5, 3}
};
inline constexpr int marketGoodCount = std::size(marketGoods);

// Slots are zero-based. Only an occupied slot replaces the output profile.
SlotState loadSlot(int index, Profile& result);
bool saveSlot(int index, const Profile& profile);
// Bind a confirmation to the specific save the player saw. Zero means the
// slot is empty or its file cannot safely be removed.
std::uint64_t slotRevision(int index);
bool deleteSlot(int index, std::uint64_t confirmedRevision);
}
