#include "effects.hpp"
#include "enemies.hpp"
#include "textures.hpp"
#include "vexDrones.hpp"
#include "engineExhaust.hpp"
#include "globals.hpp"
#include "campaign.hpp"
#include "playtestLog.hpp"
#include "campaignStyle.hpp"
#include "sectorMap.hpp"
#include "arcadeInput.hpp"
#include "audio.hpp"
#include "flightDeck.hpp"
#include <cmath>
#include <random>

namespace campaign {
namespace {
constexpr float resultDuration=2.f;

int navigation() {
    bool next = IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN);
    bool prev = IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_UP);
    return int(next)-int(prev);
}

struct List {
    int x, y, width, height, step, count;
    int top(int i) const { return y + step*i; }
    int hit(Vector2 p) const {
        for (int i=0; i<count; ++i)
            if (CheckCollisionPointRec(p,{float(x),float(top(i)),float(width),float(height)})) return i;
        return -1;
    }
};
constexpr List factions{52,233,527,136,152,playableFactionCount}, choices{52,275,485,76,88,2},
    fleetOptions{52,275,485,76,96,2}, pauseOptions{477,325,486,76,86,2};

void row(List list, int index, const char* name, const char* detail, bool selected, Color accent=mint) {
    const int x=list.x, y=list.top(index);
    DrawRectangle(x,y,list.width,list.height,selected ? accent : Color{21,37,36,245});
    if (selected) DrawRectangle(x+12,y+20,4,36,ink);
    label(name,x+28,y+12,25,selected ? ink : paper);
    label(detail,x+29,y+45,16,selected ? ink : muted);
}

void footer(const char* action, const char* back, Color accent=mint) {
    bool pad = ArcadePad() >= 0;
    DrawRectangle(0,746,1440,64,ink);
    DrawRectangle(0,746,1440,1,steel);
    label(TextFormat("%s   %s",pad ? PAD_EAST_TEXT : "Backspace",back),36,769,18,muted);
    if (action) right(TextFormat("%s   %s",pad ? PAD_SOUTH_TEXT : "Enter",action),1404,767,21,accent);
}

void emblem(int x,int y,Emblem symbol,Color color) {
    if (symbol==Emblem::Cross) { cross(x,y,19,color); return; }
    if (symbol==Emblem::Claws) { drawClaws(x,y,31,color); return; }
    for (int i=-1;i<=1;++i) {
        int h=i==0 ? 33 : 23;
        DrawRectangle(x+i*13-4,y+12-h,9,h,color);
    }
    DrawRectangle(x-17,y+15,35,4,color);
}

constexpr Rectangle headerBack{12,12,60,60};
constexpr Rectangle huntLaunchButton{63,628,277,63}, huntHangarButton{353,628,197,63};

void header(const Profile& p, int slot, const char* title, bool showBack=false, int round=0) {
    const auto& style=styleFor(p.faction);
    const Color accent=style.accent;
    DrawRectangle(0,0,1440,84,ink);
    if (showBack) {
        DrawLineEx({48,31},{37,42},3,accent);
        DrawLineEx({37,42},{48,53},3,accent);
        DrawRectangle(76,21,1,42,steel);
    }
    const int offset=showBack ? 65 : 0;
    emblem(53+offset,42,style.emblem,accent);
    label(title,94+offset,14,30);
    label(TextFormat("%s    /    SLOT  %02d     ·     ROUND  %03d",TextToUpper(style.name),
                     slot+1,round ? round : p.map.rounds+1),95+offset,51,15,accent);
    auto balance=[](int x,const char* name,int amount,Color color) {
        right(name,x,17,14,muted);
        right(TextFormat("%d",amount),x,38,amount>=100000000 ? 17 : 22,color);
    };
    balance(978,"CREDITS",p.credits,paper);
    balance(1120,"SCRAP",p.scrap,amber);
    balance(1262,"AETHER",p.aether,violet);
    balance(1404,"VEILSTONE",p.stone,ice);
    DrawRectangle(0,82,1440,2,steel);
}

const char* nextTurn(const Profile& p) {
    if (p.map.phase==Side::Friendly) return "Your turn";
    const Faction actor=p.factionFor(p.map.phase);
    if (actor==Faction::Outcasts) return "Outcasts' turn";
    return actor==Faction::Foundry ? "Foundry's turn" : "Relay's turn";
}

void drawFactions(int selected,int slot,const char* back) {
    const Color accent=factionStyles[selected].accent;
    label(TextFormat("NEW CAMPAIGN    /    01 OF 03    /    SLOT  %02d",slot+1),53,89,17,accent);
    label("Choose your faction",50,122,42);
    label("Your faction stays with this save.",53,182,18,muted);
    for (int i=0;i<factions.count;++i) {
        const bool active=i==selected;
        const auto& style=factionStyles[i];
        const auto ships=squadron(static_cast<Faction>(i));
        const Color color=style.accent;
        const int x=factions.x,y=factions.top(i);
        DrawRectangle(x,y,factions.width,factions.height,active ? color : Color{17,31,32,245});
        emblem(x+49,y+42,style.emblem,active ? ink : color);
        label(style.name,x+93,y+24,29,active ? ink : paper);
        label(TextFormat("%s   /   %s",shipFor(ships.lead).name.c_str(),shipFor(ships.wing).name.c_str()),
              x+94,y+69,18,active ? ink : paper);
        label(TextFormat("%s   ·   Pilot %s",style.fleet,pilotFor(static_cast<Faction>(i),0).name),
              x+94,y+98,16,active ? ink : muted);
    }
    const bool relay=selected==int(Faction::Relay), foundry=selected==int(Faction::Foundry);
    label(relay ? "Use Aether to take lasers and radar to level 4." :
          foundry ? "Fit level 4 hulls, engines and bomb bays." :
          "Salvage wrecks and fill four berths from the start.",53,685,16,accent);
    label(TextFormat(relay ? "Early assault    /    Hold %d regions and %d rescue stations" :
                     foundry ? "Early assault    /    Hold %d regions and %d mines" :
                     "Early assault    /    Hold %d regions and recover %d wrecks",
                     assaultMinRegions,factionGoal(Faction(selected))),53,713,15,paper);
    footer("Choose commander",back,accent);
}

void drawVexDossier(const HuntResult* report) {
    constexpr int x=609, y=116, width=796, height=166;
    const auto outcast=styleFor(Faction::Outcasts).accent;
    DrawRectangle(x,y,width,height,{17,16,25,240});
    DrawRectangle(x,y,width,3,outcast);
    if (captainVexPortrait.id)
        DrawTextureEx(captainVexPortrait,{x+13,y+13},0,140.f/captainVexPortrait.width,WHITE);
    else drawClaws(x+83,y+83,52,outcast);
    const int left=x+176;
    drawClaws(left+10,y+30,16,outcast);
    label("OUTCASTS    /    THE SCRAP KING",left+29,y+21,16,outcast);
    label(RAIDER_CAPTAIN_NAME,left,y+46,32);
    if (report && report->wave>RAIDER_HUNT_WAVES) {
        label(TextFormat("Salvage drones destroyed    %d / %d",report->dronesDestroyed,vex::droneCount),left,y+96,19);
        label(TextFormat("Hull repaired by drones    %d HP",report->captainRepaired),left,y+124,18,amber);
    } else {
        label("He built his Jackdaw from other pilots' wrecks.",left,y+94,18);
        label("Shoot his drones before they turn scrap into repairs.",left,y+124,17,amber);
    }
}

