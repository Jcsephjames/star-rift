// Run from the isolated directory created by tests/run_open_deck.sh.
#include "arcadeHangar.hpp"
#include "academy.hpp"
#include "arcadeCosmox.hpp"
#include "arcadeText.hpp"
#include "campaignFaction.hpp"
#include "cosmoXScreen.hpp"
#include "deckWrecks.hpp"
#include "flightDeck.hpp"
#include "flightCrew.hpp"
#include "../tools/hangar/deckPilots.hpp"
#include "../tools/hangar/stairTraffic.hpp"
#include "riftEquipment.hpp"
#include "wingMission.hpp"
#include "globals.hpp"
#include "metaProgression.hpp"
#include "runHistory.hpp"
#include "saveData.hpp"
#include "savePaths.hpp"
#include "textures.hpp"
#include "unlocks.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <set>
#include <string>

namespace {
int key=0,button=-1,mouse=0;
float wheel=0;
Vector2 pointer{},delta{};

void checkDeckWrecks() {
    auto expect=[](int flagship,int admiral,int captain) {
        const std::array<int,3> expected{flagship,admiral,captain};
        assert(deckWrecks::selection()==expected);
    };
    auto recordFlight=[](std::initializer_list<const char*> kills,const char* other=nullptr) {
        ResetRiftBossHistory();
        unsigned id=0;
        for(const char* name:kills) {
            RecordRiftBossEncounter(++id,name);
            RecordRiftBossDestroyed(id,true);
        }
        if(other) {
            RecordRiftBossEncounter(++id,other);
            RecordRiftBossDestroyed(id,false);
        }
        RecordRiftRunHistory(0,20,int(kills.size()),0,500,0,false);
    };
    InitRunHistory();
    expect(-1,-1,-1);
    recordFlight({"Furnace Door"},"Furnace"); // A wing leader and a station destroyed by someone else.
    expect(-1,-1,-1);

    for(int i=0;i<2;++i)recordFlight({"Iron Caravan","Daybreak","Last Light"});
    expect(flight::art::lastLightId,campaign::boilerLance.id,FalconShip.type);
    recordFlight({"Rivet Sickle","Iron Edict","Furnace"});
    expect(flight::art::furnaceId,campaign::cinderHauler.id,ShlasherShip.type);
    recordFlight({"Jackdaw Ace","Gilt Talon"},"Rook Prime");
    expect(flight::art::furnaceId,campaign::rook.id,campaign::jackdaw.id);
    recordFlight({"Rook Prime"});
    expect(campaign::rook.id,campaign::rook.id,campaign::jackdaw.id);

    for(int i=0;i<MAX_RUN_HISTORY;++i)recordFlight({});
    expect(flight::art::lastLightId,campaign::boilerLance.id,FalconShip.type);
    recordFlight({"Jackdaw Ace"});
    expect(flight::art::lastLightId,campaign::boilerLance.id,campaign::jackdaw.id);
    // Recent history can carry a kill without a matching lifetime record.
    InitRunHistory();
    assert(TryParseRunHistoryKey("riftRunHistoryCount","1"));
    assert(TryParseRunHistoryKey("riftBossHistory0","|||Iron Edict|1,1,0"));
    expect(-1,campaign::cinderHauler.id,-1);
}

void checkDeckPilots() {
    using namespace hangarPreview::pilots;
    assert(flightCrew::member(berths[8].lead).portrait==&captainWardPortrait);
    assert(flightCrew::member(berths[7].lead).portrait==&captainRuskPortrait);
    assert(flightCrew::member(berths[11].lead).portrait==&captainVexPortrait);
    std::set<Id> cast;
    for(int hull=0;hull<MAX_SHIPS;++hull) {
        const auto berth=berths[hull];
        assert(berth.on(-1)!=berth.on(1));
        for(int side:{-1,1}) {
            cast.insert(berth.on(side));
            bool walking=false,standing=false;
            auto previous=pose(hull,side,-1);
            for(int i=0;i<=30*30;i++) {
                auto p=pose(hull,side,i/30.f);
                assert(p.feet.x*side>1.1f && Vector3Length(p.feet)>2.9f);
                assert(p.feet.z<3.f && Vector3Distance(p.feet,previous.feet)<.04f);
                assert(std::abs(p.yaw-previous.yaw)<16.f);
                walking|=p.gait.weight>.95f;
                standing|=p.gait.weight==0 && std::abs(p.feet.x)<1.5f;
                previous=p;
            }
            assert(walking && standing);
            const auto close=pose(hull,side,5.f,0,true);
            assert(close.gait.weight==0 && std::abs(close.yaw)<40);
            assert(pose(hull,side,5.f,1).feet.x*side>3.f);
        }
    }
    assert(cast.size()==std::size(flightCrew::roster));
}

void checkStairTraffic() {
    namespace stairs=hangarPreview::fleetBay::stairs;
    bool climbed[stairs::count]{},descended[stairs::count]{},inside=false;
    auto previous=stairs::pose(0,0);
    constexpr float fps=30;
    for(int frame=1;frame<=2*stairs::halfTrip*fps;++frame) {
        const float time=frame/fps;
        const auto p=stairs::pose(time,0);
        assert(Vector3Distance(previous.root,p.root)<.04f);
        for(int i=1;i<stairs::workers;++i)
            assert(Vector3Distance(p.root,stairs::pose(time,i).root)>.42f);
        if(std::abs(p.root.z-(stairs::turn+stairs::width))<.18f)
            assert(std::abs(p.root.x-stairs::gateX)<stairs::gateWidth*.5f-.20f);
        inside|=p.root.z>stairs::hallOffset+12;
        for(int i=0;i<stairs::count;++i) {
            const auto tread=stairs::tread(i);
            if(p.contact.x<tread.min.x || p.contact.x>=tread.max.x || p.contact.z>tread.max.z)continue;
            assert(p.contact.z>tread.min.z && std::abs(p.contact.y-tread.max.y)<.01f);
            // The planted boot must stay on the same mark as the body advances.
            float nearest=1.f;
            for(auto sole:p.feet.sole) {
                const auto world=p.root+Vector3RotateByAxisAngle(sole,{0,1,0},p.yaw);
                nearest=std::min(nearest,Vector3Distance(world,p.contact));
            }
            assert(nearest<.001f);
            if(p.root.x>previous.root.x)climbed[i]=true;
            else descended[i]=true;
        }
        previous=p;
    }
    assert(inside);
    for(int i=0;i<stairs::count;++i)assert(climbed[i] && descended[i]);
}

void checkPortraits() {
    // Read the face region to catch empty framebuffers and duplicated heads.
    static_assert(std::size(flightCrew::roster)==14);
    std::set<unsigned> handles;
    std::set<std::string> faces;
    for(const auto& person:flightCrew::roster) {
        auto texture=*person.portrait;
        assert(texture.id && handles.insert(texture.id).second);
        assert(texture.width==flightCrew::size && texture.height==flightCrew::size);
        auto image=LoadImageFromTexture(texture);
        assert(image.data);
        std::string samples;
        std::set<int> colours;
        for(int y=image.height/4;y<3*image.height/4;y+=4) {
            for(int x=image.width/4;x<3*image.width/4;x+=4) {
                const Color pixel=GetImageColor(image,x,y);
                colours.insert(ColorToInt(pixel));
                samples.append(reinterpret_cast<const char*>(&pixel),sizeof(pixel));
            }
        }
        UnloadImage(image);
        assert(colours.size()>20 && faces.insert(samples).second);
    }
    flightCrew::load();
    for(const auto& person:flightCrew::roster)assert(handles.erase(person.portrait->id)==1);
}

// A short completed flight appears after landing. Leave unused event fields
// empty, as in a schema 4 recording without a companion file.
void writeRecording() {
    assert(std::filesystem::create_directory("playtest-logs"));
    std::ofstream out("playtest-logs/run-1-rift-1.csv");
    const std::string toResolvedDamage(53-21,',');
    out<<"time_s,wave,event,kind,subject,amount,raw,shield,context,hull,max_hull,"
         "boosting,braking,score,scrap,schema,build_id,player_x,player_y,player_vx,player_vy,heading_deg"
       <<toResolvedDamage<<"resolved_damage\n";
    auto row=[&](const char* event,int hull,int resolved=0) {
        out<<event<<",0,0,"<<hull<<",100,0,0,0,0,4,test,960,540,0,0,0"
           <<toResolvedDamage<<resolved<<'\n';
    };
    row("0,1,run_start,rift,Cinder Kestrel,0,0",100);
    row("0,1,settings,arena,,1920,1080",100);
    row("0,1,wave_start,patrol,,0,0",100);
    row("5,1,equipment_installed,passive,Repair Drones,1,0",100);
    row("10,1,player_hit,enemy_laser,Shrike,100,110",0,105);
    row("10,1,run_end,death,,0,0",0);
    out.close();
    assert(out);
}
}
bool IsKeyPressed(int code) { return key==code; }
bool IsGamepadAvailable(int index) { return index==0 && button>=0; }
bool IsGamepadButtonPressed(int,int code) { return code==button; }
int GetGamepadButtonPressed() { return button; }
float GetGamepadAxisMovement(int,int) { return 0; }
bool IsMouseButtonPressed(int b) { return b==0 && mouse==1; }
bool IsMouseButtonDown(int b) { return b==0 && mouse==1; }
bool IsMouseButtonReleased(int b) { return b==0 && mouse==2; }
Vector2 GetMousePosition() { return pointer; }
Vector2 GetMouseDelta() { return delta; }
float GetMouseWheelMove() { return wheel; }
float GetFrameTime() { return 1.f/30; }

