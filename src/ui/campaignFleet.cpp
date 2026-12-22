#include "campaignFleet.hpp"
#include "campaignStyle.hpp"
#include "flightDeck.hpp"
#include "hangarSystems.hpp"
#include "arcadeInput.hpp"
#include "audio.hpp"
#include <cmath>
#include <string>

namespace campaign {
namespace {
using Screen = FleetMenu::Screen;
constexpr int left=52, width=536;
constexpr Rectangle button{left,650,width,63};
constexpr Color panel{16,31,34,246};
constexpr Rectangle browse{590,693,260,32}, buy{570,717,300,42};
constexpr int middle=720, berthPitch=64;
constexpr Role roleChoices[]{Role::Wing,Role::Escort,Role::Miner};
constexpr int roleCount=std::size(roleChoices);

Rectangle roleTab(int i) {
    return {middle+(i-1)*104.f-49,612,98,42};
}

int dockTop(Screen screen) {
    return screen==Screen::ShipRole ? 550 : screen==Screen::Shipyard ? 540 : hangar::dockTop;
}

bool roleEditable(const Berth& bay) {
    return bay.craft!=vacant && bay.pilot!=commander;
}

Rectangle berthTab(int i) {
    return {middle+(i-(berthCount-1)*.5f)*berthPitch-29,734,58,40};
}

Rectangle arrowButton(int direction,bool shop) {
    return {middle+direction*(shop ? 150.f : 146.f)-20,shop ? 585.f : 734.f,40,40};
}

void arrows(bool shop,Color accent) {
    for (int direction : {-1,1}) {
        const Rectangle box=arrowButton(direction,shop);
        const float x=box.x+20, y=box.y+20;
        DrawLineEx({x-3*direction,y-7},{x+4*direction,y},3,accent);
        DrawLineEx({x-3*direction,y+7},{x+4*direction,y},3,accent);
    }
}

struct Rows {
    int count, pitch;
    Rectangle bounds(int i) const { return {left,216.f+pitch*i,width,float(pitch-9)}; }
    int hit(Vector2 point) const {
        for (int i=0;i<count;++i)
            if (CheckCollisionPointRec(point,bounds(i))) return i;
        return -1;
    }
};

Rows rowsFor(Screen screen) {
    return screen==Screen::Barracks ? Rows{pilotCount,94} : Rows{berthCount,90};
}

const char* hullName(const Profile& p,int model) {
    return shipFor(craftFor(p.faction,model)).name.c_str();
}

const char* duty(const Profile& p,int pilot) {
    if (!p.pilots[pilot].hired) return "Available to recruit";
    if (p.pilots[pilot].recovering) return "In recovery";
    const int bay=p.pilotBerth(pilot);
    return bay<0 ? "Unassigned" :
        TextFormat("Berth %02d   /   %s",bay+1,hullName(p,p.berths[bay].craft));
}

enum class Action { Disabled, Recruit, Retrieve, ChooseShip, Assign, Unassign };
struct Prompt {
    Action action;
    // Drawing the roster reuses raylib's TextFormat buffers before the button is drawn.
    std::string title, hint;
};

Prompt prompt(const Profile& p,Screen screen,int berth,int pilot) {
    if (screen==Screen::Barracks) {
        if (!p.pilots[pilot].hired) {
            const int price=p.recruitPrice(pilot);
            return {p.credits<price ? Action::Disabled : Action::Recruit,
                    TextFormat("Recruit pilot    /    %d CR",price),
                    p.credits<price ? TextFormat("Earn %d more CR from missions.",price-p.credits) :
                                      "One-time fee. Choose a ship after recruiting."};
        }
        if (p.pilots[pilot].recovering) {
            const int price=p.retrievalPrice();
            return {p.credits>=price ? Action::Retrieve : Action::Disabled,
                    TextFormat("Retrieve pilot    /    %d CR",price),"Or finish one sortie for free recovery."};
        }
        const int wins=p.pilots[pilot].wins, level=p.pilotLevel(pilot);
        return {Action::ChooseShip,"Choose ship",level==3 ?
            TextFormat("%d wins    /    Maximum grade",wins) :
            TextFormat("%d %s    /    %d more to reach Grade %d",wins,wins==1 ? "win" : "wins",2-wins%2,level+2)};
    }

    const auto& bay=p.berths[berth];
    if (berth>=p.berthLimit()) return {Action::Disabled,"Expansion berth","Research Flight drills to unlock this berth."};
    if (bay.craft<0) return {Action::Disabled,"Empty berth","Buy a ship in the Hangar first."};
    if (bay.pilot==commander) return {Action::Disabled,"Lead ship","Only the commander flies this ship."};
    if (bay.pilot==pilot)
        return {Action::Unassign,"Unassign pilot","This ship will stay in the Hangar."};
    const char* hint="This pilot will join you on the next sortie.";
    if (bay.pilot!=vacant) {
        const int previous=p.pilotBerth(pilot);
        const char* name=pilotFor(p.faction,bay.pilot).name;
        hint=previous==vacant ? TextFormat("%s will return to reserve.",name) :
                               TextFormat("%s will move to berth %02d.",name,previous+1);
    }
    return {Action::Assign,"Assign pilot",hint};
}

void listing(Rectangle box,bool selected,Color accent,const char* name,const char* detail,
             const char* tag,int number=0) {
    const int x=int(box.x), mid=int(box.y+box.height/2);
    const Color text=selected ? ink : paper, mark=selected ? ink : accent;
    DrawRectangleRec(box,selected ? accent : panel);
    if (selected) DrawRectangle(x,box.y,5,box.height,paper);
    if (number) {
        centre(TextFormat("%02d",number),x+40,mid-12,23,mark);
        DrawRectangle(x+76,mid-19,1,38,selected ? Fade(ink,.35f) : steel);
    }
    const int tx=x+(number ? 96 : 24);
    label(name,tx,mid-27,23,text);
    label(detail,tx+1,mid+5,16,selected ? ink : muted);
    right(tag,x+width-23,mid-10,17,mark);
}

void shipStats(const Profile& p,int model,int seat,int cx,int y,Color accent,const ShipUpgrades& u={}) {
    const auto& craft=craftFor(p.faction,model);
    const int level=p.pilotLevel(seat);
    const int values[]={u.maxHull(craft,level),u.power(craft,level),
                        int(std::round(craft.stats.speed*u.speedScale()*WORLD_TRAVEL_SPEED_SCALE)),u.capacity(craft)};
    const char* names[]={"HULL","SHOT DMG","SPEED","BOMBS"};
    for (int i=0;i<4;++i) {
        const int x=cx-120+i*80;
        if (i) DrawRectangle(x-40,y+4,1,35,Fade(accent,.25f));
        centre(TextFormat("%d",values[i]),x,y,22);
        centre(names[i],x,y+26,13,accent);
    }
}

void drawRole(const Profile& p,int berth,int choice) {
    const auto& style=styleFor(p.faction);
    const auto& bay=p.berths[berth];
    const Color accent=style.accent;
    const Role role=roleChoices[choice];
    centre(TextFormat("BERTH %02d    /    CURRENT ROLE   %s",berth+1,roleName(bay.role)),middle,560,13,accent);
    centre(hullName(p,bay.craft),middle,579,22);
    for (int i=0;i<roleCount;++i) {
        const Rectangle tab=roleTab(i);
        DrawRectangleRec(tab,i==choice ? accent : style.metal);
        centre(roleName(roleChoices[i]),int(tab.x)+49,624,16,i==choice ? ink : paper);
    }
    const char* detail="";
    const char* hint="";
    switch (role) {
    case Role::Wing:
        detail="Guards you even during Attack.";
        hint="Only one ship can be your Wing.";
        for (int i=0;i<berthCount;++i)
            if (i!=berth && p.berths[i].role==Role::Wing)
                hint=TextFormat("Berth %02d will switch to Escort.",i+1);
        break;
    case Role::Escort:
        detail="Follows you and fights nearby.";
        hint="Breaks formation on your orders.";
        break;
    case Role::Miner:
        detail="Seeks Veil Tears on its own.";
        hint="Collects Aether for the squad.";
        break;
    }
    centre(detail,middle,665,16);
    centre(hint,middle,688,15,muted);
    DrawRectangleRec(buy,accent);
    centre(role==bay.role ? "Keep role" : "Confirm role",middle,728,18,ink);
    centre(ArcadePad()>=0 ? PAD_EAST_TEXT "   Cancel      " PAD_SOUTH_TEXT "   Confirm" : "Backspace  Back     Enter  Confirm",
           middle,764,14,muted);
}

void drawBay(const Profile& p,int berth,int model,Screen screen,int roleChoice) {
    const auto& style=styleFor(p.faction);
    const auto& bay=p.berths[berth];
    const Color accent=style.accent, plate=ColorLerp(ink,style.metal,.36f);
    const bool shop=screen==Screen::Shipyard;
    const int top=dockTop(screen);
    if (screen!=Screen::Hangar || bay.craft==vacant) {
        DrawRectangle(546,top,348,hangar::dockBottom-top,Fade(plate,.97f));
        DrawRectangle(546,top,348,3,accent);
    }
    if (screen==Screen::ShipRole) {
        drawRole(p,berth,roleChoice);
        return;
    }
    if (shop) {
        const auto& craft=craftFor(p.faction,model);
        centre(TextFormat("BERTH %02d    /    %02d OF %02d",berth+1,model+1,craftCountFor(p.faction)),middle,551,13,accent);
        centre(hullName(p,model),middle,570,23);
        centre(TextFormat("%s hull   /   %d power",craft.hullClassName(),craft.baseReactor()),middle,601,16,accent);
        shipStats(p,model,vacant,middle,631,accent);
        const int price=p.shipCost(model);
        const bool credits=p.credits>=price, scrap=p.scrap>=craft.scrapPrice;
        const Color shortfall{255,142,127,255};
        right(TextFormat("%d CR",price),middle-24,685,19,credits ? paper : shortfall);
        centre("+",middle-6,685,18,muted);
        label(TextFormat("%d Scrap",craft.scrapPrice),middle+12,685,19,scrap ? amber : shortfall);
        const bool ready=credits && scrap;
        DrawRectangleRec(buy,ready ? accent : style.metal);
        centre(ready ? "Buy ship" : !credits && !scrap ? "Need credits and scrap" :
               !credits ? TextFormat("Need %d more CR",price-p.credits) :
                          TextFormat("Need %d more scrap",craft.scrapPrice-p.scrap),
               middle,728,18,ready ? ink : paper);
        centre(!scrap ? "Collect scrap from fallen fighters." :
               price<craft.price ? TextFormat("Fleet discount    /    %d CR saved",craft.price-price)
                                 : "Destroyed ships must be replaced.",middle,764,14,muted);
    } else {
        if (berth>=p.berthLimit()) {
            centre("Expansion berth",middle,668,20);
            centre("Research Flight drills to unlock",middle,699,15,amber);
        } else if (bay.craft==vacant) {
            centre("Empty berth",middle,668,20);
            DrawRectangleRec(browse,accent);
            cross(middle-75,709,9,ink);
            centre("Browse ships",middle+12,699,18,ink);
        } else DrawRectangle(562,726,316,1,Fade(accent,.25f));
        for (int i=0;i<berthCount;++i) {
            const Rectangle tab=berthTab(i);
            const bool selected=i==berth;
            DrawRectangleRec(tab,selected ? accent : style.metal);
            centre(TextFormat("%02d",i+1),int(tab.x)+29,744,18,selected ? ink : paper);
            if (i>=p.berthLimit()) {
                DrawRectangle(int(tab.x)+43,748,9,8,selected ? ink : amber);
                DrawRing({tab.x+47,748},2,4,180,360,12,selected ? ink : amber);
            } else if (p.berths[i].craft==vacant)
                cross(int(tab.x)+48,746,4,selected ? ink : accent);
        }
    }
    arrows(shop,accent);
}
}

void FleetMenu::open(const Profile& p,bool barracks) {
    inspection={};
    screen=barracks ? Screen::Barracks : Screen::Hangar;
    berth=p.leadBerth();
    focus=float(berth);
    hover=System::Count;
    fittedTime=0;
    pilot=0;
    if (barracks && p.missingPilot()>=0) pilot=p.missingPilot();
    else if (barracks)
        for (int i=0;i<pilotCount;++i) if (!p.pilots[i].hired) { pilot=i; break; }
}

void FleetMenu::openEquipment(const Profile& p) {
    inspection.cancel();
    screen=Screen::Modules;
    fittedTime=0;
    catalogue.open(p.berths[berth],p.inventory);
    PlaySfx(SfxId::MENU_CONFIRM);
}

void FleetMenu::preview(Profile& p) const {
    if (shopping()) p.berths[berth].craft=model;
}

int& FleetMenu::selection() {
    if (inBarracks()) return pilot;
    if (shopping()) return model;
    if (choosingRole()) return roleChoice;
    return berth;
}

void FleetMenu::chooseShip(const Profile& p) {
    screen=Screen::AssignShip;
    berth=p.pilotBerth(pilot);
    if (berth<0) {
        // Prefer an uncrewed ship over displacing another pilot.
        for (int i=0;i<berthCount;++i) {
            if (p.berths[i].craft<0 || p.berths[i].pilot==commander) continue;
            berth=i;
            if (p.berths[i].pilot==vacant) break;
        }
        if (berth<0) berth=p.leadBerth();
    }
    focus=float(berth);
}

FleetMenu::Result FleetMenu::confirmSelection(Profile& p) {
    if (screen==Screen::Hangar) {
        if (berth>=p.berthLimit()) return Result::None;
        if (p.berths[berth].craft==vacant) {
            screen=Screen::Shipyard;
            model=craftCountFor(p.faction)-1;
            PlaySfx(SfxId::MENU_CONFIRM);
        } else if (roleEditable(p.berths[berth])) {
            screen=Screen::ShipRole;
            for (int i=0;i<roleCount;++i)
                if (p.berths[berth].role==roleChoices[i]) roleChoice=i;
            PlaySfx(SfxId::MENU_CONFIRM);
        }
        return Result::None;
    }
    if (shopping()) {
        if (!p.buyShip(berth,model)) return Result::None;
        screen=Screen::Hangar;
    } else if (choosingRole()) {
        screen=Screen::Hangar;
        if (!p.setRole(berth,roleChoices[roleChoice])) return Result::None;
    } else {
        switch (prompt(p,screen,berth,pilot).action) {
        case Action::Recruit: if (!p.recruit(pilot)) return Result::None; break;
        case Action::Retrieve: if (!p.retrieve(pilot)) return Result::None; break;
        case Action::ChooseShip:
            chooseShip(p);
            PlaySfx(SfxId::MENU_CONFIRM);
            return Result::None;
        case Action::Assign: if (!p.assign(berth,pilot)) return Result::None; break;
        case Action::Unassign: if (!p.assign(berth,vacant)) return Result::None; break;
        case Action::Disabled: return Result::None;
        }
        screen=Screen::Barracks;
    }
    PlaySfx(SfxId::UPGRADE_SELECT);
    return Result::Changed;
}

FleetMenu::Result FleetMenu::update(Profile& p,int step,bool confirm,bool back,bool click,Vector2 mouse,float dt,
                                    bool held,const FlightDeck* deck) {
    hover=System::Count;
    fittedTime=std::max(0.f,fittedTime-dt);
    if (back || ((upgrading() || fitting()) && click && CheckCollisionPointRec(mouse,hangar::done))) {
        inspection.cancel();
        if (shopping()) inspection={};
        if (inHangar() && screen!=Screen::Hangar) screen=Screen::Hangar;
        else if (screen==Screen::AssignShip) screen=Screen::Barracks;
        else return Result::BackToBridge;
        return Result::None;
    }
    const auto& bay=p.berths[berth];
    focus+=(berth-focus)*(1-std::exp(-9*dt));
    if (screen==Screen::Hangar && bay.craft!=vacant &&
        (IsKeyPressed(KEY_M) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_UP) ||
         (click && CheckCollisionPointRec(mouse,hangar::openModules)))) {
        openEquipment(p);
        return Result::None;
    }
    if (screen==Screen::Hangar && roleEditable(bay) &&
        (IsKeyPressed(KEY_L) || PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1) ||
         (click && CheckCollisionPointRec(mouse,hangar::takeLead))) && p.takeCommand(berth)) {
        PlaySfx(SfxId::UPGRADE_SELECT);
        return Result::Changed;
    }
    const bool systems=(screen==Screen::Hangar || upgrading()) && bay.craft!=vacant;
    if (inHangar()) {
        if (IsKeyPressed(KEY_R)) inspection={};
#ifdef STAR_RIFT_VITA
        if (hasModel(p)) inspection.rotateWithPad(dt);
#endif
        if (step || confirm || IsKeyPressed(KEY_U)) inspection.cancel();
        const int craft=shopping() ? model : bay.craft;
        if (click && held && craft!=vacant && std::abs(focus-berth)<=.04f &&
            mouse.y>=84 && mouse.y<dockTop(screen) && !(systems && hangar::onCallout(mouse)) &&
            !(fitting() && hangar::onCatalogue(mouse))) {
            const bool marker=systems && hangar::systemAt(p,berth,focus,mouse,inspection)!=System::Count;
            if (marker || (deck && deck->HitCampaignShip(focus,berth,craftFor(p.faction,craft).id,mouse,inspection,
                    fitting() ? FlightDeck::BayView::Equipment : FlightDeck::BayView::Hangar)))
                inspection.begin(mouse);
        }
        if (inspection.captured) {
            if (!inspection.move(mouse,held)) return Result::None;
            click=true;
            mouse=inspection.press;
        }
    }
    if (fitting()) {
        if (catalogue.navigate(step,click,mouse)) {
            fittedTime=0;
            PlaySfx(SfxId::MENU_NAVIGATE);
            return Result::None;
        }
        const auto module=catalogue.selected();
        const bool workshop=PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT) ||
                            (click && CheckCollisionPointRec(mouse,hangar::buildSpare));
        if ((workshop || IsKeyPressed(KEY_T)) && p.manufactureAction(module)==FitResult::Locked &&
            moduleResearch(p.faction)!=Tech::Count) {
            inspection.cancel();
            PlaySfx(SfxId::MENU_CONFIRM);
            return Result::ViewResearch;
        }
        const bool spare=IsKeyPressed(KEY_F) || workshop;
        const bool store=IsKeyPressed(KEY_X) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP) ||
                         (click && CheckCollisionPointRec(mouse,hangar::storeSlot));
        if (store || spare || confirm || (click && CheckCollisionPointRec(mouse,hangar::install))) {
            const int slot=catalogue.slot;
            const auto current=bay.loadout.slots[slot];
            if (store || (!spare && current==module)) {
                if (!p.removeModule(berth,current,slot)) return Result::None;
                catalogue.feedback="Moved to storage";
            } else if (spare) {
                if (!p.manufactureModule(module)) return Result::None;
                catalogue.feedback="Spare added to storage";
            } else {
                if (!p.fitModule(berth,module,!p.inventory[module],slot)) return Result::None;
                catalogue.feedback=current==Module::None ? "Equipment fitted" : "Old item stored";
                const int next=bay.loadout.find(Module::None);
                if (next<equipmentSlotCount) catalogue.slot=next;
            }
            fittedTime=1.6f;
            PlaySfx(SfxId::UPGRADE_SELECT);
            return Result::Changed;
        }
        return Result::None;
    }
    if (systems) {
        hover=hangar::systemAt(p,berth,focus,mouse,inspection);
        const bool pick=click && hover!=System::Count;
        const bool inspect=!upgrading() && (IsKeyPressed(KEY_U) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT) ||
            (confirm && bay.pilot==commander) || (click && CheckCollisionPointRec(mouse,hangar::openUpgrades)));
        if (pick || inspect || (upgrading() && step)) {
            if (pick) selectedSystem=hover;
            else if (inspect) {
                // An older commander may already have both Engineering upgrades.
                selectedSystem=System::Hull;
                for (int i=0;i<int(System::Count) &&
                     bay.upgrades.level(selectedSystem)==maxUpgradeLevel(p.faction,selectedSystem);++i)
                    selectedSystem=hangar::adjacent(selectedSystem,1);
            } else selectedSystem=hangar::adjacent(selectedSystem,step);
            PlaySfx(upgrading() ? SfxId::MENU_NAVIGATE : SfxId::MENU_CONFIRM);
            screen=Screen::Upgrades;
            fittedTime=0;
            return Result::None;
        }
        if (upgrading()) {
            if ((confirm || (click && CheckCollisionPointRec(mouse,hangar::install))) && p.upgrade(berth,selectedSystem)) {
                PlaySfx(SfxId::UPGRADE_SELECT);
                fittedTime=1.6f;
                return Result::Changed;
            }
            return Result::None;
        }
    }
    int hit=-1;
    if (click && choosingRole()) {
        for (int i=0;i<roleCount;++i)
            if (CheckCollisionPointRec(mouse,roleTab(i))) hit=i;
        if (CheckCollisionPointRec(mouse,buy)) confirm=true;
    } else if (click && inHangar()) {
        for (int direction : {-1,1})
            if (CheckCollisionPointRec(mouse,arrowButton(direction,shopping()))) step=direction;
        if (!shopping()) {
            if (mouse.y>=84 && mouse.y<hangar::dockTop) {
                hit=FlightDeck::CampaignBerthAt(focus,p,mouse);
                if (hit==berth && p.berths[berth].craft==vacant) confirm=true;
            }
            for (int i=0;i<berthCount;++i) {
                const Rectangle tab=berthTab(i);
                if (!CheckCollisionPointRec(mouse,tab)) continue;
                hit=i;
                if (p.berths[i].craft==vacant && mouse.x>=tab.x+39) confirm=true;
            }
        }
        if (shopping() ? CheckCollisionPointRec(mouse,buy) :
            bay.craft==vacant ? CheckCollisionPointRec(mouse,browse) :
            roleEditable(bay) && CheckCollisionPointRec(mouse,hangar::changeRole)) confirm=true;
    } else if (click) {
        hit=rowsFor(screen).hit(mouse);
        if (CheckCollisionPointRec(mouse,button)) confirm=true;
    }
    const int count=shopping() ? craftCountFor(p.faction) : choosingRole() ? roleCount : inBarracks() ? pilotCount : berthCount;
    int& current=selection();
    const int next=hit>=0 ? hit : (current+step+count)%count;
    if (next!=current) {
        if (!choosingRole()) inspection={};
        current=next;
        PlaySfx(SfxId::MENU_NAVIGATE);
    }
    return confirm ? confirmSelection(p) : Result::None;
}