void drawHunt(const Profile& profile, int slot, const HuntResult* report, int credits, int scrap) {
    const auto accent=styleFor(profile.faction).accent;
    const bool pad=ArcadePad()>=0;
    header(profile,slot,report ? "RAIDER HUNT   /   DEBRIEF" : "ARCADE CONTRACT",true);
    drawVexDossier(report);
    DrawRectangle(35,116,544,605,dark);
    DrawRectangle(35,116,544,3,accent);
    if (!report) {
        drawClaws(79,162,22,styleFor(Faction::Outcasts).accent);
        label("ROGUE OUTCASTS",110,154,16,styleFor(Faction::Outcasts).accent);
        label("Raider Hunt",62,191,43);
        label(TextFormat("Survive %d waves. Squadrons grow to 6.",RAIDER_HUNT_WAVES),64,254,20);
        label(TextFormat("Evade the guard and defeat %s.",RAIDER_CAPTAIN_NAME),64,282,20);
        label("ARCADE FLIGHT",64,333,15,accent);
        label("Your ship auto-fires. Arena edges wrap around.",64,363,18);
        label("Aim at raiders to direct your escorts.",64,391,18);
        label("Dodge asteroids. Ramming allies hurts both.",64,419,18);
        label("Collect scrap to draft temporary upgrades.",64,447,18);
        label(TextFormat("%d CR  +  all scrap on victory",huntCredits),64,508,22,amber);
        label("Keep half your scrap on defeat. Aborting pays nothing.",64,546,15,muted);
    } else {
        label(report->aborted ? "CONTRACT ABORTED" : report->won ? "CONTRACT COMPLETE" :
              "CONTRACT FAILED",64,154,16,report->won ? accent : amber);
        label(TextFormat("%s %s",RAIDER_CAPTAIN_NAME,report->won ? "defeated" : "escaped"),62,191,36);
        const int seconds=int(report->seconds);
        const char* phase=report->wave>RAIDER_HUNT_WAVES ? "Captain encounter" :
                          TextFormat("Wave %d of %d",report->wave,RAIDER_HUNT_WAVES);
        label(TextFormat("%d:%02d   /   %s",seconds/60,seconds%60,phase),64,254,20,muted);
        auto stat=[](const char* name,int value,int y,Color color=paper) {
            label(name,64,y,19,muted);
            right(TextFormat("%d",value),548,y,20,color);
        };
        stat("Squadron kills",report->kills,314);
        stat("Upgrades drafted",report->drafts,351);
        stat("Disabled escorts recovered",report->disabled,388);
        DrawRectangle(64,438,485,1,steel);
        stat("Credits earned",credits,464,accent);
        stat("Scrap banked",scrap,501,amber);
        label(report->aborted ? "Aborting forfeits all rewards." :
              report->won ? "Your squadron secured the bounty." :
              TextFormat("You kept half of the %d scrap collected.",report->scrap),64,546,16,muted);
    }
    label("All ships and gear return. No campaign turn passes.",64,575,16,accent);
    DrawRectangleRec(huntLaunchButton,accent);
    centre(TextFormat("%s    %s",pad ? PAD_SOUTH_TEXT : "Enter",report ? "Fly again" : "Launch"),201,648,21,ink);
    DrawRectangleRec(huntHangarButton,steel);
    centre(pad ? PAD_WEST_TEXT "    Hangar" : "F    Hangar",451,649,19);

    // Leave the lead hull visible above a compact roster of the pilots actually flying.
    const auto wings=profile.escorts();
    const int count=1+int(wings.size());
    for (int i=0;i<count;++i) {
        const int x=1405-(count-i)*199;
        const auto& berth=profile.berths[i ? wings[i-1].berth : profile.leadBerth()];
        const auto& craft=craftFor(profile.faction,berth.craft);
        const int training=i ? wings[i-1].training : 0;
        const auto fit=resolveLoadout(craft,berth.upgrades,berth.loadout,training);
        DrawRectangle(x,619,192,102,dark);
        DrawRectangle(x,619,192,3,i ? steel : accent);
        label(i ? pilotFor(profile.faction,berth.pilot).callsign : "LEAD",x+14,635,14,accent);
        label(shipFor(craft).name.c_str(),x+14,660,17);
        label(TextFormat("%d HP   /   %d DMG",berth.upgrades.maxHull(craft,training),fit.volley),x+14,689,15,muted);
    }
    footer(nullptr,"Bridge",accent);
    right(pad ? PAD_NORTH_TEXT "   Flight controls" : "C   Flight controls",1404,769,18,muted);
}
}

bool Command::flying() const { return page == Mission || page == Pause; }

void Command::updateAudio() const {
    PauseRadioVoice(page==Pause || controls);
    UpdateBoostAudio(page==Mission && !flight.failed,flight.boosting,flight.stalled,flight.boost);
}

void Command::refreshSlot(int index) {
    auto& entry=slots[index];
    if (entry.unsaved) return; // Keep unsaved progress in memory if the disk is unavailable.
    entry.profile={};
    entry.state=loadSlot(index,entry.profile);
}

void Command::refreshSlots() {
    for (int i=0;i<slotCount;++i) refreshSlot(i);
}

bool Command::enterSlot(int index,bool create,bool fromList) {
    if (index<0 || index>=slotCount) return false;
    // A file may have changed since the menu first displayed its preview.
    refreshSlot(index);
    if (slots[index].state!=(create ? SlotState::Empty : SlotState::Occupied)) return false;

    slot=index;
    fromCampaigns=fromList;
    noticeTime=0;
    controls=false;
    if (create) {
        factionChoice=commanderChoice=shipChoice=0;
        page=ChooseFaction;
    } else openCampaign();
    return true;
}

void Command::leaveCampaign() {
    if (slots[slot].unsaved) save();
    refreshSlot(slot);
    noticeTime=0;
}

void Command::selectOpening() {
    const auto& profile=slots[slot].profile;
    const Target target=profile.map.opening(profile.home);
    region=target.region;
    area=target.area;
}

void Command::suggestNextMission() {
    const auto& p=slots[slot].profile;
    if (!p.charted(region)) selectOpening();
    // Don't strand the player on a replay after a capture. Keep a failed
    // attempt selected for a retry and leave deliberate replays available.
    const auto& sites=p.map.regions[region].areas;
    if (sites[area]!=Side::Friendly || p.map.won()) return;
    int best=maxDifficulty+1;
    for (int a=0; a<areasPerRegion; ++a) {
        if (sites[a]!=Side::Neutral) continue;
        const auto op=p.operation(region,a);
        if (op.difficulty<best) {
            best=op.difficulty;
            area=a;
        }
    }
}

void Command::openCampaign() {
    station=missionsStation;
    fleetChoice=pauseRow=0;
    missionView=MissionView::Brief;
    selectOpening();
    noticeTime=0;
    page=BridgeHome;
    const auto& profile=slots[slot].profile;
    if (profile.map.phase!=Side::Friendly) continueRound();
    else {
        suggestNextMission();
        // Offer the first free project before launch and restore unanswered discoveries.
        if (profile.researchPromptPending()) openResearch();
    }
}

