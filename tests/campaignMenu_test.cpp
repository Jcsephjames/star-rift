#include "audio.hpp"
#include "campaign.hpp"
#include "flightDeck.hpp"
#include "globals.hpp"
#include "playtestLog.hpp"
#include "savePaths.hpp"
#include "sectorMap.hpp"
#include <cassert>
#include <cstdio>
#include <filesystem>

using namespace campaign;

// Drive real menu updates with a single input per frame and no window.
namespace {
int key=-1, button=-1;
Vector2 pointer{-1,-1};
}
bool IsKeyPressed(int code) { return code==key; }
bool IsGamepadAvailable(int pad) { return pad==0 && button!=-1; }
bool IsGamepadButtonPressed(int pad,int code) { return pad==0 && code==button; }
bool IsMouseButtonPressed(int code) { return code==MOUSE_BUTTON_LEFT && pointer.x>=0; }
bool IsMouseButtonDown(int code) { return IsMouseButtonPressed(code); }
int GetMouseX() { return int(pointer.x*uiScale); }
int GetMouseY() { return int(pointer.y*uiScale); }
Vector2 GetMouseDelta() { return {}; }
float GetFrameTime() { return 1.f/60; }
double GetTime() { return 0; }
void PlaySfx(SfxId) {}
void StartCampaignPlaytestLog(const Flight&, unsigned) { assert(false); }
void LogCampaignPlaytestEvent(const Flight&, const char*, const char*, float, float, float, float,
                              const PlaytestContact*) {}
void FinishPlaytestLog(const char*) {}
void Radio::Tick(float) {}
void Radio::Stop() {}
void Radio::Debrief(bool) {}
// Real-time flight and GPU asset loading stay outside this menu test.
void Radio::StartCampaign(const Flight&) { assert(false); }
void Command::tickFlight(float) { assert(false); }
void InitEffects() { assert(false); }
void StarRift::load() { assert(false); }
void Undertow::load() { assert(false); }