void FleetMenu::draw(const Profile& p) const {
    if (inHangar()) {
        if ((screen==Screen::Hangar || upgrading() || fitting()) && p.berths[berth].craft!=vacant) {
            hangar::drawSystems(p,berth,focus,upgrading() ? selectedSystem : System::Count,hover,fittedTime,
                                inspection,fitting() ? &catalogue : nullptr);
            if (upgrading() || fitting()) return;
        }
        drawBay(p,berth,model,screen,roleChoice);
        return;
    }
    const Color accent=styleFor(p.faction).accent;
    const Rows rows=rowsFor(screen);
    DrawRectangleGradientH(0,84,935,662,{5,12,16,255},{5,12,16,0});
    DrawRectangle(0,84,632,662,{5,13,17,177});
    DrawRectangle(631,84,1,662,steel);
    const auto action=prompt(p,screen,berth,pilot);
    if (screen==Screen::AssignShip) {
        label("PILOT ASSIGNMENT",left,118,16,accent);
        label(TextFormat("Ship for %s",pilotFor(p.faction,pilot).name),left-2,148,37);
        for (int i=0;i<berthCount;++i) {
            const auto& b=p.berths[i];
            const int id=b.pilot;
            if (i>=p.berthLimit()) listing(rows.bounds(i),berth==i,accent,"Locked berth","Research Flight drills","",i+1);
            else if (b.craft<0) listing(rows.bounds(i),berth==i,accent,"Empty berth","No ship","",i+1);
            else listing(rows.bounds(i),berth==i,accent,hullName(p,b.craft),
                         id==commander ? "Commander" : id==vacant ? "Uncrewed" : pilotFor(p.faction,id).name,
                         id==commander ? "LEAD" : id>=0 && p.pilots[id].recovering ? "RECOVERY" : roleName(b.role),i+1);
        }
        const auto& bay=p.berths[berth];
        if (bay.craft>=0) {
            const int seat=action.action==Action::Assign ? pilot :
                           action.action==Action::Unassign ? vacant : bay.pilot;
            DrawRectangle(850,590,380,123,panel);
            DrawRectangle(850,590,380,3,accent);
            centre(seat==commander ? "LEAD SHIP" : seat==vacant ? "UNCREWED" :
                   TextFormat("WITH %s",pilotFor(p.faction,seat).callsign),1040,608,17,accent);
            shipStats(p,bay.craft,seat,1040,646,accent,bay.upgrades);
        }
    } else {
        label("PERSONNEL",left,118,16,accent);
        label("Recruit pilots",left-2,148,37);
        for (int i=0;i<pilotCount;++i) {
            const auto& spec=pilotFor(p.faction,i);
            const int bay=p.pilotBerth(i);
            const char* status=!p.pilots[i].hired ? TextFormat("%d CR",p.recruitPrice(i)) : p.pilots[i].recovering ?
                "RECOVERY" : bay>=0 ? roleName(p.berths[bay].role) : "RESERVE";
            listing(rows.bounds(i),pilot==i,accent,spec.name,
                    TextFormat("Grade %d   /   %s",p.pilotLevel(i)+1,duty(p,i)),status);
        }
        const int level=p.pilotLevel(pilot);
        label(TextFormat("GRADE %d    /    FLIGHT BONUS",level+1),left+1,540,16,accent);
        right(TextFormat("+%d hull    +%d shot DMG",level*10,level*2),left+width,536,20);
    }
    const bool enabled=action.action!=Action::Disabled;
    label(action.hint.c_str(),left+1,599,17,enabled ? muted : amber);
    DrawRectangleRec(button,enabled ? accent : steel);
    centre(action.title.c_str(),left+width/2,669,22,enabled ? ink : paper);
}
}