void Command::openResearch(Tech focus) {
    const auto& profile=slots[slot].profile;
    researchOrigin=page;
    page=Research;
    noticeTime=0;
    if (profile.researchPromptPending()) research.prompt(profile);
    else research.open(profile,focus);
}

void Command::continueRound() {
    response=0;
    resultTime=0;
    auto& profile=slots[slot].profile;
    if (profile.map.phase==Side::Friendly) {
        station=missionsStation;
        if (page!=Deployment) {
            missionView=MissionView::Brief;
            suggestNextMission();
        }
        page=Operations;
        // Finish the debrief and both rival turns, including any raids, first.
        if (profile.researchPromptPending()) openResearch();
        return;
    }
    // The map and save stay unchanged until arrival. Reopening an attack
    // that already reached our territory goes straight to its briefing.
    turn=profile.previewAI();
    fleetMove={};
    if (profile.map.defending()) fleetMove.elapsed=FleetMove::revealTime;
    else if (turn.target.valid()) fleetMove.start(profile,turn);
    else {
        turn=profile.advanceAI();
        save();
    }
    page=FactionTurn;
}

bool Command::routineResult() const {
    const auto& entry=slots[slot];
    const auto& map=entry.profile.map;
    if (page!=FactionTurn || fleetMove.travelling() || entry.unsaved || map.defending() || map.won()) return false;
    if (!turn.target.valid()) return true;
    const auto& region=map.regions[turn.target.region];
    // Let players review battles, defences and any change in regional control.
    if (turn.previousOwner!=region.owner()) return false;
    return turn.actor==Side::Friendly || turn.previousSite==Side::Neutral;
}

void Command::save() {
    slots[slot].unsaved=!saveSlot(slot,slots[slot].profile);
}
Profile* Command::takeRaiderLaunch() {
    if (page!=HuntLaunch) return nullptr;
    page=HuntActive;
    return &slots[slot].profile;
}

void Command::finishRaiderHunt(const HuntResult& result) {
    if (page!=HuntActive) return;
    auto& profile=slots[slot].profile;
    huntResult=result;
    const int beforeCredits=profile.credits, beforeScrap=profile.scrap;
    profile.bankRaiderHunt(result);
    rewards={profile.credits-beforeCredits,0,0,profile.scrap-beforeScrap,0};
    if (rewards.credits || rewards.scrap) save();
    page=HuntReport;
}

void Command::unload() {
    for (int i=0;i<slotCount;++i)
        if (slots[i].unsaved) saveSlot(i,slots[i].profile);
    unloadTerritoryChart();
    bridge.unload();
    creatures.unload();
    starRift.unload();
    if (veilTear.id) UnloadTexture(veilTear);
    veilTear = {};
    if (mineRig.id) UnloadTexture(mineRig);
    mineRig = {};
}
void Command::depart() {
    const auto& profile=slots[slot].profile;
    const auto& map=profile.map;
    if (map.defending()) {
        region=map.pending.region;
        area=map.pending.area;
    }
    const auto& sector=map.regions[region];
    turn={Side::Friendly,{region,area},sector.areas[area],sector.owner(),map.rounds+1};
    fleetMove.start(profile,turn);
    noticeTime=0;
    page=Deployment;
}
void Command::deploy(bool finale) {
    const auto& profile=slots[slot].profile;
    const auto seed=73u + 2654435761u*profile.sorties + region*areasPerRegion + area;
    if (!(finale ? profile.launchFinale(flight,seed) : profile.launch(flight,region,area,seed))) {
        continueRound();
        return;
    }
    noticeTime=0;
    region=flight.operation.region;
    area=flight.operation.area;
    InitEffects();
    if (flight.mineMission()) {
        if (!mineRig.id) mineRig=LoadTexture("texture/aether-mine.png");
    } else creatures.load();
    starRift.load();
    if (!veilTear.id) {
        veilTear = LoadTexture("texture/veil-tear.png");
        if (veilTear.id) SetTextureFilter(veilTear,TEXTURE_FILTER_POINT);
    }
    StartCampaignPlaytestLog(flight,seed);
    radio.StartCampaign(flight);
    bursts.clear();
    deathDelay=0;
    orders={};
    aborted = false;
    page = Mission;
}
void Command::finish(bool abandon) {
    aborted = abandon;
    auto& p=slots[slot].profile;
    const auto previous=p.researchTiers;
    const int credits=p.credits, aether=p.aether, stone=p.stone, scrap=p.scrap;
    // A relic can unlock Scrap sorting after this sortie has already paid out.
    const int salvaged=flight.salvaged*(wreckScrap+p.bonus(ResearchBonus::WreckScrap));
    turn=p.settle(flight,abandon);
    rewards={p.credits-credits,p.aether-aether,p.stone-stone,p.scrap-scrap,salvaged};
    LogCampaignPlaytestEvent(flight,"settlement","depot",rewards.credits,rewards.aether,rewards.stone,rewards.scrap);
    FinishPlaytestLog(abandon ? "abandoned" : flight.extracted ? "extracted" :
                      flight.leftEarly() ? "left_early" : flight.mineLost() ? "mine_lost" : "death");
    for (int i=0;i<int(previous.size());++i)
        if (previous[i]<p.researchTiers[i]) rewards.discovery=techAt(p.faction,i,previous[i]);
    save();
    PlaySfx(flight.extracted ? SfxId::UPGRADE_SELECT : SfxId::GAME_OVER);
    if (abandon) radio.Stop();
    else radio.Debrief(flight.extracted);
    page = Report;
}