int main() {
    if (!std::filesystem::is_empty(".")) return 1;
    savePaths::prepare();
    Profile p;
    p.startMap(7);
    assert(saveSlot(0,p));
    Command c;
    FlightDeck deck;
    assert(c.enterSlot(0,false,true));
    auto frame=[&](int k,int pad=-1,Vector2 mouse={-1,-1}) {
        key=k;
        button=pad;
        pointer=mouse;
        assert(!c.update(deck));
        return c.page;
    };
    auto pad=[&](int code) { return frame(-1,code); };
    auto click=[&](Vector2 point) { return frame(-1,-1,point); };
    auto centre=[&](Rectangle box) { return click({box.x+box.width/2,box.y+box.height/2}); };
    // The first choice comes before the opening sortie. Back out of the
    // tree and decide later. The game remembers even if we reload at once.
    assert(c.page==Command::Research && c.research.choosing());
    assert(c.research.selected==Tech::Beacons && c.research.optionCount==5);
    assert(frame(KEY_DOWN)==Command::Research && c.research.selected==Tech::Refinery);
    assert(frame(KEY_T)==Command::Research && !c.research.choosing());
    assert(frame(KEY_RIGHT)==Command::Research && c.research.selected==Tech::Sifting);
    assert(frame(KEY_ESCAPE)==Command::Research && c.research.choosing());
    assert(c.research.selected==Tech::Refinery);
    assert(frame(KEY_ESCAPE)==Command::BridgeHome);
    assert(c.enterSlot(0,false,true) && c.page==Command::BridgeHome && c.station==missionsStation);
    assert(frame(KEY_ENTER)==Command::Operations);
    assert(centre(missionResearchButton)==Command::Research && !c.research.choosing());
    assert(frame(KEY_ESCAPE)==Command::Operations);
    const auto opening=p.map.opening(p.home);
    assert(opening.matches(c.region,c.area) && c.missionView==MissionView::Brief);
    // A new commander can launch immediately. Cancelling in transit is free.
    assert(frame(KEY_ENTER)==Command::Deployment);
    assert(frame(KEY_BACKSPACE)==Command::Operations);
    assert(opening.matches(c.region,c.area));
    assert(frame(KEY_TAB)==Command::Operations && c.missionView==MissionView::List);
    assert(frame(KEY_DOWN)==Command::Operations && c.area==(opening.area+1)%areasPerRegion);
    const int selected=c.area;
    assert(frame(KEY_ENTER)==Command::Operations && c.missionView==MissionView::Brief);
    assert(frame(KEY_I)==Command::Operations && c.missionView==MissionView::Details);
    assert(frame(KEY_ESCAPE)==Command::Operations && c.missionView==MissionView::Brief);
    assert(c.area==selected);
    assert(pad(GAMEPAD_BUTTON_LEFT_TRIGGER_1)==Command::Operations && c.missionView==MissionView::List);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)==Command::Operations && c.missionView==MissionView::Brief);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_UP)==Command::Operations && c.missionView==MissionView::Details);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==Command::Deployment);
    assert(c.turn.target.matches(opening.region,selected));
    assert(frame(KEY_ESCAPE)==Command::Operations);

    // A list row or a map diamond changes the briefing, never launches a sortie.
    assert(centre(missionListButton)==Command::Operations && c.missionView==MissionView::List);
    assert(click({986,530})==Command::Operations && c.missionView==MissionView::Brief);
    assert(c.area==areasPerRegion-1);
    assert(click(chartPoint(opening))==Command::Operations && opening.matches(c.region,c.area));
    assert(centre(missionDetailsButton)==Command::Operations && c.missionView==MissionView::Details);
    int locked=0;
    while (locked<regionCount && p.charted(locked)) ++locked;
    assert(locked<regionCount);
    assert(click(chartPoint({locked,0}))==Command::Operations && c.region==locked);
    assert(c.missionView==MissionView::Brief);
    assert(frame(KEY_ENTER)==Command::Research);
    assert(frame(KEY_ESCAPE)==Command::Operations && c.region==locked);
    assert(frame(KEY_F)==Command::Operations && p.charted(c.region) && p.operation(c.region,c.area).contested);
    const Target contested{c.region,c.area};
    assert(frame(KEY_T)==Command::Research);
    assert(frame(KEY_ESCAPE)==Command::Operations && contested.matches(c.region,c.area));
    assert(frame(KEY_M)==Command::Strategy);
    assert(frame(KEY_ESCAPE)==Command::Operations && contested.matches(c.region,c.area));
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)==Command::BridgeHome);

    // Each level remembers its place when backing out.
    assert(pad(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)==Command::BridgeHome && c.station==fleetStation);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==Command::FleetHub);
    assert(frame(KEY_ENTER)==Command::Fleet && c.fleet.inHangar());
    assert(frame(KEY_U)==Command::Fleet && c.fleet.upgrading());
    assert(frame(KEY_ESCAPE)==Command::Fleet && !c.fleet.upgrading());
    // Open the selected design directly, then return to the same ship and module.
    assert(frame(KEY_M)==Command::Fleet && c.fleet.fitting());
    assert(click({370,182})==Command::Fleet && click({200,367})==Command::Fleet);
    assert(frame(KEY_T)==Command::Research && c.research.selected==Tech::Salvage);
    assert(click({1140,402})==Command::Research && c.research.selected==Tech::Sifting);
    assert(frame(KEY_BACKSPACE)==Command::Fleet && c.fleet.fitting());
    assert(c.fleet.moduleResearch(p.faction)==Tech::Salvage);
    assert(frame(KEY_ESCAPE)==Command::Fleet && !c.fleet.fitting());
    assert(frame(KEY_ESCAPE)==Command::FleetHub);
    assert(frame(KEY_DOWN)==Command::FleetHub);
    assert(frame(KEY_ENTER)==Command::Fleet && c.fleet.inBarracks());
    assert(frame(KEY_BACKSPACE)==Command::FleetHub);
    assert(frame(KEY_BACKSPACE)==Command::BridgeHome && c.station==fleetStation);
    assert(click({529,680})==Command::FleetHub);
    assert(click({220,314})==Command::Fleet && c.fleet.inHangar());
    assert(frame(KEY_ESCAPE)==Command::FleetHub);
    assert(click({220,410})==Command::Fleet && c.fleet.inBarracks());
    assert(frame(KEY_ESCAPE)==Command::FleetHub);
    assert(frame(KEY_ESCAPE)==Command::BridgeHome);
    assert(click({781,680})==Command::Research);
    assert(frame(KEY_ESCAPE)==Command::BridgeHome);
    assert(click({1033,680})==Command::Market);
    assert(centre(equipmentShopButton)==Command::Fleet && c.fleet.fitting());
    assert(frame(KEY_ENTER)==Command::Fleet && c.campaignSlot(0).profile.berths[0].loadout.empty());
    assert(centre(hangar::done)==Command::Market);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_UP)==Command::Fleet && !c.controls);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)==Command::Market);
    assert(frame(KEY_ESCAPE)==Command::BridgeHome);
    assert(click({1285,680})==Command::Record);
    assert(frame(KEY_M)==Command::Strategy);
    assert(frame(KEY_ESCAPE)==Command::Record);
    assert(pad(GAMEPAD_BUTTON_RIGHT_TRIGGER_1)==Command::Strategy);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)==Command::Record);
    assert(frame(KEY_ESCAPE)==Command::BridgeHome);
    assert(frame(KEY_M)==Command::Market);
    assert(frame(KEY_ESCAPE)==Command::BridgeHome);
    assert(click({215,680})==Command::Operations);
    const auto& current=c.campaignSlot(0).profile;
    assert(current.sorties==0 && current.map.rounds==0 && current.map.phase==Side::Friendly);
    assert(current.credits==0 && current.project==Tech::Count);

    // The debrief waits for View map. Both routine rival turns then play unaided.
    assert(click(chartPoint(opening))==Command::Operations);
    assert(current.launch(c.flight,c.region,c.area,17));
    c.flight.extracted=true;
    c.finish(false);
    for (int i=0;i<600;++i) assert(frame(-1)==Command::Report);
    assert(frame(KEY_ENTER)==Command::FactionTurn);
    bool sawFirst=false, sawSecond=false;
    for (int i=0;i<1200 && c.page==Command::FactionTurn;++i) {
        if (c.fleetMove.travelling()) {
            sawFirst |= c.turn.actor==Side::Outcasts;
            sawSecond |= c.turn.actor==Side::Enemy;
        }
        frame(-1);
    }
    assert(sawFirst && sawSecond);
    assert(current.map.rounds==1 && current.sorties==1);
    assert(c.page==Command::Operations && c.missionView==MissionView::Brief);
    assert(current.firstResearchDismissed && showMissionResearch(current));
    assert(centre(missionResearchButton)==Command::Research && !c.research.choosing());
    assert(frame(KEY_ESCAPE)==Command::Operations);
    const auto& sites=current.map.regions[opening.region].areas;
    assert(sites[opening.area]==Side::Friendly);
    assert(c.region==opening.region && sites[c.area]==Side::Neutral);
    const Target suggested{c.region,c.area};
    for (int i=0;i<areasPerRegion;++i)
        if (sites[i]==Side::Neutral)
            assert(current.operation(c.region,c.area).difficulty<=current.operation(c.region,i).difficulty);

    // Resume should suggest the same next mission. An explicit replay of the
    // captured site must survive cancelling a deployment before launch.
    assert(c.enterSlot(0,false,true));
    assert(frame(KEY_ENTER)==Command::Operations && suggested.matches(c.region,c.area));
    assert(click(chartPoint(opening))==Command::Operations && opening.matches(c.region,c.area));
    assert(frame(KEY_ENTER)==Command::Deployment && c.turn.target.matches(opening.region,opening.area));
    assert(frame(KEY_ESCAPE)==Command::Operations && opening.matches(c.region,c.area));
    assert(current.map.rounds==1 && current.sorties==1);

    // On round four the Foundry raids our only held site. A skip may reveal
    // the decision, but must never also select the default personal defence.
    Profile raid=p;
    raid.sorties=4;
    raid.map.rounds=3;
    raid.map.phase=Side::Enemy;
    raid.map.lastAction={p.home,opening.area+1};
    raid.map.regions[p.home].areas[opening.area]=Side::Friendly;
    assert(saveSlot(1,raid) && c.enterSlot(1,false,true));
    assert(c.page==Command::FactionTurn && c.fleetMove.travelling());
    assert(frame(KEY_ENTER)==Command::FactionTurn && !c.fleetMove.travelling());
    const auto& map=c.campaignSlot(1).profile.map;
    assert(map.pending.matches(opening.region,opening.area));
    for (int i=0;i<1200;++i) assert(frame(-1)==Command::FactionTurn);
    assert(map.defending() && map.rounds==3 && map.phase==Side::Enemy);
    assert(map.regions[p.home].areas[opening.area]==Side::Friendly);
    // Loading the pending raid also stops on the choice, without replaying travel.
    assert(c.enterSlot(1,false,true));
    assert(c.page==Command::FactionTurn && !c.fleetMove.travelling() && map.defending());
    assert(frame(KEY_ENTER)==Command::Deployment);
    assert(frame(KEY_ESCAPE)==Command::FactionTurn && map.defending());

    // Completing a project on the last rival's turn waits for the defence
    // result, then allows one free choice without moving the mission cursor.
    auto& defending=c.slots[1].profile;
    assert(defending.startResearch(Tech::Beacons));
    defending.researchRemaining=1;
    assert(frame(KEY_UP)==Command::FactionTurn && c.response==2);
    assert(frame(KEY_ENTER)==Command::FactionTurn && !map.defending());
    assert(defending.completedProject==Tech::Beacons && map.phase==Side::Friendly);
    assert(frame(KEY_ENTER)==Command::Research && c.research.choosing());
    assert(c.research.selected==Tech::Drive && c.researchOrigin==Command::Operations);
    const Target next{c.region,c.area};
    assert(frame(KEY_DOWN)==Command::Research);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==Command::Operations);
    assert(defending.project==Tech::Refinery && !defending.researchPromptPending());
    assert(next.matches(c.region,c.area) && !c.slots[1].unsaved);

    // Campaign setup opens the picker, with no extra confirmation or turn
    // cost. Reload mid-choice, start a project and earn progress on sortie one.
    assert(c.enterSlot(2,true,false));
    assert(frame(KEY_ENTER)==Command::ChooseCommander);
    assert(frame(KEY_ENTER)==Command::ChooseShip);
    assert(frame(KEY_ENTER)==Command::Research && c.research.choosing());
    const auto& fresh=c.campaignSlot(2).profile;
    assert(c.enterSlot(2,false,false) && c.page==Command::Research && c.research.choosing());
    assert(fresh.project==Tech::Count && c.researchOrigin==Command::BridgeHome);
    assert(click({252,350})==Command::Research && c.research.selected==Tech::Refinery);
    assert(click({1214,420})==Command::BridgeHome && c.station==missionsStation);
    assert(fresh.project==Tech::Refinery && !fresh.sorties && !fresh.map.rounds);
    assert(frame(KEY_ENTER)==Command::Operations);
    assert(frame(KEY_ENTER)==Command::Deployment);
    assert(frame(KEY_ESCAPE)==Command::Operations);
    assert(fresh.launch(c.flight,c.region,c.area,21));
    c.finish(true);
    assert(frame(KEY_ENTER)==Command::FactionTurn);
    for (int i=0;i<8 && c.page==Command::FactionTurn;++i) frame(KEY_ENTER);
    assert(c.page==Command::Operations && fresh.researchRemaining==2);
    assert(c.enterSlot(2,false,false) && c.page==Command::BridgeHome);
    assert(fresh.project==Tech::Refinery && fresh.sorties==1 && fresh.map.rounds==1 && !fresh.researchPromptPending());

    // A relic can finish before either rival moves. Preserve the discovery
    // through a mid-round reload, then offer the newly available faction row.
    Profile relic=p;
    relic.aether=2000;
    assert(relic.startResearch(Tech::Engineering));
    assert(saveSlot(3,relic) && c.enterSlot(3,false,true));
    assert(frame(KEY_ENTER)==Command::Operations);
    auto& recovered=c.slots[3].profile;
    assert(recovered.launch(c.flight,c.region,c.area,17));
    c.flight.extracted=c.flight.relic=true;
    c.finish(false);
    assert(c.page==Command::Report && recovered.completedProject==Tech::Engineering);
    assert(c.enterSlot(3,false,true) && c.page==Command::FactionTurn);
    for (int i=0;i<8 && c.page==Command::FactionTurn;++i) frame(KEY_ENTER);
    assert(c.page==Command::Research && recovered.map.phase==Side::Friendly);
    assert(c.research.choosing() && c.research.optionCount==researchBranches);
    assert(frame(KEY_UP)==Command::Research && c.research.selected==Tech::FireControl);
    assert(pad(GAMEPAD_BUTTON_LEFT_TRIGGER_1)==Command::Research && !c.research.choosing());
    const int aether=recovered.aether;
    assert(frame(KEY_ENTER)==Command::Operations && recovered.project==Tech::FireControl);
    assert(recovered.aether==aether && !recovered.stone);
    assert(frame(KEY_T)==Command::Research && !c.research.choosing());
    assert(frame(KEY_ENTER)==Command::Research && recovered.aether==aether);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_UP)==Command::Research && c.research.choosing());
    assert(!c.controls && recovered.completedProject==Tech::FireControl);
    assert(recovered.aether==aether-researchCost(Tech::FireControl,false));
    assert(frame(KEY_ESCAPE)==Command::Operations);
    assert(c.enterSlot(3,false,true) && c.page==Command::BridgeHome);

    // A final discovery has a single acknowledgement and no empty choices.
    Profile last=p;
    last.researchTiers.fill(tiersPerBranch);
    last.completedProject=Tech::Cloak;
    assert(saveSlot(4,last) && c.enterSlot(4,false,true));
    assert(c.page==Command::Research && c.research.choosing() && c.research.optionCount==0);
    assert(frame(KEY_ENTER)==Command::BridgeHome && c.campaignSlot(4).profile.allResearched());
    assert(c.enterSlot(4,false,true) && c.page==Command::BridgeHome);

    // A player can buy a complete loadout without a turn, a blueprint or materials.
    Profile buyer=p;
    buyer.firstResearchDismissed=true;
    for (auto item:shopItems) buyer.credits+=moduleDef(item).price.credits;
    assert(saveSlot(4,buyer) && c.enterSlot(4,false,true));
    assert(frame(KEY_M)==Command::Market && frame(KEY_M)==Command::Fleet && c.fleet.fitting());
    assert(frame(KEY_FOUR)==Command::Fleet && frame(KEY_ENTER)==Command::Fleet);
    assert(frame(KEY_DOWN)==Command::Fleet && frame(KEY_ENTER)==Command::Fleet);
    assert(pad(GAMEPAD_BUTTON_LEFT_FACE_DOWN)==Command::Fleet);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==Command::Fleet);
    assert(click({200,567})==Command::Fleet && centre(hangar::install)==Command::Fleet);
    Profile loaded;
    assert(loadSlot(4,loaded)==SlotState::Occupied);
    const auto& purchased=loaded.berths[0].loadout;
    assert(purchased.slots[3]==Module::Drones && purchased.slots[0]==Module::Laser &&
           purchased.slots[1]==Module::Shield && purchased.slots[2]==Module::Tractor);
    assert(!loaded.credits && !loaded.scrap && !loaded.aether && !loaded.stone);
    assert(loaded.project==Tech::Count && loaded.map.rounds==buyer.map.rounds && !loaded.sorties);
    assert(centre(hangar::slotBox(3))==Command::Fleet);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_UP)==Command::Fleet && !c.controls);
    assert(loadSlot(4,loaded)==SlotState::Occupied && loaded.inventory[Module::Drones]==1);
    assert(purchased.slots[3]==Module::None && purchased.has(Module::Tractor));
    assert(frame(KEY_ESCAPE)==Command::Market && frame(KEY_ESCAPE)==Command::BridgeHome);

    // Research from a locked card, build into stores, fit for free and reload.
    Profile industry=p;
    const auto price=moduleDef(Module::Salvage).price;
    industry.researchTiers[branchOf(Tech::Salvage)]=tierOf(Tech::Salvage);
    industry.credits=price.credits;
    industry.scrap=price.scrap;
    industry.aether=price.aether+researchCost(Tech::Salvage,false);
    assert(saveSlot(4,industry) && c.enterSlot(4,false,true));
    assert(click({529,680})==Command::FleetHub && frame(KEY_ENTER)==Command::Fleet);
    assert(frame(KEY_M)==Command::Fleet && frame(KEY_Q)==Command::Fleet);
    assert(click({200,367})==Command::Fleet && centre(hangar::buildSpare)==Command::Research);
    assert(c.research.selected==Tech::Salvage && !c.research.choosing());
    assert(frame(KEY_F)==Command::Research && c.research.choosing());
    assert(frame(KEY_ESCAPE)==Command::Fleet && c.fleet.fitting());
    assert(c.fleet.moduleResearch(p.faction)==Tech::Salvage && frame(KEY_F)==Command::Fleet);
    Profile stored;
    assert(loadSlot(4,stored)==SlotState::Occupied && stored.inventory[Module::Salvage]==1);
    assert(stored.knowsBlueprint("salvage_processor") && stored.berths[0].loadout.empty());
    assert(!stored.credits && !stored.scrap && !stored.aether);
    assert(frame(KEY_ENTER)==Command::Fleet && c.enterSlot(4,false,true));
    const auto& equipped=c.campaignSlot(4).profile;
    assert(!equipped.inventory[Module::Salvage] && equipped.berths[0].loadout.has(Module::Salvage));

    // Raider Hunt uses the same stored fleet without settling a campaign mission.
    const auto before=equipped;
    assert(!c.takeRaiderLaunch());
    assert(centre(raiderHuntButton)==Command::HuntBrief);
    assert(frame(KEY_C)==Command::HuntBrief && c.controls);
    assert(frame(KEY_ENTER)==Command::HuntBrief && !c.controls && !c.takeRaiderLaunch());
    assert(frame(KEY_F)==Command::Fleet && c.fleet.inHangar());
    assert(frame(KEY_BACKSPACE)==Command::HuntBrief);
    assert(click({45,42})==Command::BridgeHome);
    assert(pad(GAMEPAD_BUTTON_RIGHT_TRIGGER_1)==Command::HuntBrief);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==Command::HuntLaunch);
    assert(c.takeRaiderLaunch()==&equipped && !c.takeRaiderLaunch());
    HuntResult won;
    won.won=true;
    won.scrap=217;
    won.disabled=1;
    won.wave=6;
    c.finishRaiderHunt(won);
    c.finishRaiderHunt(won); // An extra callback cannot pay twice.
    assert(c.page==Command::HuntReport && !c.slots[4].unsaved);
    assert(equipped.credits==before.credits+huntCredits && equipped.scrap==before.scrap+217);
    assert(click({451,659})==Command::Fleet && c.fleet.inHangar());
    assert(frame(KEY_ESCAPE)==Command::HuntBrief);
    assert(click({201,659})==Command::HuntLaunch && c.takeRaiderLaunch()==&equipped);
    HuntResult lost;
    lost.scrap=51;
    c.finishRaiderHunt(lost);
    assert(c.page==Command::HuntReport && c.rewards.scrap==25 && !c.rewards.credits);
    assert(frame(KEY_ENTER)==Command::HuntLaunch && c.takeRaiderLaunch()==&equipped);
    lost.aborted=true;
    c.finishRaiderHunt(lost);
    assert(c.page==Command::HuntReport && !c.rewards.scrap && !c.rewards.credits);
    assert(frame(KEY_ESCAPE)==Command::BridgeHome);
    assert(frame(KEY_H)==Command::HuntBrief);
    assert(pad(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)==Command::BridgeHome);
    assert(frame(KEY_ENTER)==Command::Operations);
    assert(loadSlot(4,stored)==SlotState::Occupied);
    assert(stored.credits==before.credits+huntCredits && stored.scrap==before.scrap+217+25);
    assert(stored.map.rounds==before.map.rounds && stored.sorties==before.sorties);
    assert(stored.project==before.project && stored.researchRemaining==before.researchRemaining);
    assert(stored.berths[0].loadout.has(Module::Salvage) && stored.berths[1].craft==before.berths[1].craft);
    assert(!stored.pilots[0].recovering);
    puts("Campaign menu navigation passed");
}
