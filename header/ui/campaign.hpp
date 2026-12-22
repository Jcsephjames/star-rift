#pragma once
#include "bridge.hpp"
#include "campaignFleet.hpp"
#include "sectorMap.hpp"
#include "combatOrders.hpp"
#include "background.hpp"
#include "marketMenu.hpp"
#include "radio.hpp"
#include "researchMenu.hpp"
#include "starRift.hpp"
#include "undertow.hpp"

class FlightDeck;
namespace campaign {
void drawCampaignControls(Faction faction, bool hunt);
struct Burst { Vector2 pos; Effect kind; float age; int amount = 0, berth = -1; };

struct CampaignSlot {
    Profile profile;
    SlotState state = SlotState::Empty;
    bool unsaved = false;
};

class Command {
public:
    void load() { bridge.loadPilotPortraits(); refreshSlots(); }
    void refreshSlots();
    const CampaignSlot& campaignSlot(int index) const { return slots[index]; }
    bool enterSlot(int index, bool create, bool fromList);
    bool returningToSlots() const { return fromCampaigns; }
    int slotIndex() const { return slot; }
    bool inSetup() const { return page==ChooseFaction || page==ChooseCommander || page==ChooseShip; }
    bool update(const FlightDeck& deck); // true returns to the menu that opened this campaign
    Profile* takeRaiderLaunch();
    void finishRaiderHunt(const HuntResult& result);
    void draw(FlightDeck& deck);
    void drawMenuBridge(FlightDeck& deck, const Profile& profile, bool skyOnly);
    bool flying() const;
    void updateAudio() const;
    void unload();
private:
    enum Page { ChooseFaction, ChooseCommander, ChooseShip, BridgeHome,
                Operations, Strategy, Deployment, FactionTurn, FleetHub, Fleet, Research, Market, Record, EditCommander,
                Mission, Pause, Report, HuntBrief, HuntLaunch, HuntActive, HuntReport };
    Page page = BridgeHome;
    CampaignSlot slots[slotCount];
    int slot = 0, factionChoice = 0;
    int commanderChoice = 0, shipChoice = 0;
    FleetMenu fleet;
    Page fleetOrigin = FleetHub;
    ResearchMenu research;
    MarketMenu market;
    Page researchOrigin = BridgeHome;
    struct Rewards {
        int credits, aether, stone, scrap, salvageScrap;
        Tech discovery = Tech::Count;
    } rewards{};
    HuntResult huntResult{};
    Bridge bridge;
    Flight flight;
    Radio radio;
    Undertow creatures;
    StarRift starRift;
    Stars stars;
    Texture2D veilTear{}, mineRig{};
    std::vector<Burst> bursts;
    int station = missionsStation, fleetChoice = 0, pauseRow = 0;
    int region = 0, area = 0;
    MissionView missionView = MissionView::Brief;
    int response = 0;
    TurnResult turn;
    FleetMove fleetMove;
    float resultTime = 0;
    CombatOrders orders;
    float deathDelay = 0;
    float noticeTime = 0;
    const char *notice = "";
    bool controls = false, fromCampaigns = false;
    bool aborted = false;
    void refreshSlot(int index);
    void leaveCampaign();
    void selectOpening();
    void suggestNextMission();
    void openCampaign();
    void openResearch(Tech focus=Tech::Count);
    void continueRound();
    bool routineResult() const;
    void save();
    void depart();
    void deploy(bool finale=false);
    void finish(bool abandon);
    void tickFlight(float dt);
    void drawFlight() const;
    void drawPanel(const Profile& profile) const;
};
}