bool Command::update(const FlightDeck& deck) {
    if (page==HuntLaunch || page==HuntActive) return false;
    float dt = std::min(.1f,GetFrameTime());
    noticeTime -= dt;
    const Vector2 mouse{GetMouseX()/uiScale,GetMouseY()/uiScale};
    const bool click=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    const bool hangar=page==Fleet && fleet.inHangar();
    const bool hunt=page==HuntBrief || page==HuntReport;
    const bool hasFooter=!flying() && !hangar;
    const bool back=BackPressed()
        || (hasFooter && click && mouse.y>=746 && mouse.x<380)
        || ((hangar || hunt || page==FleetHub || page==Research || page==Market) && click && CheckCollisionPointRec(mouse,headerBack));
    const bool help=IsKeyPressed(KEY_C) || (hunt && click && mouse.y>=746 && mouse.x>1100) ||
        ((controls || (page!=Operations && page!=Research && page!=Market && !(page==Fleet && fleet.fitting()))) &&
         PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP));
    if (controls) {
        if (help || click || ConfirmPressed() || back || PausePressed()) controls=false;
        return false;
    }
    if (help && page!=Mission) {
        if (hangar) fleet.cancelDrag();
        controls=true;
        return false;
    }
    if (page==BridgeHome && (IsKeyPressed(KEY_H) || PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1) ||
                             (click && CheckCollisionPointRec(mouse,raiderHuntButton)))) {
        page=HuntBrief;
        noticeTime=0;
        PlaySfx(SfxId::MENU_CONFIRM);
        return false;
    }
    if (hunt) {
        if (back) page=BridgeHome;
        else if (IsKeyPressed(KEY_F) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT) ||
                 (click && CheckCollisionPointRec(mouse,huntHangarButton))) {
            fleetOrigin=HuntBrief;
            fleet.open(slots[slot].profile,false);
            page=Fleet;
        } else if (ConfirmPressed() || (click && CheckCollisionPointRec(mouse,huntLaunchButton))) {
            page=HuntLaunch;
        } else return false;
        if (!back) PlaySfx(SfxId::MENU_CONFIRM);
        return false;
    }
    if (page==Deployment || page==Report || page==FactionTurn) {
        const bool confirm=ConfirmPressed() || (click && mouse.y>=746 && mouse.x>1030);
        if (page==Deployment) {
            // Only launch on arrival. Back restores the selection or pending defence.
            if (back) continueRound();
            else if (fleetMove.update(dt,confirm)) deploy();
            return false;
        }
        if (page==FactionTurn && !back && fleetMove.update(dt,confirm)) {
            turn=slots[slot].profile.advanceAI();
            save();
            PlaySfx(turn.attackPower ? SfxId::EXPLOSION_SMALL : SfxId::MENU_CONFIRM);
            return false; // A skip reveals this result, never the next faction's move.
        }
        auto& current=slots[slot].profile;
        if (page==FactionTurn && current.map.defending() && !fleetMove.travelling()) {
            const int old=response;
            response=(response+navigation()+3)%3;
            for (int i=0;click && i<3;++i)
                if (CheckCollisionPointRec(mouse,defenceAction(i))) response=i;
            if (response!=old) PlaySfx(SfxId::MENU_NAVIGATE);
        }
        if (page==Report) radio.Tick(dt);
        if (!back && !confirm) {
            if (routineResult()) {
                resultTime+=dt;
                if (resultTime>=resultDuration) continueRound();
            }
            return false;
        }
        if (page==Report) radio.Stop();
        const auto& map=slots[slot].profile.map;
        if (back) {
            leaveCampaign();
            return true;
        } else if (page==Report && flight.operation.finale) {
            // An assault targets the mothership, not an individual site.
            continueRound();
        } else if (page==Report) {
            // The flight is already settled and saved. Reveal its result before
            // allowing another faction to move.
            fleetMove={};
            resultTime=0;
            page=FactionTurn;
        } else if (map.defending()) {
            if (!response) depart();
            else {
                const auto result=current.respond(response==1);
                if (result.actor==Side::Neutral) return false;
                turn=result;
                fleetMove={};
                save();
                PlaySfx(SfxId::MENU_CONFIRM);
            }
        } else continueRound();
        return false;
    }
    if (page==Mission) {
        if (flight.failed) {
            tickFlight(dt);
            return false;
        }
        if (PausePressed() || (back && !orders.open())) {
            orders={};
            LogCampaignPlaytestEvent(flight,"pause","opened");
            page=Pause;
            pauseRow=0;
            return false;
        }
        orders.update(flight,dt,back,click,mouse);
        tickFlight(dt);
        return false;
    }
    int step=navigation();
    if (page==Market) {
        if (back) page=BridgeHome;
        else if (IsKeyPressed(KEY_M) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP) ||
                 (click && CheckCollisionPointRec(mouse,equipmentShopButton))) {
            fleetOrigin=Market;
            fleet.open(slots[slot].profile,false);
            fleet.openEquipment(slots[slot].profile);
            page=Fleet;
        } else if (market.update(slots[slot].profile,step,click,mouse)) save();
        return false;
    }
    if (page==Research) {
        auto& profile=slots[slot].profile;
        const bool prompted=profile.researchPromptPending();
        if (back) {
            if (prompted && !research.choosing()) research.returnToProjects(profile);
            else {
                if (prompted) {
                    profile.dismissResearchPrompt();
                    save();
                }
                page=researchOrigin;
            }
        } else if (research.update(profile,step,click,mouse)) {
            save();
            if (profile.researchPromptPending()) research.prompt(profile);
            else if (prompted) page=researchOrigin;
        }
        return false;
    }
    if (((page==BridgeHome || page==Operations) && IsKeyPressed(KEY_T)) ||
        (page==Operations && click && showMissionResearch(slots[slot].profile) &&
         CheckCollisionPointRec(mouse,missionResearchButton))) {
        openResearch();
        PlaySfx(SfxId::MENU_CONFIRM);
        return false;
    }
    if (!step && (page==BridgeHome || (page==Fleet && !fleet.fitting()) || page==FleetHub ||
                  page==ChooseCommander || page==EditCommander || page==ChooseShip)) {
        if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) step=1;
        if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT)) step=-1;
    }
    if (page==Fleet) {
        const bool confirm=ConfirmPressed() || (hasFooter && click && mouse.y>=746 && mouse.x>1030);
        auto result=fleet.update(slots[slot].profile,step,confirm,back,click,mouse,dt,
                                 IsMouseButtonDown(MOUSE_BUTTON_LEFT),&deck);
        if (result==FleetMenu::Result::ViewResearch) openResearch(fleet.moduleResearch(slots[slot].profile.faction));
        if (result==FleetMenu::Result::Changed) save();
        if (result==FleetMenu::Result::BackToBridge || (fleetOrigin==Market && !fleet.fitting())) page=fleetOrigin;
        return false;
    }
    if (back || (page==Pause && PausePressed())) {
        if (page==Pause) {
            LogCampaignPlaytestEvent(flight,"pause","resumed");
            page=Mission;
        }
        else if (page==Strategy) page=station==commanderStation ? Record : Operations;
        else if (page==Operations && missionView!=MissionView::Brief) missionView=MissionView::Brief;
        else if (page==ChooseShip) page=ChooseCommander;
        else if (page==ChooseCommander) page=ChooseFaction;
        else if (page==EditCommander) page=Record;
        else if (page==ChooseFaction || page==BridgeHome) {
            leaveCampaign();
            return true;
        } else page=BridgeHome;
        noticeTime=0;
        return false;
    }
    if ((page==Operations || page==Record || page==Strategy) &&
        (IsKeyPressed(KEY_M) || PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1) ||
         (page!=Strategy && !slots[slot].unsaved && click && CheckCollisionPointRec(mouse,strategyButton)))) {
        page=page!=Strategy ? Strategy : station==commanderStation ? Record : Operations;
        noticeTime=0;
        PlaySfx(SfxId::MENU_CONFIRM);
        return false;
    }
    if (page==Operations || page==Strategy) {
        auto& profile=slots[slot].profile;
        if (page==Strategy) {
            const bool launch=ConfirmPressed() || (click && (CheckCollisionPointRec(mouse,assaultButton) ||
                               (mouse.y>=746 && mouse.x>1030)));
            if (launch && profile.assaultReady()) deploy(true);
            return false;
        }
        if (profile.charted(region)) {
            const bool list=IsKeyPressed(KEY_TAB) || PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1) ||
                            (click && CheckCollisionPointRec(mouse,missionListButton));
            const bool details=IsKeyPressed(KEY_I) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP) ||
                               (click && CheckCollisionPointRec(mouse,missionDetailsButton));
            if (list || details) {
                const auto requested=list ? MissionView::List : MissionView::Details;
                missionView=missionView==requested ? MissionView::Brief : requested;
                noticeTime=0;
                PlaySfx(SfxId::MENU_NAVIGATE);
                return false;
            }
        }
        const int oldRegion=region, oldArea=area;
        const bool next=IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
        const bool prev=IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
        const int destination=click ? regionAt(mouse) : -1;
        const int site=click && missionView==MissionView::List ? areaAt(mouse) : -1;
        if (IsKeyPressed(KEY_F) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) {
            const int start=region*areasPerRegion+area;
            constexpr int total=regionCount*areasPerRegion;
            for (int i=1;i<=total;++i) {
                const int index=(start+i)%total;
                const int r=index/areasPerRegion, a=index%areasPerRegion;
                if (!profile.charted(r) || !profile.operation(r,a).contested) continue;
                region=r;
                area=a;
                break;
            }
            if (!profile.charted(region) || !profile.operation(region,area).contested) {
                notice="No contested areas in charted regions.";
                noticeTime=2;
            }
        } else if (destination>=0) {
            region=destination;
            const int marker=chartAreaAt(mouse,region);
            if (marker>=0 && profile.charted(region)) {
                area=marker;
                if (missionView==MissionView::List) missionView=MissionView::Brief;
            }
        }
        else if (site>=0 && profile.charted(region)) {
            area=site;
            missionView=MissionView::Brief;
        }
        else if (next || prev) region=(region+regionCount+int(next)-int(prev))%regionCount;
        else if (profile.charted(region)) area=(area+areasPerRegion+step)%areasPerRegion;
        if (region!=oldRegion || area!=oldArea) { noticeTime=0; PlaySfx(SfxId::MENU_NAVIGATE); }
        const bool unknown=!profile.charted(region);
        if (unknown) missionView=MissionView::Brief;
        if (ConfirmPressed() || (click && mouse.y>=746 && mouse.x>1030) ||
            (unknown && click && CheckCollisionPointRec(mouse,chartResearchButton))) {
            PlaySfx(SfxId::MENU_CONFIRM);
            if (unknown) {
                openResearch(techAt(profile.faction,0,profile.researchTiers[0]));
            } else if (missionView==MissionView::List) missionView=MissionView::Brief;
            else depart();
        }
        return false;
    }
    int* selected=nullptr;
    List list{};
    switch (page) {
    case ChooseFaction: selected=&factionChoice; list=factions; break;
    case ChooseCommander:
    case EditCommander: selected=&commanderChoice; list=choices; break;
    case ChooseShip: selected=&shipChoice; list=choices; break;
    case BridgeHome: selected=&station; list.count=stationCount; break;
    case FleetHub: selected=&fleetChoice; list=fleetOptions; break;
    case Pause: selected=&pauseRow; list=pauseOptions; break;
    default: break;
    }
    const int hovered=page==BridgeHome ? bridgeAt(mouse) : list.hit(mouse);
    // Keep a preview selected while the cursor travels to the footer.
    const bool preview=page==ChooseCommander ||
                       page==EditCommander || page==ChooseShip;
    if (selected) {
        const auto delta=GetMouseDelta();
        int next=*selected;
        if (step) next=(next+list.count+step)%list.count;
        else if (hovered>=0 && (click || (!preview && (delta.x || delta.y)))) next=hovered;
        if (next!=*selected) {
            *selected=next;
            PlaySfx(SfxId::MENU_NAVIGATE);
            noticeTime=0;
        }
    }
    const bool openMarket=page==BridgeHome && (IsKeyPressed(KEY_M) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT));
    if (openMarket) station=marketStation;
    if (!openMarket && !ConfirmPressed() && !(click && ((!preview && hovered>=0) || (hasFooter && mouse.y>=746 && mouse.x>1030)))) return false;
    PlaySfx(SfxId::MENU_CONFIRM);
    auto& entry=slots[slot];
    auto& profile=entry.profile;
    switch (page) {
    case ChooseFaction: page=ChooseCommander; break;
    case ChooseCommander: page=ChooseShip; break;
    case ChooseShip:
        refreshSlot(slot);
        if (entry.state!=SlotState::Empty) return true;
        profile.faction=static_cast<Faction>(factionChoice);
        profile.female=commanderChoice==1;
        profile.chooseStarter(shipChoice==1);
#ifdef STAR_RIFT_VITA
        // Vita has no /dev/urandom. raylib seeds its generator at startup.
        profile.startMap(static_cast<unsigned>(GetRandomValue(0, 0x7ffffffe)));
#else
        profile.startMap(std::random_device{}());
#endif
        if (!saveSlot(slot,profile)) {
            notice="Could not create save. Check disk space and permissions.";
            noticeTime=4;
            break;
        }
        entry.state=SlotState::Occupied;
        openCampaign();
        break;
    case BridgeHome:
        if (station==missionsStation) {
            if (click && mouse.y<450) selectOpening();
            missionView=MissionView::Brief;
            page=Operations;
        } else if (station==fleetStation) {
            fleetChoice=profile.missingPilot()>=0 ? 1 : 0;
            page=FleetHub;
        } else if (station==researchStation) {
            openResearch();
        } else if (station==marketStation) {
            market={};
            page=Market;
        } else page=Record;
        break;
    case FleetHub:
        fleetOrigin=FleetHub;
        fleet.open(profile,fleetChoice==1);
        page=Fleet;
        break;
    case Record:
        commanderChoice=profile.female;
        page=EditCommander;
        break;
    case EditCommander:
        profile.female=commanderChoice==1;
        save();
        page=Record;
        break;
    case Pause:
        if (pauseRow) finish(true);
        else {
            LogCampaignPlaytestEvent(flight,"pause","resumed");
            page=Mission;
        }
        break;
    default: break;
    }
    return false;
}