int main() {
    using A=ArcadeHangar::Action;
    using Flight=ArcadeHangar::Flight;
    // This test buys a hull. Never run its save path over a gameplay profile.
    if (!std::filesystem::exists(".open-deck-test") || std::filesystem::exists(savePaths::arcade)) return 1;
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1280,720,"Open Deck integration test");
    assert(IsWindowReady());
    LoadArcadeFont();
    LoadAllTextures();
    checkPortraits();
    checkDeckPilots();
    checkStairTraffic();
    InitShips();
    checkDeckWrecks();
    LoadGameData();
    shipSelection.InitShips();
    player.SetStarshipType(0);
    FlightDeck yard;
    CosmoXScreen workshop;
    ArcadeHangar home;
    home.Open(0);
    auto frame=[&](int k=0,int b=-1,int m=0) {
        key=k;button=b;mouse=m;
        BeginDrawing();
        auto action=home.Frame(yard,workshop,1280,720);
        EndDrawing();
        delta={};
        wheel=0;
        return action;
    };
    auto click=[&](Vector2 point){
        pointer=point;
        assert(frame(0,-1,1)==A::None);
        return frame(0,-1,2);
    };
    auto settle=[&](){for(int i=0;i<23;i++)assert(frame()==A::None);};
    assert(frame()==A::None);
    const auto* firstMission=home.WingMission();
    assert(wingMission::eligible(0,firstMission));
    assert(home.PreviewFlight()==Flight::WingLeader && home.SelectedFlight()==Flight::RiftFight);
    // A crew close-up consumes its own navigation, never a ship change or launch.
    assert(frame(KEY_P)==A::None && frame(KEY_RIGHT)==A::None);
    assert(frame(KEY_ESCAPE)==A::None);
    assert(frame(0,GAMEPAD_BUTTON_LEFT_TRIGGER_1)==A::None);
    assert(frame(0,GAMEPAD_BUTTON_LEFT_FACE_LEFT)==A::None);
    assert(frame(0,GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)==A::None);
    assert(click({455,600})==A::None && frame(KEY_ESCAPE)==A::None);
    assert(home.SelectedShip()==0 && home.WingMission()==firstMission && !home.InCrewHall());
    // Scroll the physical console and the open terminal without changing the gate.
    pointer={1040,444};wheel=1;frame();
    assert(home.PreviewFlight()==Flight::Asteroids && home.SelectedFlight()==Flight::RiftFight);
    frame(KEY_ENTER);
    wheel=-1;frame();
    assert(home.PreviewFlight()==Flight::WingLeader && home.SelectedFlight()==Flight::RiftFight);
    frame(KEY_ESCAPE);settle();
    constexpr int rb=GAMEPAD_BUTTON_RIGHT_TRIGGER_1,lb=GAMEPAD_BUTTON_LEFT_TRIGGER_1;
    auto waitHall=[&](int n){while(n--)assert(frame()==A::None);};
    // RB on the focused monitor enters the hall without cycling or assigning.
    frame(KEY_D);frame(0,rb);
    assert(home.InCrewHall() && home.PreviewFlight()==Flight::WingLeader);
    waitHall(45);
    assert(frame(KEY_Q)==A::None && frame(KEY_C)==A::None);
    frame(0,GAMEPAD_BUTTON_LEFT_FACE_RIGHT);frame(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    waitHall(28); // Boss Museum
    frame(KEY_RIGHT);frame(KEY_ENTER);
    frame(0,lb);waitHall(71); // One LB leaves the exhibit and returns to the pad.
    assert(!home.InCrewHall() && home.SelectedShip()==0 && home.WingMission()==firstMission);
    assert(home.PreviewFlight()==Flight::WingLeader && home.SelectedFlight()==Flight::RiftFight);
    frame(0,GAMEPAD_BUTTON_RIGHT_TRIGGER_2);
    assert(home.PreviewFlight()==Flight::RiftFight && home.SelectedShip()==0);
    frame(KEY_RIGHT);
    assert(home.PreviewFlight()==Flight::Classic && home.SelectedFlight()==Flight::RiftFight);
    assert(riftGear::cardsEnabled && home.WingMission()==firstMission);
    frame(KEY_ENTER);frame(0,rb);
    assert(!home.InCrewHall()); // A modal terminal owns its input.
    frame(KEY_ESCAPE);settle();
    auto depart=[&](Flight flight,bool skip) {
        assert(home.SelectedFlight()==flight);
        assert(frame(KEY_ENTER)==A::None); // No accidental skip on the next frame.
        for(int i=0;i<8;++i)assert(frame()==A::None);
        if(skip)assert(frame(KEY_SPACE)==A::Launch);
        else {
            for(int i=0;i<60;++i)assert(frame()==A::None);
            assert(frame()==A::None && frame()==A::Launch);
        }
        home.Open(home.SelectedShip());
        assert(frame()==A::None && home.SelectedFlight()==flight);
    };
    // The lit pad rim and outer gate rail are part of their respective targets.
    assert(click({640,616})==A::Shipyard);
    assert(click({236,147})==A::None);
    depart(Flight::RiftFight,false);
    for(float x:{51.f,417.f,866.f})assert(click({x,672})==A::None && !home.InCrewHall());
    // The old shortcut badge must not intercept clicks on the console below it.
    assert(click({1105,532})==A::None && !home.InCrewHall());
    assert(frame(KEY_ESCAPE)==A::None);settle();
    assert(click({1127,672})==A::None && home.InCrewHall()); // Starboard stairs.
    waitHall(12); // Reverse partway through the glide.
    frame(0,lb);waitHall(13);
    assert(!home.InCrewHall() && home.SelectedShip()==0);
    // Navigate down from Command, then confirm the stairs like any other station.
    frame(0,GAMEPAD_BUTTON_LEFT_FACE_RIGHT);frame(0,GAMEPAD_BUTTON_LEFT_FACE_DOWN);
    assert(!home.InCrewHall());
    assert(frame(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==A::None && home.InCrewHall());
    waitHall(44);frame(KEY_H);waitHall(44);
    assert(!home.InCrewHall() && home.SelectedFlight()==Flight::RiftFight);
    frame(0,GAMEPAD_BUTTON_LEFT_FACE_LEFT); // Stairs to Shipyard and back.
    frame(0,GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
    assert(frame(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==A::None && home.InCrewHall());
    frame(KEY_ESCAPE);
    assert(!home.InCrewHall());
    frame(KEY_D);frame(KEY_TAB);
    assert(frame(KEY_ENTER)==A::None && home.InCrewHall());
    frame(KEY_ESCAPE);
    assert(!home.InCrewHall());
    pointer={222,444};delta={1,0};frame();
    assert(frame(KEY_ENTER)==A::Workshop);
    pointer={15,564};delta={-207,120};frame();
    assert(frame(KEY_ENTER)==A::None); // A stale hover must not reopen CosmoX.
    depart(Flight::RiftFight,true);
    assert(frame(0,GAMEPAD_BUTTON_LEFT_FACE_RIGHT)==A::None);
    assert(frame(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==A::None);
    assert(frame(0,GAMEPAD_BUTTON_LEFT_FACE_UP)==A::None);
    assert(frame(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==A::History);
    home.Open(0);frame();
    assert(click({222,444})==A::Workshop);
    assert(frame(0,GAMEPAD_BUTTON_LEFT_FACE_LEFT)==A::None);
    assert(frame(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN)==A::Workshop);
    button=-1;
    playerCredits=1617; // Two unlocks and a balance too small for a third.
    assert(workshop.Open(home.SelectedShip()));
    auto paint=[&](int k) {
        key=k;mouse=0;
        BeginDrawing();
        bool back=workshop.Frame(1280,720);
        EndDrawing();
        return back;
    };
    assert(!paint(KEY_SPACE) && !paint(0));
    const auto tap=[&](int b) {
        button=b; assert(!paint(0));
        button=-1; assert(!paint(0));
    };
    constexpr int accept=GAMEPAD_BUTTON_RIGHT_FACE_DOWN,back=GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
    constexpr int right=GAMEPAD_BUTTON_LEFT_FACE_RIGHT,down=GAMEPAD_BUTTON_LEFT_FACE_DOWN;
    constexpr int next=GAMEPAD_BUTTON_RIGHT_TRIGGER_1;
    // A ship name saves independently of its design. Press A on the keypad.
    tap(GAMEPAD_BUTTON_RIGHT_FACE_UP);tap(accept);tap(GAMEPAD_BUTTON_MIDDLE_RIGHT);
    assert(arcadeCosmox::nickname(0)=="A" && playerCredits==1617);
    tap(accept);tap(next);tap(accept);tap(back); // Preview Crimson, cancel the purchase.
    assert(playerCredits==1617 && !arcadeCosmox::profile.owns(1));
    tap(accept);tap(down);tap(accept);
    assert(playerCredits==817 && arcadeCosmox::profile.owns(1));
    tap(next);tap(next);tap(right);tap(accept);tap(down);tap(accept);
    assert(playerCredits==17 && arcadeCosmox::profile.owns(cosmox::EffectKind::Exhaust,1));
    assert(!arcadeCosmox::equipped(0)); // Bought, still editing.
    tap(right);tap(accept);tap(back); // Cannot afford plasma rings.
    assert(playerCredits==17 && !arcadeCosmox::profile.owns(cosmox::EffectKind::Exhaust,2));
    tap(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);tap(accept);tap(GAMEPAD_BUTTON_MIDDLE_RIGHT);
    assert(arcadeCosmox::equipped(0) && arcadeCosmox::equipped(0)->exhaust==1);
    assert(!paint(KEY_ESCAPE) && paint(KEY_SPACE));
    assert(!std::filesystem::exists("build/cosmox/designs-v3.txt"));
    LoadGameData();
    assert(playerCredits==17 && arcadeCosmox::nickname(0)=="A");
    assert(arcadeCosmox::equipped(0) && arcadeCosmox::equipped(0)->exhaust==1);
    assert(!arcadeCosmox::equipped(2));
    home.Open(0);
    frame();
    assert(std::string(workshop.HullName())=="A");
    assert(click({1040,444})==A::None);
    auto terminalPress=[&](Vector2 point) {
        pointer=point;delta={1,0};
        return frame(0,-1,1);
    };
    assert(terminalPress({1110,608})==A::History);
    home.Open(0);frame();
    assert(frame(KEY_C)==A::Workshop && frame(KEY_Q)==A::None);
    depart(Flight::RiftFight,true);
    assert(click({1040,444})==A::None);
    assert(home.WingMission()==firstMission);
    assert(terminalPress({1198,557})==A::None && runDifficulty==RiftDifficulty::SURGE);
    assert(terminalPress({990,269})==A::None && home.SelectedFlight()==Flight::Classic);
    assert(!riftGear::cardsEnabled);
    settle();
    assert(frame(KEY_Q)==A::None);
    depart(Flight::Classic,true);
    assert(click({1040,444})==A::None);
    assert(terminalPress({995,335})==A::None && home.SelectedFlight()==Flight::Asteroids);
    assert(!riftGear::cardsEnabled && home.WingMission()==firstMission);
    // Selecting a flight only assigns it. The gate performs the launch.
    settle();
    assert(click({640,168})==A::None);
    depart(Flight::Asteroids,true);
    assert(frame(KEY_D)==A::None && frame(KEY_ENTER)==A::None);
    assert(frame(KEY_DOWN)==A::None && frame(KEY_ENTER)==A::None);
    assert(home.SelectedFlight()==Flight::WingLeader);
    assert(frame(KEY_H)==A::None && home.InCrewHall());
    waitHall(44);
    assert(click({462,346})==A::None); // Black Box, no logs in this test profile
    waitHall(27);frame(KEY_ESCAPE);waitHall(27);
    assert(home.InCrewHall());
    frame(0,lb);waitHall(45);
    assert(!home.InCrewHall() && home.WingMission()==firstMission);
    assert(runDifficulty==RiftDifficulty::SURGE && std::string(workshop.HullName())=="A");
    assert(home.SelectedFlight()==Flight::WingLeader && frame(KEY_ENTER)==A::None);
    depart(Flight::WingLeader,true);
    assert(click({1040,444})==A::None && terminalPress({847,608})==A::CompareShips);
    wingLeaderChallenge=true;
    shipSelection.SetInitialShip(0,runDifficulty,firstMission);
    assert(shipSelection.GetWingMission()==firstMission);
    auto nextFaction=[&](){
        key=KEY_TAB;mouse=0;
        assert(shipSelection.Update()==ShipSelection::Action::None);
        const bool sameTarget=wingMission::eligible(shipSelection.GetSelectedShip(),firstMission);
        assert(shipSelection.GetWingMission()==(sameTarget?firstMission:nullptr));
    };
    nextFaction();nextFaction();nextFaction();
    assert(shipSelection.GetWingMission()==firstMission);
    // A new target in Compare requires selection and a separate launch input.
    nextFaction();
    if(shipSelection.GetWingMission())nextFaction();
    assert(!shipSelection.GetWingMission());
    key=KEY_ENTER;
    assert(shipSelection.Update()==ShipSelection::Action::None);
    assert(wingMission::eligible(shipSelection.GetSelectedShip(),shipSelection.GetWingMission()));
    assert(shipSelection.Update()==ShipSelection::Action::Launch);
    assert(home.WingMission()==firstMission); // Browsing cannot update the deck on its own.
    wingLeaderChallenge=false;
    key=0;
    home.LaunchFromSelection(5);
    assert(frame()==A::None && starshipType==5 && home.SelectedShip()==0 && !IsShipUnlocked(5));
    depart(Flight::WingLeader,true);
    assert(starshipType==0 && !IsShipUnlocked(5));
    // Comparing the equipped hull must not recolour its shared model.
    shipSelection.SetInitialShip(0);
    const auto& hull=yard.GetPlayableHull(0);
    assert(hull.meshCount>0);
    const auto shader=hull.materials[0].shader.id;
    shipSelection.RenderPreviews(yard);
    BeginDrawing();
    shipSelection.Draw();
    EndDrawing();
    assert(hull.materials[0].shader.id==shader);
    shipSelection.UnloadPreviews();
    // Enter the Academy from an accepted posting. Training starts immediately,
    // and returning to a lesson must not rotate the offer or reassign the gate.
    const auto assignedDifficulty=runDifficulty;
    academy::completedLessons=1u<<academy::FirstFlight;
    assert(frame(KEY_D)==A::None && frame(KEY_ENTER)==A::None);
    assert(frame(KEY_DOWN)==A::None && frame(KEY_ENTER)==A::None);
    assert(home.SelectedLesson()==academy::Evasive);
    assert(terminalPress({990,486})==A::Train && home.SelectedLesson()==academy::Engineering);
    home.OpenAcademy(0,home.SelectedLesson());frame();
    assert(frame(0,down)==A::None && frame(0,accept)==A::Train && home.SelectedLesson()==academy::Final);
    home.OpenAcademy(0,academy::Final);frame();
    assert(frame(KEY_DOWN)==A::None && frame(KEY_ENTER)==A::Train && home.SelectedLesson()==academy::FirstFlight);
    home.OpenAcademy(0,academy::FirstFlight);frame();
    assert(frame(0,back)==A::None);
    assert(terminalPress({990,503})==A::None && home.SelectedLesson()==academy::Evasive);
    assert(terminalPress({1205,95})==A::None && frame(KEY_ESCAPE)==A::None);
    assert(home.SelectedFlight()==Flight::WingLeader && home.WingMission()==firstMission);
    assert(home.SelectedShip()==0 && runDifficulty==assignedDifficulty && !riftGear::cardsEnabled);
    assert(frame(KEY_ESCAPE)==A::Back);

    // A real landing rotates the offer and restores the previous regular flight.
    writeRecording();
    home.Open(0,true);frame();
    assert(home.WingMission()!=firstMission && home.PreviewFlight()==Flight::WingLeader);
    assert(home.SelectedFlight()==Flight::Asteroids);
    frame(KEY_D);frame(KEY_ENTER);
    pointer={985,460};delta={1,0};frame();
    frame(KEY_ESCAPE);
    assert(home.SelectedFlight()==Flight::Asteroids);
    assert(frame(KEY_Q)==A::None);
    depart(Flight::Asteroids,true);
    // Only an explicit press on this posting assigns it. Changing to a ship
    // from its faction then posts a new offer without accepting it.
    frame(KEY_D);frame(KEY_ENTER);
    assert(terminalPress({985,460})==A::None && home.SelectedFlight()==Flight::WingLeader);
    const auto* accepted=home.WingMission();
    const int ally=accepted->rival==ShipAllegiance::EMPIRE?2:9;
    home.Open(ally);frame();
    assert(home.WingMission()!=accepted && home.SelectedFlight()==Flight::Asteroids);
    assert(home.PreviewFlight()==Flight::WingLeader && wingMission::eligible(ally,home.WingMission()));
    home.Open(0);frame();

    // The first paid ship is skipped until the player buys it.
    assert(!IsShipUnlocked(1));
    frame(0,GAMEPAD_BUTTON_RIGHT_TRIGGER_2);settle();
    assert(home.SelectedShip()==2 && starshipType==2);
    assert(click({320,38})==A::None && home.InCrewHall());
    waitHall(44);
    assert(click({462,346})==A::None); // The Recorder refreshes its list after landing.
    waitHall(27);
    const std::filesystem::path saved="playtest-logs/exports/run-1-rift-1";
    assert(!std::filesystem::exists(saved));
    assert(frame(KEY_E)==A::None);
    assert(std::filesystem::file_size(saved/"flight.csv")==std::filesystem::file_size("playtest-logs/run-1-rift-1.csv"));
    assert(std::filesystem::file_size(saved/"report.txt")>0);
    for (auto file:{"progression.csv","wave-entries.csv","picks.csv"}) {
        std::ifstream data(saved/file);
        std::string header,first;
        assert(std::getline(data,header) && std::getline(data,first) && !first.empty());
    }
    // Playback -> Career -> wave risk -> matching replay. Back keeps the
    // same report open, with a separate export from the individual flight.
    frame(0,down); frame(0,accept); waitHall(3);
    frame(0,GAMEPAD_BUTTON_LEFT_FACE_LEFT);
    frame(0,down); frame(0,accept); frame(0,back);
    // Recent form opens the exact recording. Even this ten-second run
    // supports viewing a single interval and returning to the chart.
    assert(click({1000,205})==A::None);
    frame(0,down); frame(0,accept);
    assert(click({1200,115})==A::None);
    frame(0,accept); frame(0,back); frame(0,back);
    assert(click({1080,42})==A::None);
    bool exportedCareer=false;
    for (const auto& entry:std::filesystem::directory_iterator("playtest-logs/exports")) {
        if (entry.path().filename().string().rfind("career-",0)!=0) continue;
        for (auto file:{"results.csv","deaths.csv","waves.csv","report.txt"})
            assert(std::filesystem::file_size(entry.path()/file)>0);
        exportedCareer=true;
    }
    assert(exportedCareer);
    assert(frame(0,back)==A::None && home.InCrewHall());
    assert(frame(KEY_ESCAPE)==A::None);waitHall(27);
    assert(home.InCrewHall());
    frame(0,lb);waitHall(44);
    assert(!home.InCrewHall() && home.SelectedShip()==2 && starshipType==2);
    frame(0,GAMEPAD_BUTTON_LEFT_TRIGGER_2);settle();
    assert(home.SelectedShip()==0);
    assert(click({640,414})==A::Shipyard);
    playerCredits=GetShipCreditCost(1)+123;
    yard.OpenPicker(0);
    key=KEY_RIGHT;assert(!yard.Update());
    key=KEY_ENTER;assert(!yard.Update()&&!IsShipUnlocked(1));
    yard.OpenShipyard(0);
    key=KEY_RIGHT;assert(!yard.Update());
    key=KEY_ENTER;assert(!yard.Update()&&IsShipUnlocked(1)&&playerCredits==123);
    assert(yard.Update() && yard.PickedShip()==1 && playerCredits==123);
    home.Open(yard.PickedShip());frame();
    assert(home.SelectedShip()==1 && starshipType==1);
    const auto* previous=home.WingMission();
    home.Open(0,true,true);frame();settle();
    assert(home.WingMission()!=previous && wingMission::eligible(0,home.WingMission()));
    assert(home.SelectedFlight()==Flight::Asteroids && home.PreviewFlight()==Flight::WingLeader);
    frame(KEY_RIGHT);settle();
    assert(home.SelectedShip()==1 && starshipType==1);
    SaveGameData();
    academy::completedLessons=0;
    LoadGameData();
    assert(academy::completedLessons==(1u<<academy::FirstFlight));
    assert(starshipType==1 && IsShipUnlocked(1) && playerCredits==123);
    assert(arcadeCosmox::profile.owns(1) && arcadeCosmox::equipped(0)->exhaust==1);
    assert(arcadeCosmox::nickname(0)=="A" && !arcadeCosmox::equipped(1));
    assert(!riftGear::cardsEnabled);
    home.Unload();
    home.Open(1); frame();
    assert(home.SelectedFlight()==Flight::Classic);
    frame(KEY_D);frame(KEY_ENTER);frame(KEY_UP);frame(KEY_ENTER);
    assert(home.SelectedFlight()==Flight::RiftFight && riftGear::cardsEnabled);
    workshop.Unload();
    home.Unload();
    yard.Unload();
    for(const auto& person:flightCrew::roster)assert(person.portrait->id);
    UnloadAllTextures();
    for(const auto& person:flightCrew::roster)assert(!person.portrait->id);
    flightCrew::load();
    checkPortraits();
    flightCrew::unload();
    flightCrew::unload();
    for(const auto& person:flightCrew::roster)assert(!person.portrait->id);
    UnloadArcadeFont();
    CloseWindow();
    std::puts("Open Deck stations, launch routes, CosmoX, owned hulls, Shipyard and profile persistence passed");
}