void Command::drawMenuBridge(FlightDeck& deck,const Profile& profile,bool skyOnly) {
    starRift.load();
    if (skyOnly) bridge.drawSky(starRift);
    else bridge.draw(deck,profile,false,0,starRift);
}

void Command::draw(FlightDeck& deck) {
    const auto& entry=slots[slot];
    Profile preview=entry.profile;
    if (inSetup()) {
        preview.faction=static_cast<Faction>(factionChoice);
        preview.chooseStarter(page==ChooseShip && shipChoice==1);
    }
    if (page==ChooseCommander || page==EditCommander) preview.female=commanderChoice==1;
    const bool barracks=page==Fleet && fleet.inBarracks();
    const bool crewPreview=page==FleetHub && fleetChoice==1;
    if (flying()) stars.Draw();
    else if (page==Market) drawMenuBridge(deck,preview,true);
    else if (page==BridgeHome || page==Record || page==ChooseCommander || page==EditCommander || barracks || crewPreview) {
        starRift.load();
        const int console=page==BridgeHome ? station : barracks || crewPreview ? fleetStation : commanderStation;
        bridge.draw(deck,preview,page!=BridgeHome,console,starRift,
                    barracks ? fleet.portrait() : crewPreview ? std::max(0,preview.missingPilot()) : -1);
    } else if (page==Fleet) {
        fleet.preview(preview);
        const auto view=fleet.fitting() ? FlightDeck::BayView::Equipment :
                        fleet.inHangar() ? FlightDeck::BayView::Hangar : FlightDeck::BayView::Assignment;
        deck.DrawCampaignBay(fleet.bayFocus(),preview,view,fleet.pose());
    } else if (page!=Operations && page!=Strategy && page!=Deployment && page!=FactionTurn && page!=Research)
        deck.DrawCampaignBay(float(preview.leadBerth()),preview);
    BeginMode2D({{}, {}, 0.f, uiScale});
    if (flying()) drawFlight();
    if (page==Mission) orders.draw(flight);
    else drawPanel(page==Fleet ? entry.profile : preview);
    if (!controls && (page==Mission || page==Report)) radio.Draw();
    if (noticeTime>0) {
        DrawRectangle(690,681,720,54,ink);
        right(notice,1394,696,18,amber);
    }
    if (entry.unsaved && page!=Mission) {
        if (page==Fleet && fleet.inHangar()) {
            DrawRectangle(477,93,486,36,ink);
            centre("Progress unsaved. Check disk space and permissions.",720,102,16,amber);
        } else centre("Progress unsaved. Check disk space and permissions.",720,770,16,amber);
    }
    EndMode2D();
}

void drawCampaignControls(Faction faction, bool hunt) {
    const bool pad=ArcadePad()>=0;
    const Color accent=styleFor(faction).accent;
    DrawRectangle(0,0,1440,810,{4,9,12,180});
    DrawRectangle(300,130,840,550,ink);
    DrawRectangle(300,130,840,3,accent);
    label("FLIGHT CONTROLS",342,165,30);
    int y=219;
    auto hint=[&](const char* button,const char* action) {
        label(button,343,y,19,accent);
        label(action,655,y,19);
        y+=pad ? 29 : 31;
    };
    hint("Automatic","Fly forward and fire straight ahead");
    hint(pad ? "Left stick / D-pad" : "A / D or Left / Right","Turn left or right");
    hint(pad ? PAD_TIGHT_TEXT " + stick or " PAD_TIGHT_TEXT " + D-pad" : "Q / E","Turn more tightly");
    if (pad) {
        hint("Flick right stick","Dodge 90 m in that direction (100 boost)");
        hint("Flick towards tail","Brake and reverse (100 boost)");
    } else hint("Z / X","Roll left or right (100 boost)");
    hint(pad ? PAD_NORTH_TEXT : "Ctrl","Turn 180 degrees in the Dispatch");
    hint(pad ? "Hold " PAD_L_TEXT : "Shift","Boost");
    hint(pad ? "Hold " PAD_R_TEXT : "S","Brake and reduce fire rate");
    hint(pad ? PAD_SOUTH_TEXT : "Space",hunt ? "Drop a bomb and clear the blast." : "Drop a bomb. All blasts can hurt you.");
    if (hunt) {
        hint("Fly past an edge","Reappear on the opposite side");
        hint("Hold aim on Vex","Call your squadron to focus fire");
        hint(pad ? "D-pad" : "Arrows","Choose an upgrade");
        hint(pad ? PAD_SOUTH_TEXT : "Enter","Take the selected upgrade");
    } else {
        hint(pad ? "D-pad ↑ then direction" : "Up then arrow key","↑ Attack     ← Mine     ↓ Follow     → Defend");
        hint("While open",pad ? PAD_EAST_TEXT "   Cancel       " PAD_NORTH_TEXT "   Resume ship roles" :
                                            "Backspace   Cancel     R   Resume ship roles");
        hint("Circle or brake inside","Rescue the crew or harvest Aether");
        hint("Cross the purple rift","An early return fails the mission");
    }
    hint(pad ? "Start" : "P","Pause or resume");
    label(pad ? PAD_EAST_TEXT "   Close" : "Backspace   Close",343,631,18,muted);
}

void Command::drawPanel(const Profile& profile) const {
    const bool pad=ArcadePad()>=0;
    const char* origin=fromCampaigns ? "Campaigns" : "Main menu";
    const auto& style=styleFor(profile.faction);
    const Color accent=style.accent;
    const char* lead=shipFor(profile.leadCraft()).name.c_str();
    if (controls) {
        drawCampaignControls(profile.faction,page==HuntBrief || page==HuntReport);
        return;
    }
    if (page==Pause) {
        DrawRectangle(0,0,1440,810,{4,9,12,190});
        DrawRectangle(445,235,550,340,ink);
        DrawRectangle(445,235,550,3,accent);
        label("FLIGHT PAUSED",477,266,30);
        if (!flight.approaching())
            right(TextFormat("%s%d Scrap    %d Aether    %d Veilstone",flight.relic ? "Rift relic    " : "",
                             flight.scrap,flight.aether,flight.stone),
                  963,302,15,muted);
        row(pauseOptions,0,"Resume","Return to your squadron",pauseRow==0,accent);
        row(pauseOptions,1,"Abort sortie",flight.operation.defence || flight.operation.contested ?
            "Lose this area, cargo and contract pay" : "Unbanked cargo and contract pay will be lost",pauseRow==1,accent);
        label(pad ? PAD_SOUTH_TEXT "   Confirm     " PAD_EAST_TEXT "   Resume     " PAD_NORTH_TEXT "   Controls" : "Enter   Confirm     P   Resume     C   Controls",477,518,17,muted);
        return;
    }
    if (page==BridgeHome) {
        drawBridgeControls(profile,station,slot);
        footer(station==missionsStation ? "Choose mission" : station==fleetStation ? "Manage fleet" :
               station==researchStation ? "Open research" : station==marketStation ? "Trade" : "View record",origin,accent);
        if (!slots[slot].unsaved)
            centre(pad ? "D-pad   Navigate      " PAD_NORTH_TEXT "   Flight controls" :
                         "A / D   Navigate      C   Flight controls",720,769,17,muted);
        return;
    }
    if (page==Market) {
        header(profile,slot,"MARKETPLACE",true);
        market.draw(profile);
        footer(nullptr,"Bridge",accent);
        if (!slots[slot].unsaved)
            centre(pad ? "↑ ↓   Resource      ← →   Buy / sell      " PAD_ROLL_TEXT "   Lots      " PAD_WEST_TEXT "   Max" :
                         "W / S   Resource      A / D   Buy / sell      Q / E   Lots      X   Max",720,769,17,muted);
        return;
    }
    if (page==Research) {
        header(profile,slot,"MOTHERSHIP RESEARCH",true);
        research.draw(profile);
        const bool picking=research.choosing();
        const char* back=picking ? (profile.allResearched() ? "Continue" : "Decide later") :
                         profile.researchPromptPending() ? "Projects" :
                         researchOrigin==Operations ? "Missions" : researchOrigin==Fleet ? "Equipment" : "Bridge";
        footer(nullptr,back,accent);
        if (picking && !profile.allResearched() && !slots[slot].unsaved)
            centre(pad ? "D-pad   Choose project" : "↑ ↓   Choose project",720,769,17,muted);
        else if (!picking && !slots[slot].unsaved)
            centre(pad ? "D-pad   Navigate       " PAD_L_TEXT "   Change tree       " PAD_WEST_TEXT "   Switch resource" :
                         "Arrows   Navigate       Q / E   Change tree       Tab   Switch resource",720,769,17,muted);
        return;
    }
    auto strategyShortcut=[&]() {
        DrawRectangleRec(strategyButton,profile.assaultReady() ? amber : steel);
        centre(pad ? PAD_R_TEXT "   Strategy" : "M   Strategy",916,767,17,profile.assaultReady() ? ink : paper);
    };
    if (page==Strategy) {
        drawStrategy(profile);
        footer(profile.assaultReady() ? "Launch assault" : nullptr,station==commanderStation ? "Commander" : "Missions",accent);
        return;
    }
    if (page==Operations) {
        const bool known=profile.charted(region);
        const bool list=known && missionView==MissionView::List;
        drawSectorMap(profile,region,area,missionView);
        footer(nullptr,missionView==MissionView::Brief ? "Bridge" : "Briefing",accent);
        if (!slots[slot].unsaved) {
            centre(known ? (pad ? "← →   Region       ↑ ↓   Mission" : "A / D   Region       W / S   Mission") :
                           (pad ? "← →   Region" : "A / D   Region"),520,769,16,muted);
            strategyShortcut();
        }
        DrawRectangle(1050,755,361,44,accent);
        centre(TextFormat("%s    %s",pad ? PAD_SOUTH_TEXT : "Enter",
                          !known ? "Open research" : list ? "View mission" : "Launch mission"),1230,766,19,ink);
        return;
    }
    if (page==Deployment || page==FactionTurn) {
        drawFactionTurn(profile,turn,fleetMove,response);
        footer(fleetMove.travelling() ? "Skip movement" :
               !profile.map.defending() ? nextTurn(profile) :
               response==0 ? "Defend area" : response==2 ? "Confirm cession" :
               profile.squadronChance() ? "Send squadron" : nullptr,
               page==Deployment ? "Cancel" : origin,accent);
        if (profile.map.defending() && !fleetMove.travelling() && !slots[slot].unsaved)
            centre(pad ? "↑ ↓   Choose response" : "W / S   Choose response",720,769,16,muted);
        if (routineResult()) bar(1105,799,299,3,resultTime/resultDuration,accent);
        return;
    }
    if (page==Fleet) {
        fleet.draw(profile);
        if (fleet.inHangar()) {
            header(profile,slot,fleet.shopping() ? "SHIPYARD" : fleet.choosingRole() ? "SHIP ROLE" :
                   fleet.upgrading() ? "SHIP UPGRADES" : fleet.fitting() ? "EQUIPMENT SHOP" : "HANGAR",true);
            if (fleet.hasModel(profile))
#ifdef STAR_RIFT_VITA
                centre(ShipInspection::padHint,700,34,14,muted);
#else
                centre("Drag to rotate    /    R   Reset",700,34,16,muted);
#endif
            return;
        }
        header(profile,slot,"BARRACKS");
        footer("Confirm",fleet.inBarracks() ? "Fleet" : "Barracks",accent);
        if (!slots[slot].unsaved)
            centre(pad ? "D-pad   Browse" : "Arrows   Browse",720,769,17,muted);
        return;
    }
    DrawRectangleGradientH(0,0,965,810,{6,14,17,249},{6,14,17,0});
    if (page==HuntBrief || page==HuntLaunch || page==HuntActive || page==HuntReport) {
        drawHunt(profile,slot,page==HuntReport ? &huntResult : nullptr,rewards.credits,rewards.scrap);
        return;
    }
    if (page==FleetHub) {
        header(profile,slot,"FLEET",true);
        const int ready=1+int(profile.escorts().size());
        const int missing=profile.missingPilot();
        label(ready==1 ? "Flying solo" : TextFormat("%d ships ready",ready),51,177,37);
        row(fleetOptions,0,"Hangar","Buy, upgrade and equip ships",fleetChoice==0,accent);
        row(fleetOptions,1,"Barracks",missing>=0 ?
            TextFormat("Recover %s",pilotFor(profile.faction,missing).name) :
            "Recruit and assign pilots",fleetChoice==1,accent);
        footer(fleetChoice ? "Open Barracks" : "Open Hangar","Bridge",accent);
        if (!slots[slot].unsaved) centre(pad ? "D-pad   Choose" : "W / S   Choose",720,769,17,muted);
        return;
    }
    if (page==ChooseFaction) { drawFactions(factionChoice,slot,origin); return; }
    if (page==ChooseCommander || page==EditCommander) {
        const bool edit=page==EditCommander;
        label(TextFormat("%s    /    %s",TextToUpper(style.name),
                         edit ? "PERSONNEL" : "NEW CAMPAIGN    /    02 OF 03"),53,89,17,accent);
        label("Choose your commander",50,122,38);
        label("You can change this later under Commander.",53,188,18,muted);
        for (int i=0;i<2;++i) {
            row(choices,i,i ? "Female" : "Male",i==commanderChoice ? "Selected" : "Preview",
                i==commanderChoice,accent);
        }
        footer(edit ? "Save commander" : "Choose lead ship",edit ? "Commander" : "Faction",accent);
        return;
    }
    if (page==ChooseShip) {
        label(TextFormat("%s    /    NEW CAMPAIGN    /    03 OF 03",TextToUpper(style.name)),53,89,17,accent);
        label("Choose your lead ship",50,122,38);
        label("You can change your lead ship in the Hangar.",53,188,18,muted);
        for (int i=0;i<2;i++) {
            const auto& craft=squadron(profile.faction,i==1).lead;
            row(choices,i,shipFor(craft).name.c_str(),
                TextFormat("%d hull    /    %d shot damage    /    %d speed",craft.hull,craft.stats.power,
                           int(std::round(craft.stats.speed*WORLD_TRAVEL_SPEED_SCALE))),shipChoice==i,accent);
        }
        label("WINGMAN",53,516,16,accent);
        const auto& wing=squadron(profile.faction,shipChoice==1).wing;
        label(TextFormat("%s   /   %s",pilotFor(profile.faction,0).name,shipFor(wing).name.c_str()),52,551,23);
        label(shipChoice ? "One bomb per sortie" : "Two bombs per sortie",53,229,16,accent);
        label("Any ship can collect scrap. Extract to keep it.",53,604,17,muted);
        if (profile.faction==Faction::Outcasts) {
            label(TextFormat("Magpies add %d scrap and %d CR per wreck, up to %d.",
                             wreckScrap,wreckCredits,salvageLimit),53,634,16,accent);
        } else label("Spend credits and scrap on ships in the Hangar.",53,634,16,accent);
        footer("Start campaign","Commander",accent);
        return;
    }
    if (page==Record) {
        header(profile,slot,"COMMANDER");
        label(profile.map.finaleWon() ? "CAMPAIGN WON    /    MOTHERSHIP DESTROYED" :
              profile.map.conquered() ? "CAMPAIGN WON    /    ALL REGIONS SECURED" :
              TextFormat("SERVICE RECORD    /    %d OF %d REGIONS HELD",profile.map.count(Side::Friendly),regionCount),
              53,157,17,accent);
        label(lead,50,195,39);
        label(TextFormat("%d %s     /     %d cleared",profile.sorties,profile.sorties==1 ? "sortie" : "sorties",profile.completed()),53,258,20);
        DrawRectangle(53,319,464,2,steel);
        for (int i=0;i<contractCount+2;++i) {
            const int count=i==4 ? profile.cargoWins : i==5 ? int(profile.map.finaleWon()) :
                            profile.wins[i]-(i==0 ? profile.cargoWins : i==2 ? int(profile.map.finaleWon()) : 0);
            label(i==4 ? salvageRun.name : i==5 ? lastStand.name : contracts[i].name,53,328+i*31,18,muted);
            right(TextFormat("%02d",count),515,328+i*31,18);
        }
        DrawRectangle(53,521,464,2,steel);
        label("SQUADRON PILOTS",53,551,16,accent);
        int y=589;
        for (int i=0;i<pilotCount;++i) {
            const auto& pilot=profile.pilots[i];
            if (!pilot.hired) continue;
            label(pilotFor(profile.faction,i).name,52,y,20);
            right(pilot.recovering ? "In recovery" :
                  TextFormat("Grade %d    /    %d %s",profile.pilotLevel(i)+1,pilot.wins,
                             pilot.wins==1 ? "win" : "wins"),515,y,18,muted);
            y+=39;
        }
        footer("Change commander","Bridge",accent);
        if (!slots[slot].unsaved) strategyShortcut();
        return;
    }
    DrawRectangle(0,0,1440,810,{4,10,12,116});
    DrawRectangle(40,185,1360,460,dark);
    DrawRectangle(40,185,1360,3,accent);
    if (page==Report) {
        header(profile,slot,"DEBRIEF",false,turn.round);
        const auto& op=flight.operation;
        const auto& sector=profile.map.regions[op.region];
        DrawRectangle(40,100,1360,77,ink);
        if (turn.victory) {
            centre(op.finale ? "CAMPAIGN WON    /    RIVAL MOTHERSHIP DESTROYED" :
                   "CAMPAIGN WON    /    ALL TEN REGIONS SECURED",720,124,26,accent);
        } else {
            const int held=sector.count(Side::Friendly);
            label(regionNames[op.region],77,115,17,accent);
            label(held>=majority ? TextFormat("Region secured   ·   %d/%d areas",held,areasPerRegion) :
                  TextFormat("%d held   ·   %d more for control",held,majority-held),77,141,17);
            if (op.finale) {
                const auto& rival=styleFor(flight.opponent());
                label(TextFormat("%s MOTHERSHIP",rival.shortName),525,115,17,rival.accent);
                label("ASSAULT REPELLED",525,141,16,muted);
            } else {
                const Side holder=sector.areas[op.area];
                const auto& owner=styleFor(profile.factionFor(holder));
                label(signalName(op.region,op.area),525,115,17);
                label(holder==Side::Neutral ? "UNCLAIMED" : TextFormat("HELD BY %s",owner.shortName),
                      525,141,16,holder==Side::Neutral ? muted : owner.accent);
            }
            label("UP NEXT",966,115,15,muted);
            label(nextTurn(profile),966,141,17);
        }
        label(TextFormat("%s    /    %s    /    %s %d",contractFor(op).name,
              op.finale ? regionNames[op.region] : signalName(op.region,op.area),
              op.finale ? "Threat" : "Level",op.difficulty),78,230,20,accent);
        const bool secured=turn.previousOwner!=Side::Friendly && sector.owner()==Side::Friendly;
        const char* success=op.finale ? "Mothership destroyed" : secured ? "Region secured" : op.defence ? "Area defended" :
                            turn.previousSite==Side::Friendly ? "Extraction complete" : "Area captured";
        label(flight.extracted ? success : op.defence ? "Defence failed" :
            op.contested ? "Contest lost" : flight.leftEarly() ? "Mission failed" :
            aborted ? "Sortie aborted" : flight.mineLost() ? "Mine lost" : "Ship lost",76,276,46);
        label(TextFormat("%d %s cleared    ·    %02d:%02d in the rift",flight.kills,
              flight.kills==1 ? "hostile" : "hostiles",int(flight.elapsed)/60,int(flight.elapsed)%60),80,359,22,muted);
        if (flight.mineMission())
            label(TextFormat("Shipments    %s  %d    /    %s  %d",style.name,flight.progress,
                  styleFor(flight.opponent()).name,flight.mine.rivalScore),80,398,19,accent);
        label(flight.extracted ? "TRANSFERRED TO DEPOT" : rewards.credits || rewards.aether ?
            "SITE INCOME ONLY   /   CONTRACT LOST" : flight.leftEarly() ?
            "EARLY RETURN   /   CARGO LOST   /   NO CONTRACT PAY" : "CARGO LOST   /   NO CONTRACT PAY",80,444,18,amber);
        int rewardX=78;
        auto received=[&](int amount,const char* unit,Color color) {
            if (amount<=0) return;
            const char* text=TextFormat("+%d %s",amount,unit);
            label(text,rewardX,483,21,color);
            rewardX+=ArcadeWidth(text,21)+25;
        };
        received(rewards.credits,"CR",paper);
        received(rewards.scrap,"Scrap",amber);
        received(rewards.aether,"Aether",violet);
        received(rewards.stone,"Veilstone",ice);
        if (flight.relic)
            label(!flight.extracted ? "Rift relic lost during the sortie" :
                  validTech(rewards.discovery) ?
                  TextFormat("Rift relic unlocked %s",techName(rewards.discovery,profile.faction)) :
                  "Rift relic recovered   /   +500 Aether included",80,524,19,amber);
        if (flight.salvageCredits())
            label(flight.extracted ? TextFormat("Magpie salvage    /    +%d CR and +%d scrap included",
                  flight.salvageCredits(),rewards.salvageScrap) :
                  "Magpie salvage lost before extraction",80,553,18,accent);
        else if (flight.salvaged)
            label(TextFormat("The Outcasts rebuilt %d %s from wreckage.",flight.salvaged,
                  flight.salvaged==1 ? "raider" : "raiders"),80,553,18,styleFor(Faction::Outcasts).accent);
        DrawRectangle(790,225,1,380,steel);
        label("SQUADRON",836,232,18,accent);
        if (flight.wings.empty()) label("Solo flight",836,287,22,muted);
        int y=285;
        for (const auto& wing : flight.wings) {
            const auto& craft=craftFor(profile.faction,wing.craft);
            label(TextFormat("%02d    %s",wing.berth+1,shipFor(craft).name.c_str()),836,y,22);
            const bool rebuilt=wing.ship.hp<=0 && profile.berths[wing.berth].craft!=vacant;
            right(wing.ship.hp>0 ? "RETURNED" : rebuilt ? "REBUILT" : "DESTROYED",1356,y+2,17,wing.ship.hp>0 ? accent : amber);
            const char* pilot=pilotFor(profile.faction,wing.pilotId).name;
            const char* status=wing.ship.hp>0 ? pilot :
                TextFormat("%s    /    %s",pilot,wing.rescued ? "Pod recovered" : "Missing");
            label(status,836,y+35,18,muted);
            right(roleName(wing.role),1356,y+37,15,muted);
            y+=94;
        }
        if (profile.missingPilot()>=0)
            label("Fly once to recover pilots, or visit Fleet → Barracks.",80,585,17,amber);
        else if (flight.liveWings()<int(flight.wings.size()))
            label("Replace ships in the Hangar. Assign pilots in Barracks.",80,585,18,muted);
        footer(op.finale ? nextTurn(profile) : "View map",origin,accent);
        return;
    }
}
}
